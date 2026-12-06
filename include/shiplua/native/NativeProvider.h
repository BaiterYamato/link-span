#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "shiplua/manifest/Manifest.h"
#include "shiplua/native/NativeHooks.h"
#include "shiplua/native/ship_native_abi.h"
#include "shiplua/runtime/Result.h"

namespace ShipLua {

struct NativeHostService {
    std::string name;
    uint32_t version = 1;
    uint32_t size = 0;
    const void* table = nullptr;
    // Vazio para serviço do host; id do mod para serviço de core extension.
    std::string owner;
};

// ABI 1.3: implementação do escape hatch fornecida pelo host. As funções rodam na
// thread do jogo; o core cuida de permissão, dono e remoção no unload.
struct NativeEscapeHatch {
    // SHA-256 hex minúsculo do executável; vazio = desconhecido.
    std::function<std::string()> fingerprint;
    std::function<ShipNativeStatus(const char* name, uintptr_t* address)> resolve;
    std::function<ShipNativeStatus(std::string_view owner, uintptr_t target, void* detour,
                                   void** original, uint64_t* patch)> install;
    std::function<ShipNativeStatus(uint64_t patch)> remove;
    // Opcional (COREEXT-010): lote de ativação identificado pelo dono. O core abre um lote em volta do init e da
    // remoção no unload; dentro dele o host pode só enfileirar install/remove. commitBatch só devolve OK quando
    // as remoções desse dono saíram do mecanismo de desvio. Ausentes = cada operação vale no retorno.
    std::function<void(std::string_view owner)> beginBatch;
    std::function<ShipNativeStatus()> commitBatch;

    // SDK v1 (D13): acesso interno, sem fingerprint no manifesto. O host publica uma lista nomeada (ex.:
    // "nei-core"), gerada a cada build, com os nomes fora do catálogo público que um provider pode resolver e,
    // para os desviáveis, o pin (SHA-256 do fonte normalizado da função). Quem garante o par executável/tabela é
    // o host. Vazio = host sem acesso interno.
    std::string internalAccess;
    // true para nome da lista. Nome listado resolve por `resolve`.
    std::function<bool(std::string_view name)> internalListed;
    // Pin do host para um nome desviável da lista; vazio = nome não desviável.
    std::function<std::string(std::string_view name)> internalPin;
    // Opcional: aviso para o log do host (recusa de patch, campo depreciado). Ausente = stderr.
    std::function<void(std::string_view owner, std::string_view message)> warn;
};

// SDK v1 (D13): provider/patch-pins.json lido e conferido (nome → SHA-256 do fonte normalizado).
using NativePatchPins = std::map<std::string, std::string, std::less<>>;

// ABI 1.4 (RFC 0029): catálogo público do host, nome simples → endereço, gerado das declarações diretas de
// functions.h e variables.h. Independe do escape hatch: não lê soh.symbols, PDB nem o hash do executável.
struct NativePublicSymbols {
    // Layout id do SDK com que o host foi compilado (SHA-256, 64 dígitos hex).
    std::string layoutId;
    // OK com *address != 0 para nome do catálogo; UNSUPPORTED para nome fora dele. Roda na thread do jogo.
    std::function<ShipNativeStatus(const char* name, uintptr_t* address)> resolve;
};

struct NativeProviderPolicy {
    // Escolha única do host de permitir código nativo. Não é uma allowlist de
    // mecânicas, nomes de função ou mods. Lua não pode modificar esta política.
    bool enabled = false;
    // Opcional: UI/instalador pode verificar aprovação/hash antes de LoadLibrary.
    std::function<bool(const Manifest&, const std::filesystem::path&)> authorize;
    // Serviços de extensão do host; tabelas devem sobreviver aos mods carregados.
    std::vector<NativeHostService> services;
    // ABI 1.2: registro de hooks compartilhado por todos os providers do host.
    // Ausente = register_hook/declare_hook_point retornam UNSUPPORTED.
    std::shared_ptr<NativeHookRegistry> hooks;
    // ABI 1.3: ausente = get_host_fingerprint e o escape hatch retornam UNSUPPORTED.
    std::shared_ptr<NativeEscapeHatch> escapeHatch;
    // ABI 1.4: ausente = resolve_symbol só tem o caminho privado do escape hatch.
    std::shared_ptr<NativePublicSymbols> publicSymbols;
    // Chamado uma vez, na thread do host, depois de remover hooks e patches e
    // antes do shutdown da DLL. Serviços que guardam estado por mod usam isto
    // para devolver o comportamento-padrão mesmo se o mod não o fizer.
    std::function<void(std::string_view owner)> onProviderUnload;
};

// Resultado POD: permite empurrar valores Lua sem longjmp sobre RAII C++.
struct NativeCallResult {
    ErrorCode code = ErrorCode::Ok;
    uint32_t size = 0;
};

class NativeProvider {
  public:
    static Result<std::unique_ptr<NativeProvider>> Load(
        const Manifest& manifest, const std::filesystem::path& directory,
        const NativeProviderPolicy& policy);
    ~NativeProvider();
    NativeProvider(const NativeProvider&) = delete;
    NativeProvider& operator=(const NativeProvider&) = delete;
    bool Has(std::string_view name) const noexcept;
    bool IsCalling() const noexcept { return mCalling; }
    bool IsUnloading() const noexcept { return mUnloading; }
    // Primeira metade, a que pode falhar: tira hooks e desvios sem desligar a DLL, que segue atendendo as
    // funções para os finalizadores Lua. Falha deixa o provider em quarentena e ainda possuído pelo ModHost.
    Result<void> PrepareUnload() noexcept;
    // Desmontagem completa (PrepareUnload, shutdown, liberação da DLL). Pode ser repetida depois de uma falha.
    Result<void> Unload() noexcept;
    const std::vector<NativeHostService>& PublishedServices() const noexcept {
        return mPublishedServices;
    }
    bool CanAccessServiceFrom(std::string_view owner) const noexcept;
    NativeCallResult Call(std::string_view name, const char* request, uint32_t length,
                          char* response, uint32_t capacity) noexcept;

