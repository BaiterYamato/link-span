// SDK v1 (D13): acesso interno sem fingerprint (internal_access + host_layout_id) e pin por função (patch_pins).
// Usa NativeProvider::Load direto, com um escape hatch falso, e a fixture InternalFixture.c (ABI 1.4).
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "shiplua/manifest/ManifestParser.h"
#include "shiplua/native/NativeProvider.h"
#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#endif

namespace fs = std::filesystem;
using namespace ShipLua;

namespace {
int failures = 0;
void Check(bool ok, const std::string& message) {
    if (!ok) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

const std::string kLayout(64, 'a');
const std::string kPinTarget = std::string(63, '1') + "2";
const std::string kPinChanged = std::string(63, '3') + "4";
const std::string kHostPinChanged(64, '9');

// Corpos diferentes: com /OPT:ICF três funções vazias viram um endereço só.
volatile int gHostCalls = 0;
void HostTarget() {
    gHostCalls = gHostCalls + 1;
}
void HostChanged() {
    gHostCalls = gHostCalls + 2;
}
void HostPlain() {
    gHostCalls = gHostCalls + 3;
}

// SHA-256 conhecido para o conteúdo exato que WritePins grava (conferido também pelo próprio Load).
std::string Sha256Of(const std::string& text);

std::string PinsJson(const std::string& changedPin) {
    return "[\n {\"name\": \"Target\", \"source_sha256\": \"" + kPinTarget + "\"},\n"
           " {\"name\": \"Changed\", \"source_sha256\": \"" + changedPin + "\"}\n]\n";
}

struct Fixture {
    fs::path root;
    fs::path library;
    std::vector<std::string> warnings;
    std::vector<uintptr_t> installed;
    std::shared_ptr<NativeEscapeHatch> hatch;
    std::shared_ptr<NativePublicSymbols> symbols;
    NativeProviderPolicy policy;

    Fixture(fs::path rootDir, fs::path dll) : root(std::move(rootDir)), library(std::move(dll)) {
        hatch = std::make_shared<NativeEscapeHatch>();
        hatch->fingerprint = [] { return std::string(64, 'f'); };
        hatch->resolve = [](const char* name, uintptr_t* address) {
            const std::map<std::string, uintptr_t> table = {
                {"Target", reinterpret_cast<uintptr_t>(&HostTarget)},
                {"Changed", reinterpret_cast<uintptr_t>(&HostChanged)},
                {"Plain", reinterpret_cast<uintptr_t>(&HostPlain)},
                {"Unlisted", reinterpret_cast<uintptr_t>(&HostPlain) + 1},
            };
            const auto found = table.find(name);
            if (found == table.end()) return SHIP_NATIVE_UNSUPPORTED;
            *address = found->second;
            return SHIP_NATIVE_OK;
        };
        hatch->install = [this](std::string_view, uintptr_t target, void*, void** original, uint64_t* patch) {
            installed.push_back(target);
            *original = reinterpret_cast<void*>(target);
            *patch = installed.size();
            return SHIP_NATIVE_OK;
        };
        hatch->remove = [](uint64_t) { return SHIP_NATIVE_OK; };
        hatch->internalAccess = "nei-core";
        hatch->internalListed = [](std::string_view name) {
            return name == "Target" || name == "Changed" || name == "Plain";
        };
        hatch->internalPin = [](std::string_view name) -> std::string {
            if (name == "Target") return kPinTarget;
            if (name == "Changed") return kHostPinChanged;
            return {};
        };
        hatch->warn = [this](std::string_view, std::string_view message) { warnings.emplace_back(message); };
        symbols = std::make_shared<NativePublicSymbols>();
        symbols->layoutId = kLayout;
        symbols->resolve = [](const char*, uintptr_t*) { return SHIP_NATIVE_UNSUPPORTED; };
        policy.enabled = true;
        policy.escapeHatch = hatch;
        policy.publicSymbols = symbols;
    }

    // Pacote com DLL, pins e manifesto; `provider` acrescenta linhas a [provider].
    fs::path Make(const std::string& name, const std::string& provider, const std::string& pins,
                  const std::string& pinsSha) {
        const auto dir = root / name;
        fs::create_directories(dir / "provider");
        fs::copy_file(library, dir / "provider/module.bin", fs::copy_options::overwrite_existing);
        std::ofstream(dir / "provider/patch-pins.json", std::ios::binary) << pins;
        std::ofstream(dir / "manifest.toml", std::ios::binary)
            << "id='test." << name << "'\nname='t'\nversion='1.0.0'\napi='>=0.5 <1.0'\nentrypoint='main.lua'\n"
            << "kind='core_extension'\nload_phase='pre_game'\n[provider]\nabi_version='1.4'\n"
            << "win64='provider/module.bin'\nlinux64='provider/module.bin'\nmacos='provider/module.bin'\n"
            << provider << (pinsSha.empty() ? "" : "patch_pins='provider/patch-pins.json'\npatch_pins_sha256='" +
                                                     pinsSha + "'\n");
        return dir;
    }

    Result<Manifest> Parse(const fs::path& dir) {
        return ParseManifestFile((dir / "manifest.toml").string());
    }

    std::string Report(NativeProvider& provider) {
        char buffer[256] = {};
        const auto result = provider.Call("report", nullptr, 0, buffer, sizeof(buffer));
        return result.code == ErrorCode::Ok ? std::string(buffer, result.size) : "call failed";
    }
};

bool Contains(const std::vector<std::string>& lines, const std::string& text) {
    for (const auto& line : lines) {
        if (line.find(text) != std::string::npos) return true;
    }
    return false;
}

#ifdef _WIN32
// Junção NTFS (mount point) sem cmd nem privilégio de symlink, como em NativeProviderTests.cpp. RemoveDirectoryW
// apaga só o link.
bool MakeJunction(const fs::path& link, const fs::path& target) {
    std::error_code error;
    if (!fs::create_directory(link, error) || error) return false;
    const std::wstring print = fs::absolute(target).lexically_normal().wstring();
    const std::wstring substitute = L"\\??\\" + print;
    const size_t pathBytes = (substitute.size() + 1 + print.size() + 1) * sizeof(wchar_t);
    std::vector<unsigned char> buffer(16 + pathBytes, 0);
    auto put16 = [&](size_t offset, size_t value) {
        buffer[offset] = static_cast<unsigned char>(value & 0xFF);
        buffer[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
    };
    const DWORD tag = IO_REPARSE_TAG_MOUNT_POINT;
    std::memcpy(buffer.data(), &tag, sizeof(tag));
    put16(4, 8 + pathBytes);
    put16(8, 0);
    put16(10, substitute.size() * sizeof(wchar_t));
    put16(12, (substitute.size() + 1) * sizeof(wchar_t));
    put16(14, print.size() * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16, substitute.c_str(), substitute.size() * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16 + (substitute.size() + 1) * sizeof(wchar_t), print.c_str(),
                print.size() * sizeof(wchar_t));
    HANDLE handle = CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        RemoveDirectoryW(link.c_str());
        return false;
    }
    DWORD returned = 0;
    const bool ok = DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, buffer.data(), static_cast<DWORD>(buffer.size()),
                                    nullptr, 0, &returned, nullptr) != 0;
    CloseHandle(handle);
    if (!ok) RemoveDirectoryW(link.c_str());
    return ok;
}
#endif
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: native_internal_access_tests <InternalFixture module>\n";
        return 2;
    }
    const auto root = fs::temp_directory_path() / ("shiplua-internal-" + std::to_string(::time(nullptr)));
    fs::remove_all(root);
    fs::create_directories(root);
    Fixture fx(root, argv[1]);
    const std::string layoutLine = "host_layout_id='" + kLayout + "'\n";
    const std::string access = "internal_access='nei-core'\n";
    const auto pins = PinsJson(kPinChanged);
    const auto shaPins = Sha256Of(pins);

    // Sem o SHA certo o pacote é recusado antes de abrir a DLL.
    {
        const auto dir = fx.Make("badsha", layoutLine + access, pins, std::string(64, '0'));
        const auto manifest = fx.Parse(dir);
        Check(manifest.isOk(), "manifest with patch pins parses: " + manifest.message);
        const auto loaded = NativeProvider::Load(*manifest.value, dir, fx.policy);
        Check(!loaded.isOk() && loaded.message.find("patch_pins_sha256 does not match") != std::string::npos,
              "pins file with another SHA-256 is refused: " + loaded.message);
    }

    // Pacote certo (todos os pins batem): desvia o que tem pin; nome sem pin no host e endereço cru recusam.
    const auto goodPins = PinsJson(kHostPinChanged);
    {
        const auto dir = fx.Make("ok", layoutLine + access, goodPins, Sha256Of(goodPins));
        const auto manifest = fx.Parse(dir);
        Check(manifest.isOk() && manifest.value->warnings.empty(), "internal access manifest parses clean");
        const auto preflight = PreflightNativeProvider(*manifest.value, dir, fx.policy);
        Check(preflight.isOk() && preflight.value->pins.size() == 2 && preflight.value->pinProblems.empty(),
              "preflight accepts matching pins");
        fx.warnings.clear();
        auto loaded = NativeProvider::Load(*manifest.value, dir, fx.policy);
        Check(loaded.isOk(), "internal access provider loads without host_fingerprints: " + loaded.message);
        if (loaded.isOk()) {
            const auto report = fx.Report(**loaded.value);
            Check(report == "target=0:0 changed=0:0 plain=0:2 raw=2 unlisted=2",
                  "pinned functions are patched; others UNSUPPORTED: " + report);
            Check(fx.installed.size() == 2 && fx.installed[0] == reinterpret_cast<uintptr_t>(&HostTarget) &&
                      fx.installed[1] == reinterpret_cast<uintptr_t>(&HostChanged),
                  "the escape hatch received only the pinned targets");
            Check(Contains(fx.warnings, "'Plain' is not patchable in host list 'nei-core'"),
                  "unpinnable name is refused with a clear message");
            Check(Contains(fx.warnings, "not resolved by name"), "raw address is refused with a clear message");
            Check(!Contains(fx.warnings, "deprecated"), "no deprecation warning without host_fingerprints");
            Check((*loaded.value)->Unload().isOk(), "internal provider unloads");
        }
    }

    // Um pin divergente: a carga avisa e nenhum desvio do provider passa, nem o de pin igual.
    {
        const auto dir = fx.Make("stale", layoutLine + access, pins, shaPins);
        const auto manifest = fx.Parse(dir);
        const auto preflight = PreflightNativeProvider(*manifest.value, dir, fx.policy);
        Check(preflight.isOk() && preflight.value->pinProblems.size() == 1 &&
                  preflight.value->pinProblems[0].find("'Changed' changed in this host build") != std::string::npos,
              "preflight reports exactly the divergent pin");
        fx.warnings.clear();
        const auto before = fx.installed.size();
        auto loaded = NativeProvider::Load(*manifest.value, dir, fx.policy);
        Check(loaded.isOk(), "provider with a stale pin still loads (it only cannot patch): " + loaded.message);
        if (loaded.isOk()) {
            const auto report = fx.Report(**loaded.value);
            Check(report == "target=0:2 changed=0:2 plain=0:2 raw=2 unlisted=2",
                  "a divergent pin refuses every patch: " + report);
            Check(fx.installed.size() == before, "nothing reached the escape hatch");
            Check(Contains(fx.warnings, "'Changed' changed in this host build"), "load names the divergent pin");
            Check(Contains(fx.warnings, "install_patch refused: 'Target': the provider's patch_pins do not match"),
                  "divergent pin is refused with a clear message");
            Check((*loaded.value)->Unload().isOk(), "stale provider unloads");
        }
    }

    // internal_access sem host_layout_id: o parser recusa.
    {
        const auto dir = fx.Make("nolayout", access, pins, shaPins);
        const auto manifest = fx.Parse(dir);
        Check(!manifest.isOk() && manifest.message.find("internal_access requires provider.host_layout_id") !=
                                      std::string::npos,
              "internal_access without host_layout_id is refused: " + manifest.message);
    }

    // Layout diferente: desligado antes da DLL, mesmo com acesso interno e pins certos.
    {
        const auto dir = fx.Make("otherlayout", "host_layout_id='" + std::string(64, 'b') + "'\n" + access, pins,
                                 shaPins);
        const auto manifest = fx.Parse(dir);
        const auto loaded = manifest.isOk() ? NativeProvider::Load(*manifest.value, dir, fx.policy)
                                            : Result<std::unique_ptr<NativeProvider>>::err(manifest.code, "");
        Check(!loaded.isOk() && loaded.message.find("differs from this host's layout") != std::string::npos,
              "divergent layout is refused: " + loaded.message);
        Check(fx.installed.size() == 2, "nothing patched for the divergent layout");
    }

    // Lista que o host não oferece; host sem lista.
    {
        const auto dir = fx.Make("otherlist", layoutLine + "internal_access='other-list'\n", pins, shaPins);
        const auto manifest = fx.Parse(dir);
        const auto loaded = NativeProvider::Load(*manifest.value, dir, fx.policy);
        Check(!loaded.isOk() && loaded.message.find("is not offered by this host") != std::string::npos,
              "unknown internal list is refused: " + loaded.message);
        auto bare = fx.policy;
        auto plainHatch = std::make_shared<NativeEscapeHatch>(*fx.hatch);
        plainHatch->internalAccess.clear();
        bare.escapeHatch = plainHatch;
        const auto ok = fx.Make("nolist", layoutLine + access, pins, shaPins);
        const auto noList = NativeProvider::Load(*fx.Parse(ok).value, ok, bare);
        Check(!noList.isOk() && noList.message.find("needs a host with an internal access list") != std::string::npos,
              "host without internal list refuses: " + noList.message);
    }

    // host_fingerprints continua aceito, com aviso de depreciado (parser e carga).
    {
        const auto dir = fx.Make("fingerprint", layoutLine + "host_fingerprints=['" + std::string(64, 'f') + "']\n",
                                 pins, "");
        const auto manifest = fx.Parse(dir);
        Check(manifest.isOk() && manifest.value->warnings.size() == 1 &&
                  manifest.value->warnings[0].find("host_fingerprints is deprecated") != std::string::npos,
              "parser accepts host_fingerprints with a deprecation warning");
        fx.warnings.clear();
        auto loaded = NativeProvider::Load(*manifest.value, dir, fx.policy);
        Check(loaded.isOk() && Contains(fx.warnings, "host_fingerprints is deprecated"),
              "load still works through the fingerprint and warns");
        if (loaded.isOk()) {
            // Fingerprint (escape hatch antigo) não consulta pin.
            Check(fx.Report(**loaded.value).starts_with("target=0:0 changed=0:0 plain=0:0"),
                  "fingerprint path patches without pins (deprecated behaviour kept)");
            Check((*loaded.value)->Unload().isOk(), "fingerprint provider unloads");
        }
    }

    // SDK-V1-INTEGRATE2 (D22/N4): internal_access com host_fingerprints válido continua exigindo o pin (D20).
    {
        const auto dir = fx.Make("bothstale",
                                 layoutLine + access + "host_fingerprints=['" + std::string(64, 'f') + "']\n", pins,
                                 shaPins);
        const auto manifest = fx.Parse(dir);
        Check(manifest.isOk(), "internal_access + host_fingerprints parses: " + manifest.message);
        fx.warnings.clear();
        const auto before = fx.installed.size();
        auto loaded = manifest.isOk() ? NativeProvider::Load(*manifest.value, dir, fx.policy)
                                      : Result<std::unique_ptr<NativeProvider>>::err(manifest.code, manifest.message);
        Check(loaded.isOk(), "provider with both loads: " + loaded.message);
        if (loaded.isOk()) {
            const auto report = fx.Report(**loaded.value);
            Check(report.starts_with("target=0:2 changed=0:2 plain=0:2 raw=2"),
                  "a valid fingerprint does not skip the pin of internal_access: " + report);
            Check(fx.installed.size() == before, "nothing reached the escape hatch with a stale pin");
            Check(Contains(fx.warnings, "install_patch refused: 'Target': the provider's patch_pins do not match"),
                  "fingerprint + internal_access names the stale pin");
            Check((*loaded.value)->Unload().isOk(), "fingerprint + internal provider unloads");
        }
        const auto good = fx.Make("bothgood",
                                  layoutLine + access + "host_fingerprints=['" + std::string(64, 'f') + "']\n",
                                  goodPins, Sha256Of(goodPins));
        const auto goodManifest = fx.Parse(good);
        auto goodLoaded = goodManifest.isOk() ? NativeProvider::Load(*goodManifest.value, good, fx.policy)
                                              : Result<std::unique_ptr<NativeProvider>>::err(goodManifest.code, "");
        Check(goodLoaded.isOk() && fx.Report(**goodLoaded.value).starts_with("target=0:0 changed=0:0 plain=0:2"),
              "fingerprint + internal_access with matching pins patches only the pinned functions");
        if (goodLoaded.isOk()) Check((*goodLoaded.value)->Unload().isOk(), "fingerprint + internal good unloads");
    }

    // SDK-V1-INTEGRATE2 (D22/N5): dois nomes no mesmo endereço (função dobrada pelo /OPT:ICF) não são desviados.
    {
        auto folded = fx.policy;
        auto foldedHatch = std::make_shared<NativeEscapeHatch>(*fx.hatch);
        const auto original = fx.hatch->resolve;
        foldedHatch->resolve = [original](const char* name, uintptr_t* address) {
            if (std::string(name) == "Changed") {
                *address = reinterpret_cast<uintptr_t>(&HostTarget);
                return SHIP_NATIVE_OK;
            }
            return original(name, address);
        };
        folded.escapeHatch = foldedHatch;
        const auto dir = fx.Make("folded", layoutLine + access, goodPins, Sha256Of(goodPins));
        const auto manifest = fx.Parse(dir);
        fx.warnings.clear();
        const auto before = fx.installed.size();
        auto loaded = manifest.isOk() ? NativeProvider::Load(*manifest.value, dir, folded)
                                      : Result<std::unique_ptr<NativeProvider>>::err(manifest.code, manifest.message);
        Check(loaded.isOk(), "folded provider loads: " + loaded.message);
        if (loaded.isOk()) {
            const auto report = fx.Report(**loaded.value);
            Check(report.starts_with("target=0:0 changed=0:2 plain=0:2"),
                  "the second name of a folded address is refused: " + report);
            Check(fx.installed.size() == before + 1 && fx.installed.back() == reinterpret_cast<uintptr_t>(&HostTarget),
                  "only the first patch of the folded address reached the escape hatch");
            Check(Contains(fx.warnings, "more than one name (folded function)"),
                  "folded function is refused with a clear message");
            Check((*loaded.value)->Unload().isOk(), "folded provider unloads");
        }
    }

