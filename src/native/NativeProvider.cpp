#include "shiplua/native/NativeProvider.h"
#include "shiplua/native/NativeDiagnostics.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace ShipLua {
namespace {
// Patches do escape hatch por provider. O NEI sobrepõe cada função do host que o fork mudou (~320).
constexpr size_t kMaxPatchesPerProvider = 1024;

// Lote de ativação do escape hatch (COREEXT-010). A MinHook congela as threads do jogo a cada desvio ligado ou
// desligado (~60 ms); o lote junta os desvios de um init ou de um unload num congelamento só.
class EscapeBatch {
  public:
    EscapeBatch(NativeEscapeHatch* hatch, std::string_view owner) noexcept {
        if (!hatch || !hatch->beginBatch || !hatch->commitBatch) return;
        try {
            hatch->beginBatch(owner);
            mHatch = hatch;
        } catch (...) { /* Sem lote: cada desvio vale no retorno. */ }
    }
    ~EscapeBatch() { Commit(); }
    EscapeBatch(const EscapeBatch&) = delete;
    EscapeBatch& operator=(const EscapeBatch&) = delete;
    bool Active() const noexcept { return mHatch != nullptr; }
    ShipNativeStatus Commit() noexcept {
        auto* hatch = std::exchange(mHatch, nullptr);
        if (!hatch) return SHIP_NATIVE_OK;
        try {
            return hatch->commitBatch();
        } catch (...) {
            return SHIP_NATIVE_FAILURE;
        }
    }

  private:
    NativeEscapeHatch* mHatch = nullptr;
};

bool IsSha256Hex(std::string_view text) {
    return text.size() == 64 && std::all_of(text.begin(), text.end(), [](char c) {
        return std::isxdigit(static_cast<unsigned char>(c)) != 0;
    });
}

std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return text;
}

// ABI 1.4 (RFC 0029): o catálogo público atende core extension pre_game com manifesto 1.4 cujo host_layout_id é o
// layout do host. Não depende de fingerprint, de soh.symbols nem do backend do escape hatch.
bool PublicSymbolsAllowed(const Manifest& manifest, const NativePublicSymbols* symbols) {
    if (!symbols || !symbols->resolve || manifest.kind != ModKind::CoreExtension ||
        manifest.loadPhase != ModLoadPhase::PreGame || manifest.provider->abiVersion != "1.4" ||
        !IsSha256Hex(manifest.provider->hostLayoutId) || !IsSha256Hex(symbols->layoutId)) {
        return false;
    }
    return LowerAscii(manifest.provider->hostLayoutId) == LowerAscii(symbols->layoutId);
}

// SDK v1 (D4): reação única ao layout. Provider que declara host_layout_id diferente do layout publicado pelo host
// é desligado antes de abrir a DLL. Sem host_layout_id, ou com host que não publica layout, nada muda: o nível
// estável não depende do id.
std::optional<std::string> LayoutMismatch(const NativeProviderManifest& provider, const NativePublicSymbols* symbols) {
    if (provider.hostLayoutId.empty() || !symbols || !IsSha256Hex(symbols->layoutId)) return std::nullopt;
    const auto declared = LowerAscii(provider.hostLayoutId);
    const auto host = LowerAscii(symbols->layoutId);
    if (declared == host) return std::nullopt;
    return "host_layout_id " + declared.substr(0, 12) + "... differs from this host's layout " + host.substr(0, 12) +
           "...; mod disabled before loading its library (rebuild it against this host's SDK)";
}

bool ValidPath(const std::string& text) {
    if (text.empty() || text.size() > 1024 || text.front() == '/' ||
        text.find('\\') != std::string::npos || text.find(':') != std::string::npos ||
        text.find('\0') != std::string::npos) return false;
    const std::filesystem::path path(text);
    for (const auto& part : path) {
        if (part == ".." || part == "." || part.empty()) return false;
    }
    return !path.has_root_path();
}