  private:
    NativeProvider() = default;
    struct Function { ShipNativeFunction callback; void* user; };
    static ShipNativeStatus SHIP_NATIVE_CALL Register(
        void*, const char*, ShipNativeFunction, void*) noexcept;
    static const void* SHIP_NATIVE_CALL GetService(void*, const char*, uint32_t, uint32_t) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL RegisterService(
        void*, const char*, uint32_t, uint32_t, const void*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL RegisterHook(void*, const ShipNativeHookSpec*, uint64_t*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL UnregisterHook(void*, uint64_t) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL DeclareHookPoint(
        void*, const ShipNativeHookPointSpec*, uint64_t*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL DispatchHook(
        void*, uint64_t, void*, uint32_t, ShipNativeHookOriginalFn, void*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL GetHostFingerprint(void*, char*, uint32_t, uint32_t*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL ResolveSymbol(void*, const char*, uintptr_t*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL InstallPatch(void*, uintptr_t, void*, void**, uint64_t*) noexcept;
    static ShipNativeStatus SHIP_NATIVE_CALL RemovePatch(void*, uint64_t) noexcept;
    bool EscapeHatchAllowed() noexcept;
    // Fingerprint (depreciado) ou acesso interno com pins: libera install/remove_patch.
    bool PatchingAllowed() noexcept;
    ShipNativeStatus CheckPin(uintptr_t target) noexcept;
    void Warn(const std::string& message) noexcept;
    bool RemovePatches(bool deferred) noexcept;
    void* mLibrary = nullptr;
    void* mInstance = nullptr;
    void (SHIP_NATIVE_CALL *mShutdown)(void*) = nullptr;
    ShipNativeRuntime mRuntime{};
    std::map<std::string, Function, std::less<>> mFunctions;
    std::vector<NativeHostService> mServices;
    std::vector<NativeHostService> mPublishedServices;
    std::shared_ptr<NativeHookRegistry> mHooks;
    std::shared_ptr<NativeEscapeHatch> mEscapeHatch;
    std::shared_ptr<NativePublicSymbols> mPublicSymbols;
    bool mPublicAllowed = false;
    // SDK v1 (D13): acesso interno liberado (lista do host = internal_access do manifesto, layout igual).
    bool mInternalAllowed = false;
    NativePatchPins mPatchPins;
    // D13: primeiro pin divergente do pacote; com ele, nenhum desvio do provider passa (o fork vale inteiro).
    std::string mPinsStale;
    // Endereço → nome pedido, para o pin no install_patch (só nomes resolvidos por este provider).
    std::map<uintptr_t, std::string> mResolvedNames;
    std::function<void(std::string_view owner)> mOnProviderUnload;
    std::vector<std::string> mHostFingerprints;
    std::vector<uint64_t> mPatches;
    bool mPatchCleanupNeeded = false;
    bool mEscapeChecked = false;
    bool mEscapeAllowed = false;
    std::string mOwnerId;
    std::thread::id mThread = std::this_thread::get_id();
    bool mInitializing = true;
    bool mUnloading = false;
    bool mUnloadComplete = false;
    bool mCanPublishServices = false;
    bool mRegistrationFailed = false;
    bool mCalling = false;
    unsigned mFailures = 0;
};

// Validação compartilhada pelo parser e pela API C++ de carga.
Result<void> ValidateNativeManifest(const NativeProviderManifest& provider);

// SDK v1 (D13): lê provider/patch-pins.json ([{"name": "...", "source_sha256": "<64 hex>"}, ...]), confere o
// SHA-256 do arquivo contra patch_pins_sha256 e o formato (no máximo 1024 entradas, nome sem repetição).
Result<NativePatchPins> LoadNativePatchPins(const Manifest& manifest, const std::filesystem::path& directory);

// SDK v1 (D13): todas as conferências que NativeProvider::Load faz antes de abrir a biblioteca (layout, acesso
// interno, arquivo de pins e cada pin contra o do host). Sem efeito colateral; ferramentas e testes usam a mesma
// decisão do host sem carregar o mod.
struct NativePreflight {
    NativePatchPins pins;
    // Pins que não batem com o host (ou nome não desviável): avisos; o install_patch desses nomes é recusado.
    std::vector<std::string> pinProblems;
};
Result<NativePreflight> PreflightNativeProvider(const Manifest& manifest, const std::filesystem::path& directory,
                                                const NativeProviderPolicy& policy);

} // namespace ShipLua