#ifdef _WIN32
    // SDK-V1-INTEGRATE2 (D22): o patch_pins passa pelo mesmo ResolveLibrary da DLL. Junção acima do mod: aceita, e o
    // host recebe o caminho canônico (S3); junção dentro do mod: recusada já no arquivo de pins.
    {
        const auto real = root / "jreal";
        const auto via = root / "jvia";
        fs::create_directories(real);
        fs::rename(fx.Make("jok", layoutLine + access, goodPins, Sha256Of(goodPins)), real / "jok");
        const auto inner = fx.Make("jinner", layoutLine + access, goodPins, Sha256Of(goodPins));
        fs::rename(inner / "provider", inner / "provider-real");
        const bool viaMade = MakeJunction(via, real);
        const bool innerMade = MakeJunction(inner / "provider", inner / "provider-real");
        Check(viaMade && innerMade, "create junction fixtures for patch_pins");
        if (viaMade) {
            const auto manifest = fx.Parse(via / "jok");
            const auto preflight = manifest.isOk() ? PreflightNativeProvider(*manifest.value, via / "jok", fx.policy)
                                                   : Result<NativePreflight>::err(manifest.code, manifest.message);
            Check(preflight.isOk() && preflight.value->pins.size() == 2 && preflight.value->pinProblems.empty(),
                  "patch_pins read through a junction above the mod: " + preflight.message);
            auto policy = fx.policy;
            fs::path authorized;
            policy.authorize = [&authorized](const Manifest&, const fs::path& path) {
                authorized = path;
                return true;
            };
            auto loaded = manifest.isOk() ? NativeProvider::Load(*manifest.value, via / "jok", policy)
                                          : Result<std::unique_ptr<NativeProvider>>::err(manifest.code, "");
            Check(loaded.isOk(), "provider with patch_pins loads through a junction above the mod: " + loaded.message);
            std::error_code error;
            Check(!authorized.empty() &&
                      fs::equivalent(authorized, real / "jok/provider/module.bin", error) && !error &&
                      authorized.wstring().find(L"jvia") == std::wstring::npos,
                  "the host authorizes the canonical library path (not the junction path): " + authorized.string());
            if (loaded.isOk()) {
                Check(fx.Report(**loaded.value).starts_with("target=0:0 changed=0:0"),
                      "pins read through the junction protect the patches");
                Check((*loaded.value)->Unload().isOk(), "junction provider unloads");
            }
        }
        if (innerMade) {
            const auto manifest = fx.Parse(inner);
            const auto loaded = manifest.isOk() ? NativeProvider::Load(*manifest.value, inner, fx.policy)
                                                : Result<std::unique_ptr<NativeProvider>>::err(manifest.code, "");
            Check(!loaded.isOk() && loaded.code == ErrorCode::PermissionDenied &&
                      loaded.message.find("patch_pins provider/patch-pins.json") != std::string::npos &&
                      loaded.message.find("links/reparse points") != std::string::npos,
                  "patch_pins behind a junction inside the mod is refused: " + loaded.message);
            RemoveDirectoryW((inner / "provider").c_str());
        }
        if (viaMade) RemoveDirectoryW(via.c_str());
    }