// SDK v1 (D9): a pasta acima da raiz do mod pode passar por junção/link (instalação num drive mapeado, pasta do jogo
// ligada a outro disco); isso é do usuário, não do mod. A raiz e tudo abaixo dela continuam sem links/reparse points,
// e a comparação de contenção usa os caminhos canônicos.
Result<std::filesystem::path> ResolveLibrary(const std::filesystem::path& root,
                                            const std::string& relative) {
    using R = Result<std::filesystem::path>;
    std::error_code error;
    auto base = std::filesystem::absolute(root, error).lexically_normal();
    if (error) return R::err(ErrorCode::InvalidArgument, error.message());
    if (!base.has_filename() && base.has_relative_path()) base = base.parent_path(); // "mod/" -> "mod"
    const auto absolute = (base / relative).lexically_normal();
    const auto canonicalRoot = std::filesystem::canonical(base, error);
    if (error) return R::err(ErrorCode::InvalidArgument, "native library path does not exist");
    auto current = base;
    const auto inspect = [&](const std::filesystem::path& path) -> std::optional<R> {
        const auto status = std::filesystem::symlink_status(path, error);
        if (error || !std::filesystem::exists(status)) {
            return R::err(ErrorCode::InvalidArgument, "native library path does not exist");
        }
        bool link = std::filesystem::is_symlink(status);
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(path.c_str());
        link = link || attributes == INVALID_FILE_ATTRIBUTES ||
               (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#endif
        if (link) return R::err(ErrorCode::PermissionDenied,
                                "native library path cannot contain links/reparse points");
        return std::nullopt;
    };
    if (auto failure = inspect(current)) return *failure;
    for (const auto& part : absolute.lexically_relative(base)) {
        if (part.empty() || part == ".") continue;
        current /= part;
        if (auto failure = inspect(current)) return *failure;
    }
    if (!std::filesystem::is_regular_file(absolute, error) || error) {
        return R::err(ErrorCode::InvalidArgument, "native library must be a regular file");
    }
    const auto canonicalLibrary = std::filesystem::canonical(absolute, error);
    const auto inside = error ? std::filesystem::path() : canonicalLibrary.lexically_relative(canonicalRoot);
    if (inside.empty() || *inside.begin() == "..") {
        return R::err(ErrorCode::PermissionDenied, "native library must stay inside the mod directory");
    }
    // SDK-V1-INTEGRATE2 (D22/S3): devolve o caminho canônico, o mesmo da contenção acima. Quem usa o resultado
    // (authorize, LoadLibraryExW, leitura do patch_pins) não passa de novo pela junção ancestral, então trocar o alvo
    // dela depois desta checagem não muda o arquivo aberto.
    return R::ok(canonicalLibrary);
}

// SDK v1 (D13): SHA-256 do arquivo de pins (FIPS 180-4), sem depender de biblioteca do host.
std::string Sha256Hex(const std::string& data) {
    static constexpr uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string message = data;
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    message.push_back(static_cast<char>(0x80));
    while (message.size() % 64 != 56) message.push_back('\0');
    for (int shift = 56; shift >= 0; shift -= 8) message.push_back(static_cast<char>((bits >> shift) & 0xff));
    const auto rotr = [](uint32_t value, int count) { return (value >> count) | (value << (32 - count)); };
    for (size_t block = 0; block < message.size(); block += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const auto* byte = reinterpret_cast<const unsigned char*>(message.data() + block + 4 * i);
            w[i] = (uint32_t(byte[0]) << 24) | (uint32_t(byte[1]) << 16) | (uint32_t(byte[2]) << 8) | byte[3];
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    for (const uint32_t word : h) {
        for (int shift = 28; shift >= 0; shift -= 4) out.push_back(hex[(word >> shift) & 0xf]);
    }
    return out;
}

// SDK v1 (D13): JSON estrito de provider/patch-pins.json: uma lista de objetos {"name", "source_sha256"} só com
// strings. Qualquer outra forma é recusada (o arquivo é gerado pelo build do provider, nunca à mão).
class PinsReader {
  public:
    explicit PinsReader(const std::string& text) : mText(text) {}
    Result<NativePatchPins> Read() {
        NativePatchPins pins;
        Skip();
        if (!Take('[')) return Fail("expected a JSON list");
        Skip();
        if (Take(']')) return End(std::move(pins));
        for (;;) {
            std::string name, pin;
            Skip();
            if (!Take('{')) return Fail("expected an object");
            for (int field = 0; field < 2; ++field) {
                std::string key, value;
                Skip();
                if (!String(key)) return Fail("expected a key");
                Skip();
                if (!Take(':')) return Fail("expected ':'");
                Skip();
                if (!String(value)) return Fail("values must be strings");
                if (key == "name" && name.empty()) name = value;
                else if (key == "source_sha256" && pin.empty()) pin = value;
                else return Fail("each entry has exactly 'name' and 'source_sha256'");
                Skip();
                if (field == 0 && !Take(',')) return Fail("expected ','");
            }
            Skip();
            if (!Take('}')) return Fail("expected '}'");
            if (name.empty() || name.size() > 512) return Fail("invalid name");
            if (pin.size() != 64 || !std::all_of(pin.begin(), pin.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                })) {
                return Fail("source_sha256 of '" + name + "' must be 64 lowercase hex digits");
            }
            if (pins.size() >= 1024) return Fail("more than 1024 entries");
            if (!pins.emplace(name, pin).second) return Fail("duplicate name '" + name + "'");
            Skip();
            if (Take(']')) return End(std::move(pins));
            if (!Take(',')) return Fail("expected ',' or ']'");
        }
    }

  private:
    void Skip() {
        while (mPos < mText.size() && (mText[mPos] == ' ' || mText[mPos] == '\n' || mText[mPos] == '\r' ||
                                       mText[mPos] == '\t')) {
            ++mPos;
        }
    }
    bool Take(char c) {
        if (mPos < mText.size() && mText[mPos] == c) {
            ++mPos;
            return true;
        }
        return false;
    }
    bool String(std::string& out) {
        if (!Take('"')) return false;
        while (mPos < mText.size()) {
            const char c = mText[mPos++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c == '\\') {
                if (mPos >= mText.size()) return false;
                const char e = mText[mPos++];
                if (e != '"' && e != '\\' && e != '/') return false;
                out.push_back(e);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    Result<NativePatchPins> End(NativePatchPins pins) {
        Skip();
        if (mPos != mText.size()) return Fail("trailing data");
        return Result<NativePatchPins>::ok(std::move(pins));
    }
    Result<NativePatchPins> Fail(const std::string& why) {
        return Result<NativePatchPins>::err(ErrorCode::InvalidArgument,
                                            "patch_pins: " + why + " (byte " + std::to_string(mPos) + ")");
    }
    const std::string& mText;
    size_t mPos = 0;
};

std::string Short(std::string_view pin) {
    return std::string(pin.substr(0, 12)) + "...";
}

struct Writer {
    char* bytes;
    uint32_t capacity;
    uint32_t used = 0;
    bool failed = false;
};

ShipNativeStatus SHIP_NATIVE_CALL Write(void* context, const char* bytes, uint32_t length) {
    auto* writer = static_cast<Writer*>(context);
    if ((!bytes && length) || length > writer->capacity - writer->used) {
        writer->failed = true;
        return SHIP_NATIVE_LIMIT;
    }
    if (length) std::memcpy(writer->bytes + writer->used, bytes, length);
    writer->used += length;
    return SHIP_NATIVE_OK;
}
} // namespace

Result<void> ValidateNativeManifest(const NativeProviderManifest& provider) {
    if (provider.abiVersion != "1.0" && provider.abiVersion != "1.1" && provider.abiVersion != "1.2" &&
        provider.abiVersion != "1.3" && provider.abiVersion != "1.4") {
        return Result<void>::err(ErrorCode::Unsupported,
                                 "provider.abi_version must be 1.0, 1.1, 1.2, 1.3 or 1.4");
    }
    if (provider.internalAccess.size() > 64 ||
        !std::all_of(provider.internalAccess.begin(), provider.internalAccess.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
        })) {
        return Result<void>::err(ErrorCode::InvalidArgument,
                                 "provider.internal_access must be a list name such as \"nei-core\"");
    }
    if (!provider.patchPinsSha256.empty() && !IsSha256Hex(provider.patchPinsSha256)) {
        return Result<void>::err(ErrorCode::InvalidArgument, "provider.patch_pins_sha256 must be 64 hex digits");
    }
    if (!provider.patchPins.empty() && !ValidPath(provider.patchPins)) {
        return Result<void>::err(ErrorCode::PermissionDenied,
                                 "provider.patch_pins must be relative without traversal, colon or backslash");
    }
    if (!provider.hostLayoutId.empty() && !IsSha256Hex(provider.hostLayoutId)) {
        return Result<void>::err(ErrorCode::InvalidArgument,
                                 "provider.host_layout_id must be a 64-digit hex layout id");
    }
    if (provider.win64.empty() && provider.linux64.empty() && provider.macos.empty()) {
        return Result<void>::err(ErrorCode::InvalidArgument, "provider needs a platform library");
    }
    for (const auto* value : {&provider.win64, &provider.linux64, &provider.macos}) {
        if (!value->empty() && !ValidPath(*value)) {
            return Result<void>::err(ErrorCode::PermissionDenied,
                                       "provider path must be relative without traversal, colon or backslash");
        }
    }
    return Result<void>::ok();
}

Result<NativePatchPins> LoadNativePatchPins(const Manifest& manifest, const std::filesystem::path& directory) {
    using R = Result<NativePatchPins>;
    if (!manifest.provider || manifest.provider->patchPins.empty()) return R::ok(NativePatchPins{});
    const auto& provider = *manifest.provider;
    if (!ValidPath(provider.patchPins)) {
        return R::err(ErrorCode::PermissionDenied, "patch_pins path must be relative without traversal");
    }
    if (directory.empty()) return R::err(ErrorCode::InvalidArgument, "patch_pins needs the mod directory");
    auto resolved = ResolveLibrary(directory, provider.patchPins);
    if (!resolved.isOk()) {
        return R::err(resolved.code, "patch_pins " + provider.patchPins + ": " + resolved.message);
    }
    std::ifstream input(*resolved.value, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) return R::err(ErrorCode::HostFailure, "patch_pins cannot be read");
    if (text.size() > (1u << 20)) return R::err(ErrorCode::ResourceLimit, "patch_pins larger than 1 MiB");
    const auto digest = Sha256Hex(text);
    if (digest != LowerAscii(provider.patchPinsSha256)) {
        return R::err(ErrorCode::InvalidArgument, "patch_pins_sha256 does not match " + provider.patchPins + " (" +
                                                       Short(digest) + "); the file changed after packaging");
    }
    return PinsReader(text).Read();
}

Result<NativePreflight> PreflightNativeProvider(const Manifest& manifest, const std::filesystem::path& directory,
                                                const NativeProviderPolicy& policy) {
    using R = Result<NativePreflight>;
    if (!manifest.provider) return R::err(ErrorCode::InvalidArgument, "provider manifest missing");
    const auto valid = ValidateNativeManifest(*manifest.provider);
    if (!valid.isOk()) return R::err(valid.code, valid.message);
    if (const auto mismatch = LayoutMismatch(*manifest.provider, policy.publicSymbols.get())) {
        return R::err(ErrorCode::Unsupported, *mismatch);
    }
    NativePreflight result;
    const auto& provider = *manifest.provider;
    if (provider.internalAccess.empty()) return R::ok(std::move(result));
    // Mesmas regras do parser, para quem monta o Manifest em C++.
    if (manifest.kind != ModKind::CoreExtension || manifest.loadPhase != ModLoadPhase::PreGame ||
        provider.abiVersion != "1.4" || provider.hostLayoutId.empty()) {
        return R::err(ErrorCode::InvalidArgument,
                      "internal_access requires a pre_game core_extension with ABI 1.4 and host_layout_id");
    }
    const auto* hatch = policy.escapeHatch.get();
    if (!hatch || hatch->internalAccess.empty() || !hatch->internalListed || !hatch->internalPin ||
        !hatch->resolve) {
        return R::err(ErrorCode::Unsupported, "internal_access '" + provider.internalAccess +
                                                  "' needs a host with an internal access list; this host has none");
    }
    if (hatch->internalAccess != provider.internalAccess) {
        return R::err(ErrorCode::Unsupported, "internal_access '" + provider.internalAccess + "' is not offered "
                                                  "by this host (its list is '" + hatch->internalAccess + "')");
    }
    // D4: o acesso interno vale para o layout, não para um executável. Host sem layout id não confere nada.
    if (!policy.publicSymbols || !IsSha256Hex(policy.publicSymbols->layoutId)) {
        return R::err(ErrorCode::Unsupported, "internal_access needs a host that publishes its layout id");
    }
    auto pins = LoadNativePatchPins(manifest, directory);
    if (!pins.isOk()) return R::err(pins.code, pins.message);
    for (const auto& [name, pin] : *pins.value) {
        std::string hostPin;
        try {
            hostPin = hatch->internalPin(name);
        } catch (...) {
            hostPin.clear();
        }
        if (hostPin.empty()) {
            result.pinProblems.push_back("'" + name + "' is not patchable in host list '" + hatch->internalAccess +
                                         "'");
        } else if (LowerAscii(hostPin) != pin) {
            result.pinProblems.push_back("'" + name + "' changed in this host build (host " + Short(hostPin) +
                                         ", provider " + Short(pin) + ")");
        }
    }
    result.pins = std::move(*pins.value);
    return R::ok(std::move(result));
}

Result<std::unique_ptr<NativeProvider>> NativeProvider::Load(
    const Manifest& manifest, const std::filesystem::path& directory,
    const NativeProviderPolicy& policy) {
    using R = Result<std::unique_ptr<NativeProvider>>;
    if (!manifest.provider) return R::err(ErrorCode::InvalidArgument, "provider manifest missing");
    const auto valid = ValidateNativeManifest(*manifest.provider);
    if (!valid.isOk()) return R::err(valid.code, valid.message);
    if (!policy.enabled) return R::err(ErrorCode::PermissionDenied, "native mods are disabled by this host");
    // Layout (D4), acesso interno e pins (D13), tudo antes de abrir a DLL.
    auto preflight = PreflightNativeProvider(manifest, directory, policy);
    if (!preflight.isOk()) return R::err(preflight.code, preflight.message);
    if (directory.empty()) return R::err(ErrorCode::InvalidArgument, "native mod needs a source directory");
    const std::string* library = nullptr;
#if defined(_M_X64) || defined(__x86_64__)
#if defined(_WIN32)
    library = &manifest.provider->win64;
#elif defined(__APPLE__)
    library = &manifest.provider->macos;
#elif defined(__linux__)
    library = &manifest.provider->linux64;
#endif
#endif
    if (!library || library->empty()) return R::err(ErrorCode::Unsupported,
        "provider has no library for this platform/architecture (ABI 1.x: x86-64)");
    auto resolved = ResolveLibrary(directory, *library);
    if (!resolved.isOk()) return R::err(resolved.code, resolved.message);
    // Vive além dos handlers: exceções do DLL devem morrer antes de dlclose.
    std::unique_ptr<NativeProvider> instance;
    std::string failure;
    try {
        if (policy.authorize && !policy.authorize(manifest, *resolved.value)) {
            return R::err(ErrorCode::PermissionDenied, "native library authorization denied");
        }
        instance.reset(new NativeProvider());
        instance->mOwnerId = manifest.id;
        instance->mCanPublishServices = manifest.kind == ModKind::CoreExtension;
        std::set<std::pair<std::string, uint32_t>> serviceNames;
        for (const auto& service : policy.services) {
            if (service.name.empty() || !service.table || !service.size ||
                !service.version || !serviceNames.emplace(service.name, service.version).second) {
                return R::err(ErrorCode::InvalidArgument, "invalid/duplicate native host service");
            }
        }
        instance->mServices = policy.services;
        instance->mHooks = policy.hooks;
        instance->mEscapeHatch = policy.escapeHatch;
        instance->mOnProviderUnload = policy.onProviderUnload;
        const auto& abi = manifest.provider->abiVersion;
        if (manifest.kind == ModKind::CoreExtension && (abi == "1.3" || abi == "1.4")) {
            instance->mHostFingerprints = manifest.provider->hostFingerprints;
        }
        instance->mPublicSymbols = policy.publicSymbols;
        instance->mPublicAllowed = PublicSymbolsAllowed(manifest, policy.publicSymbols.get());
        instance->mInternalAllowed = !manifest.provider->internalAccess.empty();
        instance->mPatchPins = std::move(preflight.value->pins);
        if (!manifest.provider->hostFingerprints.empty()) {
            instance->Warn("provider.host_fingerprints is deprecated (SDK v1 D7/D13): it ties the package to one "
                           "soh.exe build; use internal_access + host_layout_id + patch_pins");
        }
        const auto& problems = preflight.value->pinProblems;
        for (const auto& problem : problems) instance->Warn("patch pin: " + problem);
        if (!problems.empty()) {
            instance->mPinsStale = problems.front() + (problems.size() > 1
                ? " and " + std::to_string(problems.size() - 1) + " more" : std::string());
            instance->Warn("every install_patch of this provider will be refused: its patch_pins do not match this "
                           "host build; rebuild the provider against this host");
        }
#ifdef _WIN32
        // Não procurar dependências no CWD/PATH do processo.
        instance->mLibrary = LoadLibraryExW(resolved.value->c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!instance->mLibrary) return R::err(ErrorCode::HostFailure,
            "cannot load native library: Windows error " + std::to_string(GetLastError()));
        const auto query = reinterpret_cast<ShipNativeQueryFn>(
            GetProcAddress(static_cast<HMODULE>(instance->mLibrary), "ShipNative_Query"));
#else
        instance->mLibrary = dlopen(resolved.value->c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!instance->mLibrary) return R::err(ErrorCode::HostFailure, "cannot load native library");
        const auto query = reinterpret_cast<ShipNativeQueryFn>(dlsym(instance->mLibrary, "ShipNative_Query"));
#endif
        if (!query) return R::err(ErrorCode::Unsupported, "ShipNative_Query export missing");
        RegisterNativeModule(instance->mOwnerId.c_str(), instance->mLibrary);
        const auto* descriptor = query();
        const uint32_t requiredMinor = abi == "1.4" ? 4u : abi == "1.3" ? 3u : abi == "1.2" ? 2u
                                     : abi == "1.1" ? 1u : 0u;
        if (!descriptor || descriptor->size < sizeof(ShipNativeDescriptor) ||
            descriptor->abi_major != SHIP_NATIVE_ABI_MAJOR ||
            descriptor->abi_minor > SHIP_NATIVE_ABI_MINOR ||
            descriptor->abi_minor < requiredMinor || !descriptor->init || !descriptor->shutdown) {
            return R::err(ErrorCode::Unsupported, "native provider ABI/descriptor incompatible");
        }
        instance->mRuntime = {sizeof(ShipNativeRuntime), SHIP_NATIVE_ABI_MAJOR,
            SHIP_NATIVE_ABI_MINOR, instance.get(), &Register, &GetService, &RegisterService,
            &RegisterHook, &UnregisterHook, &DeclareHookPoint, &DispatchHook,
            &GetHostFingerprint, &ResolveSymbol, &InstallPatch, &RemovePatch};
        // Guardar shutdown ANTES de init: rollback inclui inicialização parcial.
        instance->mShutdown = descriptor->shutdown;
        ShipNativeStatus result = SHIP_NATIVE_FAILURE;
        ShipNativeStatus activated = SHIP_NATIVE_OK;
        {
            // Os desvios instalados no init ativam juntos quando ele retorna. Init que falha (ou lança) tira os
            // seus antes de fechar o lote, e nenhum chega a rodar.
            EscapeBatch batch(instance->PatchingAllowed() ? instance->mEscapeHatch.get() : nullptr,
                              instance->mOwnerId);
            const bool deferred = batch.Active();
            bool removed = true;
            try {
                const NativeActivityScope activity(instance->mOwnerId.c_str(), "init", nullptr);
                result = descriptor->init(&instance->mRuntime, &instance->mInstance);
            } catch (...) {
                instance->mInitializing = false;
                removed = instance->RemovePatches(deferred);
                activated = batch.Commit();
                if (deferred && removed && activated == SHIP_NATIVE_OK) instance->mPatches.clear();
                throw;
            }
            instance->mInitializing = false;
            if (result != SHIP_NATIVE_OK || instance->mRegistrationFailed) {
                removed = instance->RemovePatches(deferred);
            }
            activated = batch.Commit();
            if (deferred && removed && activated == SHIP_NATIVE_OK &&
                (result != SHIP_NATIVE_OK || instance->mRegistrationFailed)) {
                instance->mPatches.clear();
            }
        }
        if (result != SHIP_NATIVE_OK || instance->mRegistrationFailed) {
            const auto unloaded = instance->Unload();
            if (!unloaded.isOk()) {
                std::fprintf(stderr, "[ERROR][%s] native provider rollback remains pending; state kept alive\n",
                             instance->mOwnerId.c_str());
                instance.release();
            }
            return R::err(ErrorCode::HostFailure, "native provider initialization/registration failed");
        }
        if (activated != SHIP_NATIVE_OK) {
            const auto unloaded = instance->Unload();
            if (!unloaded.isOk()) {
                std::fprintf(stderr, "[ERROR][%s] native provider rollback remains pending; state kept alive\n",
                             instance->mOwnerId.c_str());
                instance.release();
            }
            return R::err(ErrorCode::HostFailure, "native provider patches could not be activated");
        }
        return R::ok(std::move(instance));
    } catch (const std::exception& exception) {
        failure = std::string("native provider exception: ") + exception.what();
    } catch (...) {
        failure = "native provider initialization threw an exception";
    }
    // Fora dos handlers, com a exceção já destruída: o rollback segue a mesma quarentena dos outros caminhos.
    if (instance && !instance->Unload().isOk()) {
        std::fprintf(stderr, "[ERROR][%s] native provider rollback remains pending; state kept alive\n",
                     instance->mOwnerId.c_str());
        instance.release();
    }
    return R::err(ErrorCode::HostFailure, failure);
}

NativeProvider::~NativeProvider() {
    const auto unloaded = Unload();
    if (!unloaded.isOk()) {
        std::fprintf(stderr, "[ERROR][%s] native provider unload remains pending; owner must keep state alive\n",
                     mOwnerId.c_str());
    }
}

Result<void> NativeProvider::PrepareUnload() noexcept {
    if (mUnloadComplete) return Result<void>::ok();
    mInitializing = false;
    mUnloading = true;
    // Antes do shutdown: nenhum callback pode chegar a uma instância desmontando.
    if (mHooks) {
        try { mHooks->RemoveOwner(mOwnerId); } catch (...) { /* Repetir como defesa depois do shutdown. */ }
    }
    // Patches saem na ordem inversa, também antes do shutdown, num lote só. Sem confirmação completa, a DLL
    // fica carregada: um detour não pode apontar para código liberado.
    bool patchesRemoved = true;
    if (!mPatches.empty() || mPatchCleanupNeeded) {
        EscapeBatch batch(mEscapeHatch.get(), mOwnerId);
        const bool deferred = batch.Active();
        patchesRemoved = RemovePatches(deferred);
        const auto committed = batch.Commit();
        if (deferred && patchesRemoved && committed == SHIP_NATIVE_OK) {
            mPatches.clear();
            mPatchCleanupNeeded = false;
        }
        patchesRemoved = patchesRemoved && committed == SHIP_NATIVE_OK && mPatches.empty() &&
                         !mPatchCleanupNeeded;
    }
    if (!patchesRemoved) {
        return Result<void>::err(ErrorCode::HostFailure,
                                 "native provider patches remain installed; unload quarantined");
    }
    return Result<void>::ok();
}

Result<void> NativeProvider::Unload() noexcept {
    if (mUnloadComplete) return Result<void>::ok();
    const auto prepared = PrepareUnload();
    if (!prepared.isOk()) return prepared;
    mFunctions.clear();
    if (mOnProviderUnload) {
        try { mOnProviderUnload(mOwnerId); } catch (...) { /* O unload continua seguro. */ }
    }
    if (mShutdown) {
        const auto shutdown = std::exchange(mShutdown, nullptr);
        const NativeActivityScope activity(mOwnerId.c_str(), "shutdown", nullptr);
        try { shutdown(mInstance); } catch (...) { /* Não atravessar a fronteira do host. */ }
        mInstance = nullptr;
    }
    // Defesa contra providers que tentem registrar callbacks durante shutdown.
    if (mHooks) {
        try { mHooks->RemoveOwner(mOwnerId); } catch (...) { /* O bloqueio em RegisterHook é a garantia primária. */ }
    }
    if (!mPatches.empty()) {
        return Result<void>::err(ErrorCode::HostFailure,
                                 "native provider installed a patch during shutdown; unload quarantined");
    }
    if (mLibrary) {
        UnregisterNativeModule(mLibrary);
#ifdef _WIN32
        FreeLibrary(static_cast<HMODULE>(mLibrary));
#else
        dlclose(mLibrary);
#endif
        mLibrary = nullptr;
    }
    mUnloadComplete = true;
    return Result<void>::ok();
}

bool NativeProvider::RemovePatches(bool deferred) noexcept {
    if (mPatches.empty()) return true;
    if (!mEscapeHatch || !mEscapeHatch->remove) return false;
    bool clean = true;
    for (size_t index = mPatches.size(); index > 0; --index) {
        ShipNativeStatus status = SHIP_NATIVE_FAILURE;
        try { status = mEscapeHatch->remove(mPatches[index - 1]); }
        catch (...) { /* Seguir removendo os demais. */ }
        if (status == SHIP_NATIVE_OK) {
            if (!deferred) mPatches.erase(mPatches.begin() + static_cast<std::ptrdiff_t>(index - 1));
        } else {
            clean = false;
        }
    }
    return clean;
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::Register(
    void* context, const char* name, ShipNativeFunction function, void* user) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (!self->mInitializing) return SHIP_NATIVE_FAILURE;
    try {
        if (!name || !*name || std::strlen(name) > 128 || !function || self->mFunctions.size() >= 256 ||
            !self->mFunctions.emplace(name, Function{function, user}).second) {
            self->mRegistrationFailed = true;
            return SHIP_NATIVE_INVALID_ARGUMENT;
        }
        return SHIP_NATIVE_OK;
    } catch (...) {
        self->mRegistrationFailed = true;
        return SHIP_NATIVE_FAILURE;
    }
}

const void* SHIP_NATIVE_CALL NativeProvider::GetService(
    void* context, const char* name, uint32_t version, uint32_t minimumSize) noexcept {
    const auto* self = static_cast<NativeProvider*>(context);
    if (!self || !name || self->mThread != std::this_thread::get_id()) return nullptr;
    for (const auto& service : self->mServices) {
        if (service.name == name && service.version == version && service.size >= minimumSize) {
            return service.table;
        }
    }
    return nullptr;
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::RegisterService(
    void* context, const char* name, uint32_t version, uint32_t size,
    const void* table) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id() || !self->mInitializing) {
        return SHIP_NATIVE_FAILURE;
    }
    if (!self->mCanPublishServices) return SHIP_NATIVE_UNSUPPORTED;
    try {
        if (!name || !*name || std::strlen(name) > 128 || !version || !size || !table ||
            self->mPublishedServices.size() >= 64) {
            self->mRegistrationFailed = true;
            return SHIP_NATIVE_INVALID_ARGUMENT;
        }
        const auto duplicate = std::find_if(
            self->mPublishedServices.begin(), self->mPublishedServices.end(),
            [name, version](const NativeHostService& service) {
                return service.name == name && service.version == version;
            });
        if (duplicate != self->mPublishedServices.end()) {
            self->mRegistrationFailed = true;
            return SHIP_NATIVE_INVALID_ARGUMENT;
        }
        self->mPublishedServices.push_back({name, version, size, table, self->mOwnerId});
        return SHIP_NATIVE_OK;
    } catch (...) {
        self->mRegistrationFailed = true;
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::RegisterHook(
    void* context, const ShipNativeHookSpec* spec, uint64_t* handle) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (self->mUnloading) return SHIP_NATIVE_FAILURE;
    if (!self->mHooks) return SHIP_NATIVE_UNSUPPORTED;
    if (!spec) return SHIP_NATIVE_INVALID_ARGUMENT;
    try {
        return self->mHooks->Register(self->mOwnerId, *spec, handle);
    } catch (...) {
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::UnregisterHook(void* context, uint64_t handle) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (!self->mHooks) return SHIP_NATIVE_UNSUPPORTED;
    try {
        return self->mHooks->Unregister(self->mOwnerId, handle);
    } catch (...) {
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::DeclareHookPoint(
    void* context, const ShipNativeHookPointSpec* spec, uint64_t* point) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id() || !self->mInitializing) {
        return SHIP_NATIVE_FAILURE;
    }
    if (!self->mCanPublishServices || !self->mHooks) return SHIP_NATIVE_UNSUPPORTED;
    if (!spec) {
        self->mRegistrationFailed = true;
        return SHIP_NATIVE_INVALID_ARGUMENT;
    }
    try {
        const auto status = self->mHooks->DeclarePoint(self->mOwnerId, *spec, point);
        if (status != SHIP_NATIVE_OK) self->mRegistrationFailed = true;
        return status;
    } catch (...) {
        self->mRegistrationFailed = true;
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::DispatchHook(
    void* context, uint64_t point, void* payload, uint32_t payloadSize,
    ShipNativeHookOriginalFn original, void* originalContext) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (!self->mHooks) return SHIP_NATIVE_UNSUPPORTED;
    if (!self->mHooks->IsOwnerOf(self->mOwnerId, point)) return SHIP_NATIVE_INVALID_ARGUMENT;
    return self->mHooks->Dispatch(point, payload, payloadSize, original, originalContext);
}

bool NativeProvider::EscapeHatchAllowed() noexcept {
    if (!mEscapeChecked) {
        mEscapeChecked = true;
        try {
            if (mEscapeHatch && mEscapeHatch->fingerprint && !mHostFingerprints.empty()) {
                const auto current = mEscapeHatch->fingerprint();
                mEscapeAllowed = !current.empty() &&
                    std::find(mHostFingerprints.begin(), mHostFingerprints.end(), current) != mHostFingerprints.end();
            }
        } catch (...) {
            mEscapeAllowed = false;
        }
    }
    return mEscapeAllowed;
}

bool NativeProvider::PatchingAllowed() noexcept {
    if (EscapeHatchAllowed()) return true;
    return mInternalAllowed && mEscapeHatch && mEscapeHatch->install && mEscapeHatch->remove;
}

void NativeProvider::Warn(const std::string& message) noexcept {
    try {
        if (mEscapeHatch && mEscapeHatch->warn) {
            mEscapeHatch->warn(mOwnerId, message);
            return;
        }
    } catch (...) { /* Cai no stderr. */ }
    std::fprintf(stderr, "[WARN][%s] %s\n", mOwnerId.c_str(), message.c_str());
}

// SDK v1 (D13): pelo acesso interno, só desvia endereço que este provider resolveu por nome, com nome desviável na
// lista do host e pin declarado igual ao do host, e só se todos os pins do pacote batem (as funções do fork andam
// juntas: um pin divergente, mesmo de função que não é desviada direto, recusa todos). Fora disso: UNSUPPORTED e o
// motivo no log.
ShipNativeStatus NativeProvider::CheckPin(uintptr_t target) noexcept {
    try {
        const auto named = mResolvedNames.find(target);
        if (named == mResolvedNames.end()) {
            Warn("install_patch refused: the target was not resolved by name through resolve_symbol");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        const std::string& name = named->second;
        if (name.empty()) {
            Warn("install_patch refused: the target address answers to more than one name (folded function)");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        const std::string hostPin = mEscapeHatch->internalPin ? LowerAscii(mEscapeHatch->internalPin(name)) : "";
        if (hostPin.empty()) {
            Warn("install_patch refused: '" + name + "' is not patchable in host list '" +
                 mEscapeHatch->internalAccess + "'");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        if (!mPinsStale.empty()) {
            Warn("install_patch refused: '" + name + "': the provider's patch_pins do not match this host build (" +
                 mPinsStale + "); rebuild the provider against this host");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        const auto declared = mPatchPins.find(name);
        if (declared == mPatchPins.end()) {
            Warn("install_patch refused: no pin for '" + name + "' in the provider's patch_pins");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        if (declared->second != hostPin) {
            Warn("install_patch refused: '" + name + "' changed in this host build (host pin " + Short(hostPin) +
                 ", provider pin " + Short(declared->second) + "); rebuild the provider against this host");
            return SHIP_NATIVE_UNSUPPORTED;
        }
        return SHIP_NATIVE_OK;
    } catch (...) {
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::GetHostFingerprint(
    void* context, char* output, uint32_t capacity, uint32_t* outputSize) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (!outputSize || (!output && capacity)) return SHIP_NATIVE_INVALID_ARGUMENT;
    *outputSize = 0;
    if (!self->mEscapeHatch || !self->mEscapeHatch->fingerprint) return SHIP_NATIVE_UNSUPPORTED;
    try {
        const auto text = self->mEscapeHatch->fingerprint();
        if (text.empty()) return SHIP_NATIVE_UNSUPPORTED;
        *outputSize = static_cast<uint32_t>(text.size());
        if (!output) return SHIP_NATIVE_OK;
        if (capacity < text.size()) return SHIP_NATIVE_LIMIT;
        std::memcpy(output, text.data(), text.size());
        return SHIP_NATIVE_OK;
    } catch (...) {
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::ResolveSymbol(
    void* context, const char* name, uintptr_t* address) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (address) *address = 0;
    const bool publicPath = self->mPublicAllowed;
    const bool internalPath = self->mInternalAllowed && self->mEscapeHatch && self->mEscapeHatch->resolve &&
                              self->mEscapeHatch->internalListed;
    const bool privatePath = self->EscapeHatchAllowed() && self->mEscapeHatch->resolve;
    if (!publicPath && !internalPath && !privatePath) return SHIP_NATIVE_UNSUPPORTED;
    if (!name || !*name || std::strlen(name) > 512 || !address) return SHIP_NATIVE_INVALID_ARGUMENT;
    // Nome resolvido fica guardado para o pin do install_patch (D13).
    // Dois nomes no mesmo endereço (função dobrada) ficam sem nome: o pin não sabe qual fonte vale e recusa.
    const auto remember = [self, name, address]() noexcept {
        try {
            const auto [it, inserted] = self->mResolvedNames.emplace(*address, name);
            if (!inserted && it->second != name) it->second.clear();
        } catch (...) { /* Sem nome, o pin recusa o desvio desse endereço. */ }
        return SHIP_NATIVE_OK;
    };
    // Público primeiro, só com nome simples: "arquivo.c!Nome" nunca entra pelo layout.
    if (publicPath && !std::strchr(name, '!')) {
        ShipNativeStatus status = SHIP_NATIVE_FAILURE;
        try {
            status = self->mPublicSymbols->resolve(name, address);
        } catch (...) {
            status = SHIP_NATIVE_FAILURE;
        }
        if (status == SHIP_NATIVE_OK && *address) return remember();
        *address = 0;
        // Falha do catálogo não abre o caminho privado; só nome fora dele segue para o hash.
        if (status != SHIP_NATIVE_UNSUPPORTED) return status == SHIP_NATIVE_OK ? SHIP_NATIVE_FAILURE : status;
    }
    // D13: acesso interno, só para nome da lista do host. Quem confere o par executável/tabela é o host.
    if (internalPath) {
        bool listed = false;
        try {
            listed = self->mEscapeHatch->internalListed(name);
        } catch (...) {
            listed = false;
        }
        if (listed) {
            try {
                const auto status = self->mEscapeHatch->resolve(name, address);
                if (status == SHIP_NATIVE_OK && *address) return remember();
                *address = 0;
                return status == SHIP_NATIVE_OK ? SHIP_NATIVE_FAILURE : status;
            } catch (...) {
                *address = 0;
                return SHIP_NATIVE_FAILURE;
            }
        }
    }
    if (!privatePath) return SHIP_NATIVE_UNSUPPORTED;
    try {
        const auto status = self->mEscapeHatch->resolve(name, address);
        if (status != SHIP_NATIVE_OK) {
            *address = 0;
            return status;
        }
        return remember();
    } catch (...) {
        *address = 0;
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::InstallPatch(
    void* context, uintptr_t target, void* detour, void** original, uint64_t* patch) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (self->mUnloading) return SHIP_NATIVE_FAILURE;
    if (!self->PatchingAllowed() || !self->mEscapeHatch->install || !self->mEscapeHatch->remove) {
        return SHIP_NATIVE_UNSUPPORTED;
    }
    if (!target || !detour || !original || !patch) return SHIP_NATIVE_INVALID_ARGUMENT;
    if (self->mPatches.size() >= kMaxPatchesPerProvider) return SHIP_NATIVE_LIMIT;
    // Fingerprint (depreciado) segue sem pin; o acesso interno exige pin por função, mesmo com fingerprint válido
    // (SDK-V1-INTEGRATE2, D22/N4: declarar os dois não escapa do D20).
    if (self->mInternalAllowed || !self->EscapeHatchAllowed()) {
        const auto pinned = self->CheckPin(target);
        if (pinned != SHIP_NATIVE_OK) return pinned;
    }
    try {
        self->mPatches.reserve(self->mPatches.size() + 1);
        uint64_t id = 0;
        const auto status = self->mEscapeHatch->install(self->mOwnerId, target, detour, original, &id);
        if (status != SHIP_NATIVE_OK) {
            self->mPatchCleanupNeeded = self->mEscapeHatch->beginBatch && self->mEscapeHatch->commitBatch;
            return status;
        }
        self->mPatches.push_back(id);
        *patch = id;
        return SHIP_NATIVE_OK;
    } catch (...) {
        self->mPatchCleanupNeeded = self->mEscapeHatch->beginBatch && self->mEscapeHatch->commitBatch;
        return SHIP_NATIVE_FAILURE;
    }
}

ShipNativeStatus SHIP_NATIVE_CALL NativeProvider::RemovePatch(void* context, uint64_t patch) noexcept {
    auto* self = static_cast<NativeProvider*>(context);
    if (!self || self->mThread != std::this_thread::get_id()) return SHIP_NATIVE_FAILURE;
    if (!self->PatchingAllowed()) return SHIP_NATIVE_UNSUPPORTED;
    const auto found = std::find(self->mPatches.begin(), self->mPatches.end(), patch);
    if (found == self->mPatches.end()) return SHIP_NATIVE_INVALID_ARGUMENT;
    try {
        const auto status = self->mEscapeHatch->remove(patch);
        if (status == SHIP_NATIVE_OK) self->mPatches.erase(found);
        return status;
    } catch (...) {
        return SHIP_NATIVE_FAILURE;
    }
}

bool NativeProvider::CanAccessServiceFrom(std::string_view owner) const noexcept {
    return std::any_of(mServices.begin(), mServices.end(), [&owner](const NativeHostService& service) {
        return service.owner == owner;
    });
}

bool NativeProvider::Has(std::string_view name) const noexcept {
    return mThread == std::this_thread::get_id() && !mInitializing && mFailures < 3 &&
           mFunctions.find(name) != mFunctions.end();
}

NativeCallResult NativeProvider::Call(std::string_view name, const char* request, uint32_t length,
                                     char* response, uint32_t capacity) noexcept {
    if (mThread != std::this_thread::get_id() || mInitializing || mCalling || mFailures >= 3) {
        return {ErrorCode::InvalidState, 0};
    }
    if ((!request && length) || !response || length > SHIP_NATIVE_MAX_BYTES) {
        return {ErrorCode::InvalidArgument, 0};
    }
    const auto function = mFunctions.find(name);
    if (function == mFunctions.end()) return {ErrorCode::InvalidHandle, 0};
    Writer writer{response, std::min(capacity, SHIP_NATIVE_MAX_BYTES)};
    mCalling = true;
    ShipNativeStatus status = SHIP_NATIVE_FAILURE;
    const NativeActivityScope activity(mOwnerId.c_str(), "call", function->first.c_str());
    try {
        status = function->second.callback(function->second.user, request, length, Write, &writer);
    } catch (...) { status = SHIP_NATIVE_FAILURE; }
    mCalling = false;
    if (writer.failed || status == SHIP_NATIVE_LIMIT) return {ErrorCode::ResourceLimit, 0};
    if (status == SHIP_NATIVE_INVALID_ARGUMENT) return {ErrorCode::InvalidArgument, 0};
    if (status == SHIP_NATIVE_UNSUPPORTED) return {ErrorCode::Unsupported, 0};
    if (status != SHIP_NATIVE_OK) { ++mFailures; return {ErrorCode::HostFailure, 0}; }
    mFailures = 0;
    return {ErrorCode::Ok, writer.used};
}
} // namespace ShipLua