#endif

    std::error_code ignored;
    fs::remove_all(root, ignored);
    if (failures) {
        std::cerr << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "native internal access tests passed\n";
    return 0;
}

namespace {
// SHA-256 independente da implementação do core, para o teste não confirmar a si mesmo.
std::string Sha256Of(const std::string& text) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98,
        0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
        0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8,
        0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
        0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819,
        0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
        0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::vector<unsigned char> m(text.begin(), text.end());
    const uint64_t bits = uint64_t(text.size()) * 8;
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    for (int i = 7; i >= 0; --i) m.push_back(static_cast<unsigned char>(bits >> (8 * i)));
    auto r = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = uint32_t(m[o + 4 * i]) << 24 | uint32_t(m[o + 4 * i + 1]) << 16 | uint32_t(m[o + 4 * i + 2]) << 8 |
                   m[o + 4 * i + 3];
        for (int i = 16; i < 64; ++i)
            w[i] = w[i - 16] + (r(w[i - 15], 7) ^ r(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] +
                   (r(w[i - 2], 17) ^ r(w[i - 2], 19) ^ (w[i - 2] >> 10));
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = hh + (r(e, 6) ^ r(e, 11) ^ r(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            uint32_t t2 = (r(a, 2) ^ r(a, 13) ^ r(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
    }
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (uint32_t x : h)
        for (int s = 28; s >= 0; s -= 4) out.push_back(hex[(x >> s) & 15]);
    return out;
}
} // namespace
