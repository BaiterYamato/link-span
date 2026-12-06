#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include <miniz.h>
#include "shiplua/host/ModHost.h"
#include "shiplua/manifest/ManifestParser.h"
#include "shiplua/native/NativeDiagnostics.h"
#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#else
#include <dlfcn.h>
#endif
#include "FixtureService.h"

namespace ShipLua { const char* CurrentNativeInitOwner() noexcept; }

namespace fs = std::filesystem;
using namespace ShipLua;
namespace {
int failures = 0;
void Check(bool ok, const std::string& message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
void Run(ModHost& host, const std::string& id, const std::string& source) {
    auto* runtime = host.GetRuntime(id);
    if (!runtime) { Check(false, "missing runtime " + id); return; }
    const auto result = runtime->DoString(source);
    Check(result.isOk(), result.message);
}
std::string ManifestText(const std::string& id) {
    return "id='" + id + "'\nname='Native test'\nversion='1.0.0'\napi='>=1.0.0 <2.0.0'\n"
           "entrypoint='main.lua'\ngames=['oot','mm']\n";
}
std::string ProviderText(const std::string& library = "provider/module.bin",
                         const std::string& abi = "1.0") {
    return "[provider]\nabi_version='" + abi + "'\nwin64='" + library + "'\nlinux64='" + library +
           "'\nmacos='" + library + "'\n";
}
void MakeMod(const fs::path& dir, const fs::path& library, const std::string& id,
             const std::string& source = "local s=require('ship'); assert(s.native.has('echo'))",
             const std::string& topLevel = {}, const std::string& abi = "1.0") {
    fs::create_directories(dir / "provider");
    fs::copy_file(library, dir / "provider/module.bin", fs::copy_options::overwrite_existing);
    std::ofstream(dir / "manifest.toml") << ManifestText(id) << topLevel << ProviderText("provider/module.bin", abi);
    std::ofstream(dir / "main.lua") << source;
}
void Package(const fs::path& dir, const fs::path& target) {
    mz_zip_archive zip{};
    Check(mz_zip_writer_init_file(&zip, target.string().c_str(), 0) != 0, "create package");
    for (const auto* name : {"manifest.toml", "main.lua", "provider/module.bin"}) {
        Check(mz_zip_writer_add_file(&zip, name, (dir/name).string().c_str(), nullptr, 0,
                                    MZ_BEST_SPEED) != 0, "package entry");
    }
    Check(mz_zip_writer_finalize_archive(&zip) != 0, "finalize package");
    mz_zip_writer_end(&zip);
}
bool IsLibraryLoaded(const fs::path& path) {
    const auto absolute = fs::absolute(path);
#ifdef _WIN32
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(0, absolute.c_str(), &module)) return false;
    FreeLibrary(module);
    return true;
#else
    void* module = dlopen(absolute.string().c_str(), RTLD_NOW | RTLD_NOLOAD);
    if (!module) return false;
    dlclose(module);
    return true;
#endif
}
#ifdef _WIN32
// Junção NTFS (mount point) sem cmd nem privilégio de symlink. Remover com RemoveJunction: apaga só o link.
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
    put16(4, 8 + pathBytes);                                       // ReparseDataLength
    put16(8, 0);                                                   // SubstituteNameOffset
    put16(10, substitute.size() * sizeof(wchar_t));                // SubstituteNameLength
    put16(12, (substitute.size() + 1) * sizeof(wchar_t));          // PrintNameOffset
    put16(14, print.size() * sizeof(wchar_t));                     // PrintNameLength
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
    const bool ok = DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, buffer.data(),
                                    static_cast<DWORD>(buffer.size()), nullptr, 0, &returned, nullptr) != 0;
    CloseHandle(handle);
    if (!ok) RemoveDirectoryW(link.c_str());
    return ok;
}
void RemoveJunction(const fs::path& link) {
    RemoveDirectoryW(link.c_str());
}
#endif
}

int main(int argc, char** argv) {
    if (argc != 13) return 2;
    Check(CurrentNativeInitOwner() == nullptr, "no native init outside scope");
    {
        const NativeActivityScope init("test.init", "init", nullptr);
        Check(CurrentNativeInitOwner() && std::string(CurrentNativeInitOwner()) == "test.init",
              "init scope exposes its owner");
        {
            const NativeActivityScope hook("test.init", "hook", "test");
            Check(CurrentNativeInitOwner() == nullptr, "nested hook is not provider init");
        }
        Check(CurrentNativeInitOwner() && std::string(CurrentNativeInitOwner()) == "test.init",
              "init owner restored after nested scope");
    }
    Check(CurrentNativeInitOwner() == nullptr, "init owner cleared after scope");
    const auto root = fs::temp_directory_path() / ("shiplua-native-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    for (const std::string game : {"oot", "mm"}) {
        FixtureService service{};
        NativeProviderPolicy policy;
        policy.enabled = true;
        policy.services = {{"test.lifecycle", 1, sizeof(service), &service}};
        LuaApiHostContext context;
        context.gameId = game;
        context.hostVersion = "1.0.0";
        MakeMod(root / "good", argv[1], "test.native");

        { // Código nativo não pode se autorizar no manifesto.
            ModHost disabled(context);
            auto result = disabled.LoadModFromDirectory((root/"good").string());
            Check(result.code == ErrorCode::PermissionDenied && service.initialized == 0,
                  "default rejection before init");
            auto deniedPolicy = policy;
            deniedPolicy.authorize = [](const Manifest&, const fs::path& path) {
                Check(path.is_absolute(), "authorizer receives resolved path"); return false;
            };
            ModHost denied(context, {}, deniedPolicy);
            result = denied.LoadModFromDirectory((root/"good").string());
            Check(result.code == ErrorCode::PermissionDenied && service.initialized == 0, "authorization denial");
        }
        {
            ModHost host(context, {}, policy);
            service.host = &host;
            service.unload = [](void* pointer) -> int {
                auto& active = *static_cast<ModHost*>(pointer);
                const auto result = active.UnloadMod("test.native");
                active.UnloadAll(); // deve terminar e preservar o callback ativo
                return result.code == ErrorCode::InvalidState && active.IsLoaded("test.native");
            };
            auto result = host.LoadModFromDirectory((root/"good").string());
            Check(result.isOk(), "load: " + result.message);
            Run(host, "test.native", R"lua(
                local n=require('ship').native
                assert(n.call('echo','hello')=='hello')
                assert(n.call('echo','unload')=='denied')
                assert(n.call('echo','a\0b')=='a\0b')
                assert(n.call('echo','count')=='1')
                assert(n.call('echo','late')=='denied' and not n.has('late'))
                local x,e=n.call('other_mod.echo','x'); assert(x==nil and e.code=='invalid_handle')
                x,e=n.call('echo',42); assert(x==nil and e.code=='invalid_argument')
                x,e=n.call('echo',string.rep('x',65537)); assert(x==nil and e.code=='resource_limit')
                assert(#n.call('echo',string.rep('x',65536))==65536)
                x,e=n.call('echo','limit'); assert(x==nil and e.code=='resource_limit')
                assert(n.call('echo','after-limit')=='after-limit')
            )lua");
            MakeMod(root/"second", argv[1], "test.second");
            Check(host.LoadModFromDirectory((root/"second").string()).isOk(), "second instance");
            Run(host, "test.second", "assert(require('ship').native.call('echo','count')=='1')");
            Check(host.UnloadMod("test.native").isOk(), "unload");
            Run(host, "test.second", "assert(require('ship').native.call('echo','count')=='2')");
            Check(host.LoadModFromDirectory((root/"good").string()).isOk(), "reload");
            Run(host, "test.native", "assert(require('ship').native.call('echo','count')=='1')");
            Run(host, "test.native", R"lua(
                local n=require('ship').native
                for i=1,3 do local x,e=n.call('echo','fail'); assert(x==nil and e.code=='host_failure') end
                local x,e=n.call('echo','x'); assert(x==nil and e.code=='invalid_state' and not n.has('echo'))
            )lua");
            ModHost moved(std::move(host));
            Run(moved, "test.second", "assert(require('ship').native.call('echo','count')=='3')");
        }
        Check(service.initialized == service.shutdown, "balanced instance cleanup after moves/reloads");
        {
            const auto mods = root / ("core-order-" + game);
            MakeMod(mods / "z-core", argv[7], "test.core", "loaded=true",
                    "kind='core_extension'\nload_phase='pre_game'\n", "1.1");
            MakeMod(mods / "a-consumer", argv[8], "test.consumer",
                    "assert(require('ship').native.call('read_core','')=='42')", {}, "1.1");
            ModHost host(context, {}, policy);
            const auto loaded = host.LoadModsFromRoot(mods, root / ("core-cache-" + game));
            Check(loaded.isOk(), "core root load: " + loaded.message);
            Check(loaded.isOk() && loaded.value->loadedIds ==
                      std::vector<std::string>{"test.core", "test.consumer"},
                  "pre_game core loads before lexically earlier runtime consumer");
            Check(host.UnloadMod("test.core").code == ErrorCode::InvalidState,
                  "core unload blocked while native consumer holds its service");
            Check(host.UnloadMod("test.consumer").isOk(), "consumer unload");
            Check(host.UnloadMod("test.core").isOk(), "core unload after consumer");
        }
        {
            // Ferramentas do SDK (RFC 0032): fora de loadedIds e sem marcador de boot.
            const auto mods = root / ("tools-mods-" + game);
            const auto tools = root / ("tools-" + game);
            const std::string core = "kind='core_extension'\nload_phase='pre_game'\n";
            MakeMod(mods / "plain", argv[1], "test.tools.mod");
            MakeMod(mods / "needs-tool", argv[1], "test.tools.needs", "loaded=true",
                    "[dependencies]\n\"test.tool\" = \">=1.0 <2.0\"\n");
            MakeMod(tools / "tool", argv[7], "test.tool", "loaded=true", core, "1.1");
            MakeMod(tools / "clash", argv[7], "test.tools.mod", "loaded=true", core, "1.1");
            MakeMod(tools / "not-core", argv[1], "test.tools.notcore");
            ModHost host(context, {}, policy);
            host.EnableBootGuard(mods);
            host.SetToolDirectories({ tools / "tool", tools / "clash", tools / "not-core", tools / "missing" });
            const auto loaded = host.LoadModsFromRoot(mods, root / ("tools-cache-" + game));
            Check(loaded.isOk(), "tool root load: " + loaded.message);
            if (loaded.isOk()) {
                const auto& report = *loaded.value;
                Check(report.loadedIds == std::vector<std::string>{ "test.tools.mod" },
                      "tools stay out of loadedIds and mods cannot depend on them");
                Check(report.toolIds == std::vector<std::string>{ "test.tool" },
                      "tool loads: " + (report.rejected.count((tools / "tool").generic_string())
                                            ? report.rejected.at((tools / "tool").generic_string())
                                            : std::string("sem motivo")));
                Check(report.rejected.count("test.tools.needs") == 1, "dependency on a tool is rejected");
                const auto reason = [&report](const fs::path& path) {
                    const auto found = report.rejected.find(path.generic_string());
                    return found == report.rejected.end() ? std::string() : found->second;
                };
                Check(reason(tools / "clash").find("already used by a mod") != std::string::npos,
                      "tool id clash rejected: " + reason(tools / "clash"));
                Check(reason(tools / "not-core").find("native core_extension") != std::string::npos,
                      "non-core tool rejected: " + reason(tools / "not-core"));
                Check(!reason(tools / "missing").empty(), "missing tool directory rejected");
            }
            Check(host.IsTool("test.tool") && host.IsLoaded("test.tool") && !host.IsTool("test.tools.mod"),
                  "IsTool tells tools from mods");
            std::ifstream marker(mods / ".shiplua-boot", std::ios::binary);
            const std::string markerText((std::istreambuf_iterator<char>(marker)), std::istreambuf_iterator<char>());
            Check(markerText == "running\t\n", "boot marker never names a tool: " + markerText);
        }
        {
            const auto mods = root / ("hooks-" + game);
            MakeMod(mods / "z-core", argv[9], "test.hooks.core", "loaded=true",
                    "kind='core_extension'\nload_phase='pre_game'\n", "1.2");
            MakeMod(mods / "a-consumer", argv[10], "test.hooks.consumer", "loaded=true", {}, "1.2");
            auto hookPolicy = policy;
            hookPolicy.hooks = std::make_shared<NativeHookRegistry>();
            const auto& hooks = *hookPolicy.hooks;
            ModHost host(context, {}, hookPolicy);
            const auto loaded = host.LoadModsFromRoot(mods, root / ("hooks-cache-" + game));
            Check(loaded.isOk() && loaded.value->loadedIds ==
                      std::vector<std::string>{"test.hooks.core", "test.hooks.consumer"},
                  "hook core and consumer load");
            Check(hooks.HookCount() == 2, "consumer hooks registered in init");
            Run(host, "test.hooks.core", "assert(require('ship').native.call('run','5')=='12')");
            Run(host, "test.hooks.consumer", R"lua(
                local n=require('ship').native
                assert(n.call('hooks','observed')=='12')
                assert(n.call('hooks','declared')=='2')
                assert(n.call('hooks','replace')=='0')
                assert(n.call('hooks','replace')=='4')
            )lua");
            Run(host, "test.hooks.core", "assert(require('ship').native.call('run','5')=='112')");
            Run(host, "test.hooks.consumer", "assert(require('ship').native.call('hooks','unhook')=='0')");
            Run(host, "test.hooks.core", "assert(require('ship').native.call('run','5')=='12')");
            Run(host, "test.hooks.consumer", "assert(require('ship').native.call('hooks','replace')=='0')");
            Check(host.UnloadMod("test.hooks.consumer").isOk() && hooks.HookCount() == 0,
                  "unload removes consumer hooks");
            Run(host, "test.hooks.core", "assert(require('ship').native.call('run','5')=='10')");
            Check(host.LoadModFromDirectory((mods / "a-consumer").string()).isOk() && hooks.HookCount() == 2,
                  "consumer reload registers again");
            Check(host.UnloadMod("test.hooks.core").isOk(), "core unload with hooked point");
            Check(hooks.HookCount() == 0 && !hooks.FindPoint("test.hooks.value", 1),
                  "core unload drops its point and foreign hooks");
        }
        {
            // Escape hatch ABI 1.3: host falso de patches, fingerprint conferido pelo manifesto.
            struct FakePatches {
                int installed = 0;
                int removed = 0;
                uint64_t next = 1;
            } patches;
            auto hatch = std::make_shared<NativeEscapeHatch>();
            hatch->fingerprint = [] { return std::string(64, 'a'); };
            hatch->resolve = [](const char* name, uintptr_t* address) -> ShipNativeStatus {
                if (std::string(name) != "Target") return SHIP_NATIVE_UNSUPPORTED;
                *address = 0x1000;
                return SHIP_NATIVE_OK;
            };
            hatch->install = [&patches](std::string_view, uintptr_t target, void*, void** original,
                                        uint64_t* id) -> ShipNativeStatus {
                if (target != 0x1000) return SHIP_NATIVE_INVALID_ARGUMENT;
                ++patches.installed;
                *original = reinterpret_cast<void*>(target);
                *id = patches.next++;
                return SHIP_NATIVE_OK;
            };
            hatch->remove = [&patches](uint64_t) -> ShipNativeStatus {
                ++patches.removed;
                return SHIP_NATIVE_OK;
            };
            auto escapePolicy = policy;
            escapePolicy.escapeHatch = hatch;
            // Estado por mod nos serviços do host é devolvido depois de os patches saírem.
            std::vector<std::string> unloadedOwners;
            escapePolicy.onProviderUnload = [&](std::string_view owner) {
                unloadedOwners.emplace_back(std::string(owner) + (patches.removed == 1 ? ":sem-patch" : ":com-patch"));
            };
            const std::string core = "kind='core_extension'\nload_phase='pre_game'\n";
            const auto escapeRoot = root / ("escape-" + game);
            MakeMod(escapeRoot / "allowed", argv[11], "test.escape.allowed", "loaded=true", core, "1.3");
            {
                std::ofstream manifest(escapeRoot / "allowed/manifest.toml", std::ios::app);
                manifest << "host_fingerprints=['" << std::string(64, 'A') << "']\n";
            }
            MakeMod(escapeRoot / "denied", argv[11], "test.escape.denied", "loaded=true", core, "1.3");
            {
                std::ofstream manifest(escapeRoot / "denied/manifest.toml", std::ios::app);
                manifest << "host_fingerprints=['" << std::string(64, 'b') << "']\n";
            }
            MakeMod(escapeRoot / "plain", argv[11], "test.escape.plain", "loaded=true", {}, "1.3");
            {
                ModHost host(context, {}, escapePolicy);
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk(), "escape allowed load");
                Run(host, "test.escape.allowed", R"lua(
                    local r=require('ship').native.call('report','')
                    assert(r=='fp=0:64:aaaa res=0 ins=0 orig=1', r)
                )lua");
                Check(patches.installed == 1 && patches.removed == 0, "patch installed with matching fingerprint");
                Check(host.UnloadMod("test.escape.allowed").isOk() && patches.removed == 1,
                      "unload removes the core extension patch");
                Check(unloadedOwners.size() == 1 && unloadedOwners[0] == "test.escape.allowed:sem-patch",
                      "unload notifies the host after removing patches");
                Check(host.LoadModFromDirectory((escapeRoot / "denied").string()).isOk(), "escape denied load");
                Run(host, "test.escape.denied", R"lua(
                    local r=require('ship').native.call('report','')
                    assert(r=='fp=0:64:aaaa res=2 ins=2 orig=0', r)
                )lua");
                Check(host.LoadModFromDirectory((escapeRoot / "plain").string()).isOk(), "escape plain mod load");
                Run(host, "test.escape.plain", R"lua(
                    local r=require('ship').native.call('report','')
                    assert(r=='fp=0:64:aaaa res=2 ins=2 orig=0', r)
                )lua");
                Check(patches.installed == 1, "no patch without permission");
            }
            {
                ModHost host(context, {}, policy);
                MakeMod(escapeRoot / "nohatch", argv[11], "test.escape.nohatch", "loaded=true", core, "1.3");
                Check(host.LoadModFromDirectory((escapeRoot / "nohatch").string()).isOk(), "host without hatch");
                Run(host, "test.escape.nohatch", R"lua(
                    local r=require('ship').native.call('report','')
                    assert(r=='fp=2:0: res=2 ins=2 orig=0', r)
                )lua");
            }
            {
                // COREEXT-010: fake stateful por alvo. Minúscula = operação dentro do lote.
                struct FakePatch {
                    uint64_t id = 0;
                    std::string owner;
                    bool created = false;
                    bool enabled = false;
                    bool queueEnable = false;
                    bool pendingRemoval = false;
                };
                std::string log;
                std::map<uintptr_t, FakePatch> targets;
                std::map<uint64_t, uintptr_t> ids;
                std::set<uintptr_t> persistentRemovalFailures;
                std::string batchOwner;
                uintptr_t selectedTarget = 0x1000;
                uint64_t nextPatch = 1000;
                int alreadyCreated = 0;
                int depth = 0;
                bool failInit = false;
                bool noPatch = false;
                bool throwBegin = false;
                int failCommits = 0;
                int throwCommits = 0;
                auto batched = std::make_shared<NativeEscapeHatch>();
                batched->fingerprint = hatch->fingerprint;
                batched->resolve = [&](const char* name, uintptr_t* address) -> ShipNativeStatus {
                    const std::string text(name);
                    if (noPatch && text == "NoPatch") {
                        *address = 0x3000;
                        return SHIP_NATIVE_OK;
                    }
                    if (text != "Target" && !(failInit && text == "FailAfterPatch")) return SHIP_NATIVE_UNSUPPORTED;
                    *address = selectedTarget;
                    return SHIP_NATIVE_OK;
                };
                batched->install = [&](std::string_view owner, uintptr_t target, void*, void** original,
                                       uint64_t* id) -> ShipNativeStatus {
                    auto existing = targets.find(target);
                    if (existing != targets.end() && existing->second.created) {
                        if (!existing->second.pendingRemoval) {
                            ++alreadyCreated;
                            return SHIP_NATIVE_LIMIT;
                        }
                        if (persistentRemovalFailures.contains(target)) return SHIP_NATIVE_FAILURE;
                        ids.erase(existing->second.id);
                        targets.erase(existing);
                    }
                    log += depth ? 'i' : 'I';
                    const uint64_t created = nextPatch++;
                    targets.emplace(target, FakePatch{created, std::string(owner), true, depth == 0, true, false});
                    ids.emplace(created, target);
                    *original = reinterpret_cast<void*>(target);
                    *id = created;
                    return SHIP_NATIVE_OK;
                };
                batched->remove = [&](uint64_t id) -> ShipNativeStatus {
                    const auto mapped = ids.find(id);
                    if (mapped == ids.end()) return SHIP_NATIVE_INVALID_ARGUMENT;
                    auto& target = targets.at(mapped->second);
                    log += depth ? 'r' : 'R';
                    if (depth > 0) {
                        target.queueEnable = false;
                        target.pendingRemoval = true;
                        return SHIP_NATIVE_OK;
                    }
                    if (persistentRemovalFailures.contains(mapped->second)) return SHIP_NATIVE_FAILURE;
                    targets.erase(mapped->second);
                    ids.erase(mapped);
                    return SHIP_NATIVE_OK;
                };
                batched->beginBatch = [&](std::string_view owner) {
                    if (throwBegin) {
                        log += 'b';
                        throw std::runtime_error("beginBatch test");
                    }
                    if (depth++ == 0) batchOwner = owner;
                    log += '[';
                };
                batched->commitBatch = [&]() -> ShipNativeStatus {
                    --depth;
                    log += ']';
                    if (throwCommits > 0) {
                        --throwCommits;
                        throw std::runtime_error("commitBatch test");
                    }
                    if (failCommits > 0) {
                        --failCommits;
                        return SHIP_NATIVE_FAILURE;
                    }
                    bool clean = true;
                    for (auto found = targets.begin(); found != targets.end();) {
                        auto& target = found->second;
                        if (target.owner != batchOwner) {
                            ++found;
                            continue;
                        }
                        if (target.pendingRemoval) {
                            if (persistentRemovalFailures.contains(found->first)) {
                                target.queueEnable = target.enabled; // neutraliza a fila global do fake
                                clean = false;
                                ++found;
                            } else {
                                ids.erase(target.id);
                                found = targets.erase(found);
                            }
                            continue;
                        }
                        target.enabled = target.queueEnable;
                        ++found;
                    }
                    return clean ? SHIP_NATIVE_OK : SHIP_NATIVE_FAILURE;
                };
                auto batchPolicy = policy;
                batchPolicy.escapeHatch = batched;
                batchPolicy.hooks = std::make_shared<NativeHookRegistry>();
                ShipNativeHookPointSpec shutdownPoint{
                    sizeof(ShipNativeHookPointSpec), "test.shutdown", 1u, 0u, SHIP_NATIVE_HOOK_OBSERVE
                };
                uint64_t shutdownPointId = 0;
                Check(batchPolicy.hooks->DeclarePoint({}, shutdownPoint, &shutdownPointId) == SHIP_NATIVE_OK,
                      "shutdown hook point declared");
                batchPolicy.onProviderUnload = [&](std::string_view owner) { log += 'u'; };
                ModHost host(context, {}, batchPolicy);
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "[i]",
                      "init patches activate in one batch");
                selectedTarget = 0x1001;
                Run(host, "test.escape.allowed", R"lua(
                    local r=require('ship').native.call('patch_now','')
                    assert(r=='0', r)
                )lua");
                Check(log == "[i]I", "patch after init is not batched");
                const int callsBeforeShutdown = service.calls;
                Check(host.UnloadMod("test.escape.allowed").isOk() && log == "[i]I[rr]u",
                      "unload removes every patch in one batch before notifying the host");
                Check(service.calls == callsBeforeShutdown + 100 + 11 * SHIP_NATIVE_FAILURE &&
                          batchPolicy.hooks->HookCount() == 0,
                      "patch and register_hook are rejected during shutdown");

                // Caracterização: estes casos preservam fallback e rollback anteriores à segunda rodada.
                log.clear();
                noPatch = true;
                selectedTarget = 0x1000;
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "[]",
                      "authorized provider without patches still closes its init batch");
                const int callsBeforePatchlessShutdown = service.calls;
                Check(host.UnloadMod("test.escape.allowed").isOk() && log == "[]u",
                      "provider without patches opens no unload batch");
                Check(service.calls == callsBeforePatchlessShutdown + 100 + 11 * SHIP_NATIVE_FAILURE,
                      "patch and hook remain rejected in patchless shutdown");
                noPatch = false;
                log.clear();
                failInit = true;
                Check(!host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "[ir]u",
                      "failed init removes its patches before the batch commits");
                failInit = false;
                log.clear();
                const auto throwing = escapeRoot / "throwing";
                MakeMod(throwing, argv[6], "test.escape.throwing", "loaded=true", core, "1.3");
                {
                    std::ofstream manifest(throwing / "manifest.toml", std::ios::app);
                    manifest << "host_fingerprints=['" << std::string(64, 'a') << "']\n";
                }
                const auto threw = host.LoadModFromDirectory(throwing.string());
                Check(!threw.isOk() && threw.message.find("exception implemented inside provider DLL") != std::string::npos &&
                          log == "[ir]u",
                      "throwing init removes its patch and balances the batch");
                log.clear();
                Check(host.LoadModFromDirectory((escapeRoot / "denied").string()).isOk() && log.empty(),
                      "no batch without permission");
                Check(host.UnloadMod("test.escape.denied").isOk(), "denied provider unloads without a batch");
                log.clear();
                throwBegin = true;
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "bI",
                      "beginBatch exception falls back to immediate install");
                Check(host.UnloadMod("test.escape.allowed").isOk() && log == "bIbRu" && depth == 0,
                      "beginBatch exception does not cross core unload");
                throwBegin = false;
                log.clear();
                throwCommits = 1;
                Check(!host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "[i][r]u" &&
                          depth == 0,
                      "commitBatch exception fails activation and is contained");
                log.clear();
                failCommits = 1;
                Check(!host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && log == "[i][r]u",
                      "failed activation fails the load and removes the patch in another batch");

                // Provas da correção: falha real por alvo, ownership, retry e isolamento entre providers.
                log.clear();
                selectedTarget = 0x1000;
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk(),
                      "provider loads before persistent removal failure");
                const auto loadedLibrary = escapeRoot / "allowed/provider/module.bin";
                const int callsBeforeUnsafeUnload = service.calls;
                persistentRemovalFailures.insert(0x1000);
                const auto failedUnload = host.UnloadMod("test.escape.allowed");
                Check(!failedUnload.isOk() && failedUnload.code == ErrorCode::HostFailure &&
                          host.IsLoaded("test.escape.allowed") && host.Count() == 1 &&
                          targets.at(0x1000).created && targets.at(0x1000).enabled &&
                          targets.at(0x1000).queueEnable && targets.at(0x1000).pendingRemoval &&
                          service.calls == callsBeforeUnsafeUnload && IsLibraryLoaded(loadedLibrary),
                      "failed removal quarantines the owned provider without shutdown");

                const auto other = escapeRoot / "other";
                MakeMod(other, argv[11], "test.escape.other", "loaded=true", core, "1.3");
                {
                    std::ofstream manifest(other / "manifest.toml", std::ios::app);
                    manifest << "host_fingerprints=['" << std::string(64, 'a') << "']\n";
                }
                selectedTarget = 0x2000;
                Check(host.LoadModFromDirectory(other.string()).isOk() &&
                          host.UnloadMod("test.escape.other").isOk() && host.IsLoaded("test.escape.allowed"),
                      "another provider does not inherit an old pending removal");

                persistentRemovalFailures.clear();
                Check(host.UnloadMod("test.escape.allowed").isOk() && !host.IsLoaded("test.escape.allowed") &&
                          !targets.contains(0x1000),
                      "retry completes quarantine after the target recovers");
                selectedTarget = 0x1000;
                Check(host.LoadModFromDirectory((escapeRoot / "allowed").string()).isOk() && alreadyCreated == 0,
                      "same target reloads without ALREADY_CREATED");
                Check(host.UnloadMod("test.escape.allowed").isOk(), "reloaded provider unloads cleanly");
            }
        }
        {
            // ABI 1.4 (RFC 0029): catálogo público preso ao layout, separado do escape hatch preso ao hash.
            const std::string layout(64, 'c');
            int publicLookups = 0, privateLookups = 0, installs = 0, removes = 0, batches = 0;
            auto symbols = std::make_shared<NativePublicSymbols>();
            symbols->layoutId = layout;
            symbols->resolve = [&publicLookups](const char* name, uintptr_t* address) -> ShipNativeStatus {
                ++publicLookups;
                const std::string text(name);
                if (text == "PublicFn") { *address = 0x2000; return SHIP_NATIVE_OK; }
                if (text == "gPublicVar") { *address = 0x3000; return SHIP_NATIVE_OK; }
                return SHIP_NATIVE_UNSUPPORTED;
            };
            auto hatch = std::make_shared<NativeEscapeHatch>();
            hatch->fingerprint = [] { return std::string(64, 'a'); };
            hatch->resolve = [&privateLookups](const char* name, uintptr_t* address) -> ShipNativeStatus {
                ++privateLookups;
                const std::string text(name);
                if (text == "PrivateFn") { *address = 0x4000; return SHIP_NATIVE_OK; }
                if (text == "z_test.c!PublicFn") { *address = 0x5000; return SHIP_NATIVE_OK; }
                return SHIP_NATIVE_UNSUPPORTED;
            };
            hatch->install = [&installs](std::string_view, uintptr_t target, void*, void** original,
                                         uint64_t* id) -> ShipNativeStatus {
                if (target < 0x1000) return SHIP_NATIVE_INVALID_ARGUMENT;
                *original = reinterpret_cast<void*>(target);
                *id = static_cast<uint64_t>(++installs);
                return SHIP_NATIVE_OK;
            };
            hatch->remove = [&removes](uint64_t) -> ShipNativeStatus { ++removes; return SHIP_NATIVE_OK; };
            hatch->beginBatch = [&batches](std::string_view) { ++batches; };
            hatch->commitBatch = [] { return SHIP_NATIVE_OK; };
            auto publicPolicy = policy;
            publicPolicy.escapeHatch = hatch;
            publicPolicy.publicSymbols = symbols;
            const std::string core = "kind='core_extension'\nload_phase='pre_game'\n";
            const auto publicRoot = root / ("public-" + game);
            const auto makePublic = [&](const std::string& name, const std::string& abi, const std::string& extra,
                                        const fs::path& library) {
                MakeMod(publicRoot / name, library, "test.public." + name, "loaded=true", core, abi);
                std::ofstream(publicRoot / name / "manifest.toml", std::ios::app) << extra;
            };
            const auto report = [&](ModHost& host, const std::string& name, const std::string& expected) {
                Run(host, "test.public." + name,
                    "local r=require('ship').native.call('report','')\nassert(r=='" + expected + "', r)");
            };
            const std::string layoutLine = "host_layout_id='" + layout + "'\n";
            const std::string otherLayout = "host_layout_id='" + std::string(63, 'c') + "d'\n";
            const std::string pinned = "host_fingerprints=['" + std::string(64, 'a') + "']\n";
            makePublic("only", "1.4", layoutLine, argv[12]);
            makePublic("mixed", "1.4", layoutLine + pinned, argv[12]);
            makePublic("other", "1.4", otherLayout, argv[12]);
            makePublic("hashonly", "1.4", otherLayout + pinned, argv[12]);
            makePublic("legacy", "1.3", {}, argv[12]);
            makePublic("old", "1.4", layoutLine, argv[11]);
            // SDK v1 (D4): id divergente desliga o mod antes da DLL. A biblioteca inválida prova que LoadLibrary
            // nem é tentado: a falha tem de ser a do layout.
            makePublic("otherbin", "1.4", otherLayout, argv[12]);
            std::ofstream(publicRoot / "otherbin/provider/module.bin", std::ios::binary | std::ios::trunc)
                << "not a library";
            {
                ModHost host(context, {}, publicPolicy);
                Check(host.LoadModFromDirectory((publicRoot / "only").string()).isOk(), "public-only provider loads");
                report(host, "only", "fn=0:2000 var=0:3000 qual=2:0 priv=2:0 miss=2:0 ins=2");
                Check(privateLookups == 0 && installs == 0 && batches == 0,
                      "layout alone never reaches the private path, patches or the activation batch");
                Check(host.LoadModFromDirectory((publicRoot / "mixed").string()).isOk(), "mixed provider loads");
                report(host, "mixed", "fn=0:2000 var=0:3000 qual=0:5000 priv=0:4000 miss=2:0 ins=0");
                Check(installs == 1, "fingerprint authorizes the patch on a public address");
                Check(host.UnloadMod("test.public.mixed").isOk() && removes == 1, "mixed unload removes its patch");
                const auto lookups = publicLookups;
                const auto installsBefore = installs;
                const auto other = host.LoadModFromDirectory((publicRoot / "other").string());
                Check(!other.isOk() && other.message.find("host_layout_id") != std::string::npos &&
                          other.message.find("disabled before loading its library") != std::string::npos &&
                          !host.IsLoaded("test.public.other"),
                      "other layout is disabled with a clear reason");
                Check(!IsLibraryLoaded(publicRoot / "other/provider/module.bin"), "other layout never maps the DLL");
                const auto otherBin = host.LoadModFromDirectory((publicRoot / "otherbin").string());
                Check(!otherBin.isOk() && otherBin.message.find("host_layout_id") != std::string::npos,
                      "layout check runs before LoadLibrary");
                const auto hashOnly = host.LoadModFromDirectory((publicRoot / "hashonly").string());
                Check(!hashOnly.isOk() && hashOnly.message.find("host_layout_id") != std::string::npos &&
                          installs == installsBefore,
                      "hash pin does not override a divergent layout");
                Check(host.LoadModFromDirectory((publicRoot / "legacy").string()).isOk(), "1.3 manifest, 1.4 DLL");
                report(host, "legacy", "fn=2:0 var=2:0 qual=2:0 priv=2:0 miss=2:0 ins=2");
                Check(publicLookups == lookups, "different layout or 1.3 manifest never consults the catalog");
                Check(!host.LoadModFromDirectory((publicRoot / "old").string()).isOk(),
                      "1.4 manifest rejects a 1.3 descriptor");
            }
            {
                auto noCatalog = publicPolicy;
                noCatalog.publicSymbols.reset();
                ModHost host(context, {}, noCatalog);
                Check(host.LoadModFromDirectory((publicRoot / "only").string()).isOk(), "host without catalog");
                report(host, "only", "fn=2:0 var=2:0 qual=2:0 priv=2:0 miss=2:0 ins=2");
            }
            {
                // Falha do catálogo não abre o caminho privado, mesmo com fingerprint.
                auto broken = std::make_shared<NativePublicSymbols>();
                broken->layoutId = layout;
                broken->resolve = [](const char*, uintptr_t*) -> ShipNativeStatus {
                    throw std::runtime_error("catalog");
                };
                auto everything = std::make_shared<NativeEscapeHatch>(*hatch);
                everything->resolve = [](const char*, uintptr_t* address) -> ShipNativeStatus {
                    *address = 0x6000;
                    return SHIP_NATIVE_OK;
                };
                auto throwing = publicPolicy;
                throwing.publicSymbols = broken;
                throwing.escapeHatch = everything;
                ModHost host(context, {}, throwing);
                Check(host.LoadModFromDirectory((publicRoot / "mixed").string()).isOk(), "broken catalog still loads");
                report(host, "mixed", "fn=3:0 var=3:0 qual=0:6000 priv=3:0 miss=3:0 ins=1");
            }
            {
                // Carga direta, sem parser: o loader repete as regras.
                auto parsed = ParseManifestString(ManifestText("test.public.direct") + core +
                                                  ProviderText("provider/module.bin", "1.4") + layoutLine);
                Check(parsed.isOk(), "direct 1.4 manifest parses");
                if (parsed.isOk()) {
                    auto manifest = *parsed.value;
                    const auto callReport = [&](const Manifest& value) {
                        auto provider = NativeProvider::Load(value, publicRoot / "only", publicPolicy);
                        if (!provider.isOk()) return "load: " + provider.message;
                        char buffer[256];
                        const auto result = (*provider.value)->Call("report", "", 0, buffer, sizeof(buffer));
                        return result.code == ErrorCode::Ok ? std::string(buffer, result.size) : std::string("call");
                    };
                    manifest.provider->hostLayoutId = std::string(64, 'C');
                    Check(callReport(manifest) == "fn=0:2000 var=0:3000 qual=2:0 priv=2:0 miss=2:0 ins=2",
                          "direct load compares the layout without case");
                    manifest.provider->hostLayoutId = std::string(63, 'c') + "d";
                    Check(callReport(manifest).starts_with("load: host_layout_id cccccccccccc... differs"),
                          "direct load disables a divergent layout");
                    manifest.provider->hostLayoutId.clear();
                    Check(callReport(manifest) == "fn=2:0 var=2:0 qual=2:0 priv=2:0 miss=2:0 ins=2",
                          "direct load without host_layout_id is unaffected");
                    manifest.provider->hostLayoutId = std::string(64, 'C');
                    manifest.kind = ModKind::Mod;
                    manifest.loadPhase = ModLoadPhase::Runtime;
                    Check(callReport(manifest) == "fn=2:0 var=2:0 qual=2:0 priv=2:0 miss=2:0 ins=2",
                          "direct load keeps the public path closed to ordinary mods");
                    manifest.kind = ModKind::CoreExtension;
                    manifest.loadPhase = ModLoadPhase::PreGame;
                    manifest.provider->hostLayoutId = "xyz";
                    Check(!NativeProvider::Load(manifest, publicRoot / "only", publicPolicy).isOk(),
                          "direct load rejects a malformed layout id");
                }
            }
        }
        {
            // Proteção de boot e atribuição de crash (COREEXT-009).
            const auto guardRoot = root / ("guard-" + game);
            const auto guardCache = root / ("guard-cache-" + game);
            MakeMod(guardRoot / "native", argv[1], "test.guard");
            auto readText = [](const fs::path& path) {
                std::ifstream input(path, std::ios::binary);
                return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            };
            {
                ModHost host(context, {}, policy);
                host.EnableBootGuard(guardRoot);
                const auto loaded = host.LoadModsFromRoot(guardRoot, guardCache);
                Check(loaded.isOk() && loaded.value->loadedIds == std::vector<std::string>{"test.guard"},
                      "guard loads healthy native mod");
                Check(readText(guardRoot / ".shiplua-boot") == "running\t\n", "marker says running after load");
                char report[4096];
                size_t used = 0;
#ifdef _WIN32
                const auto dll = LoadLibraryW((guardRoot / "native/provider/module.bin").c_str());
                const auto query = dll ? reinterpret_cast<uintptr_t>(GetProcAddress(dll, "ShipNative_Query")) : 0;
                char owner[128] = {};
                Check(query && FindNativeModuleOwner(query, owner, sizeof(owner)) && std::string(owner) == "test.guard",
                      "module map attributes the provider DLL");
                if (dll) FreeLibrary(dll);
#endif
                {
                    const NativeActivityScope outer("test.guard", "call", "echo");
                    const NativeActivityScope inner("test.other", "hook", "oot.actor.update");
                    used = WriteNativeCrashReport(report, sizeof(report));
                }
                const std::string text(report, used);
                Check(text.find("mod 'test.other' em hook oot.actor.update") != std::string::npos &&
                          text.find("mod 'test.guard' em call echo") != std::string::npos &&
                          text.find("'test.other' sera desativado") != std::string::npos,
                      "crash report lists activity and blames the innermost owner: " + text);
                Check(readText(guardRoot / ".shiplua-boot") == "crashed\ttest.other\n", "crash marks the blamed mod");
                used = WriteNativeCrashReport(report, 16);
                Check(used <= 16, "crash report respects capacity");
            }
            {
                // Simula o marcador de um boot que caiu durante o init do mod.
                std::ofstream(guardRoot / ".shiplua-boot", std::ios::binary) << "loading\ttest.guard\n";
                ModHost host(context, {}, policy);
                host.EnableBootGuard(guardRoot);
                const auto loaded = host.LoadModsFromRoot(guardRoot, guardCache);
                Check(loaded.isOk() && loaded.value->loadedIds.empty() &&
                          loaded.value->rejected.count("test.guard") &&
                          loaded.value->rejected.at("test.guard").find("prote") != std::string::npos,
                      "mod that crashed the boot is disabled");
                const auto disabled = readText(guardRoot / ".shiplua-disabled");
                Check(disabled.find("test.guard\t") != std::string::npos &&
                          disabled.find("test.other\t") == std::string::npos,
                      "disabled list names the mod (the earlier crash marker was overwritten by the new boot)");
                host.ConfirmBoot();
                Check(!fs::exists(guardRoot / ".shiplua-boot"), "confirm removes marker");
            }
            {
                fs::remove(guardRoot / ".shiplua-disabled");
                ModHost host(context, {}, policy);
                host.EnableBootGuard(guardRoot);
                const auto loaded = host.LoadModsFromRoot(guardRoot, guardCache);
                Check(loaded.isOk() && loaded.value->loadedIds == std::vector<std::string>{"test.guard"},
                      "removing the disabled line re-enables the mod");
                host.ConfirmBoot();
                char report[1024];
                const NativeActivityScope activity("test.guard", "call", "echo");
                const auto used = WriteNativeCrashReport(report, sizeof(report));
                Check(std::string(report, used).find("sera desativado") == std::string::npos &&
                          !fs::exists(guardRoot / ".shiplua-boot"),
                      "after confirm a crash is reported but no mod is disabled");
            }
        }
        {
            const auto mods = root / ("core-duplicate-" + game);
            const std::string fields = "kind='core_extension'\nload_phase='pre_game'\n";
            MakeMod(mods / "one", argv[7], "test.core.one", "loaded=true", fields, "1.1");
            MakeMod(mods / "two", argv[7], "test.core.two", "loaded=true", fields, "1.1");
            ModHost host(context, {}, policy);
            const auto loaded = host.LoadModsFromRoot(mods, root / ("duplicate-cache-" + game));
            Check(loaded.isOk() && loaded.value->loadedIds ==
                      std::vector<std::string>{"test.core.one"},
                  "first core service owner remains loaded");
            Check(loaded.isOk() && loaded.value->rejected.contains("test.core.two"),
                  "duplicate core service is isolated and rejected");
        }
        {
            const auto mods = root / ("core-rollback-" + game);
            MakeMod(mods / "z-core", argv[7], "test.core.rollback", "error('core rollback')",
                    "kind='core_extension'\nload_phase='pre_game'\n", "1.1");
            MakeMod(mods / "a-consumer", argv[8], "test.consumer.rollback",
                    "assert(require('ship').native.call('read_core','')=='42')", {}, "1.1");
            ModHost host(context, {}, policy);
            const auto loaded = host.LoadModsFromRoot(mods, root / ("rollback-cache-" + game));
            Check(loaded.isOk() && loaded.value->rejected.contains("test.core.rollback"),
                  "failed core entrypoint is rejected");
            Check(loaded.isOk() && loaded.value->rejected.contains("test.consumer.rollback") &&
                      host.Count() == 0,
                  "failed core publishes no residual service to later mods");
        }
        {
            const auto staging = root / ("core-package-staging-" + game);
            const auto mods = root / ("core-packages-" + game);
            const auto cache = root / ("core-package-cache-" + game);
            fs::create_directories(mods);
            MakeMod(staging / "core", argv[7], "test.packaged.core", "loaded=true",
                    "kind='core_extension'\nload_phase='pre_game'\n", "1.1");
            MakeMod(staging / "consumer", argv[8], "test.packaged.consumer",
                    "assert(require('ship').native.call('read_core','')=='42')", {}, "1.1");
            Package(staging / "core", mods / "z-core.zip");
            Package(staging / "consumer", mods / "a-consumer.zip");
            ModHost host(context, {}, policy);
            const auto loaded = host.LoadModsFromRoot(mods, cache);
            Check(loaded.isOk() && loaded.value->loadedIds ==
                      std::vector<std::string>{"test.packaged.core", "test.packaged.consumer"},
                  "core extension and consumer load as independent ZIP mods");
            host.UnloadAll();
            Check(fs::is_empty(cache), "packaged core and consumer release extraction cache");
        }
        for (int index = 2; index <= 6; ++index) {
            MakeMod(root/"bad", argv[index], "test.bad");
            ModHost host(context, {}, policy);
            const auto result = host.LoadModFromDirectory((root/"bad").string());
            Check(!result.isOk() && host.Count() == 0, "invalid ABI/init/duplicate/export rolls back");
            Check(service.initialized == service.shutdown, "partial init cleanup");
        }
        MakeMod(root/"bad", argv[1], "test.bad", "error('rollback')");
        {
            ModHost host(context, {}, policy);
            const auto result = host.LoadModFromDirectory((root/"bad").string());
            Check(result.code == ErrorCode::ScriptFailure && host.Count() == 0, "Lua failure rollback");
        }
        Check(service.initialized == service.shutdown, "Lua failure invokes shutdown");
        {
            ModHost host(context, {}, policy);
            MakeMod(root/"gc", argv[1], "test.gc", R"lua(
                local n=require('ship').native
                finalizer=setmetatable({}, {__gc=function() n.call('echo','gc') end})
            )lua");
            Check(host.LoadModFromDirectory((root/"gc").string()).isOk(), "finalizer mod load");
            const auto before = service.calls;
            Check(host.UnloadMod("test.gc").isOk(), "unload with captured native closure");
            Check(service.calls == before+1, "finalizer calls provider while DLL and context remain alive");
            MakeMod(root/"gc", argv[1], "test.gc", R"lua(
                local n=require('ship').native
                finalizer=setmetatable({}, {__gc=function() n.call('echo','gc-rollback') end})
                error('rollback with finalizer')
            )lua");
            const auto rollbackBefore = service.calls;
            Check(!host.LoadModFromDirectory((root/"gc").string()).isOk(), "rollback with finalizer");
            Check(service.calls == rollbackBefore+1, "rollback finalizer runs before provider shutdown");
        }
        {
            Package(root/"good", root/"native.shipmod");
            ModHost host(context, {}, policy);
            Check(host.LoadModFromPackage((root/"native.shipmod").string(), (root/"cache").string()).isOk(),
                  "load packaged native mod");
            Run(host, "test.native", "assert(require('ship').native.call('echo','package')=='package')");
            Check(host.UnloadMod("test.native").isOk(), "package unload releases DLL before cleanup");
            Check(fs::is_empty(root/"cache"), "package cache empty after unload");
        }
        {
            ModHost host(context, {}, policy);
            fs::create_directories(root/"plain");
            std::ofstream(root/"plain/manifest.toml") << ManifestText("test.plain");
            std::ofstream(root/"plain/main.lua") << "local n=require('ship').native; assert(not n.has('echo')); "
                "local x,e=n.call('echo',''); assert(x==nil and e.code=='unsupported')";
            Check(host.LoadModFromDirectory((root/"plain").string()).isOk(), "plain Lua has no native privileges");
            const auto parsed = ParseManifestString(ManifestText("test.native")+ProviderText());
            Check(host.LoadModFromManifestAndSource(*parsed.value, "").code == ErrorCode::InvalidArgument,
                  "no native loading from source without directory");
        }
        Check(service.initialized == service.shutdown, "all providers shut down");
        {
            auto parsed = ParseManifestString(ManifestText("test.native")+ProviderText());
            auto provider = NativeProvider::Load(*parsed.value, root/"good", policy);
            Check(provider.isOk(), "direct provider load for thread guard");
            if (provider.isOk()) {
                NativeCallResult wrongThread;
                std::thread worker([&] {
                    char response[16];
                    wrongThread = (*provider.value)->Call("echo", "x", 1, response, sizeof(response));
                });
                worker.join();
                Check(wrongThread.code == ErrorCode::InvalidState, "reject native call on foreign thread");
            }
            parsed.value->provider->win64 = "provider/missing.bin";
            parsed.value->provider->linux64 = "provider/missing.bin";
            parsed.value->provider->macos = "provider/missing.bin";
            Check(!NativeProvider::Load(*parsed.value, root/"good", policy).isOk(), "reject missing library");
        }
        {
            std::error_code error;
            fs::create_directory_symlink(root/"good", root/"linked", error);
            if (!error) {
                ModHost host(context, {}, policy);
                const auto result = host.LoadModFromDirectory((root/"linked").string());
                Check(result.code == ErrorCode::PermissionDenied, "reject linked mod root");
                fs::remove(root/"linked");
            } else {
                std::cout << "Symlink test skipped: OS denied creating the fixture (" << error.message() << ").\n";
            }
        }
#ifdef _WIN32
        {   // SDK v1 (D9): junção acima da raiz do mod é aceita; junção na raiz ou dentro do mod continua recusada.
            const auto real = root / ("junction-real-" + game);
            const auto via = root / ("junction-via-" + game);
            MakeMod(real / "mod", argv[1], "test.native");
            MakeMod(real / "inner", argv[1], "test.native");
            fs::rename(real / "inner/provider", real / "inner/provider-real");
            const bool viaMade = MakeJunction(via, real);
            const bool innerMade = MakeJunction(real / "inner/provider", real / "inner/provider-real");
            const bool rootMade = MakeJunction(real / "linked-root", real / "mod");
            Check(viaMade && innerMade && rootMade, "create junction fixtures");
            if (viaMade) {
                ModHost host(context, {}, policy);
                const auto result = host.LoadModFromDirectory((via / "mod").string());
                Check(result.isOk(), "accept native mod whose path goes through a junction: " + result.message);
                if (result.isOk()) {
                    Run(host, "test.native", "assert(require('ship').native.call('echo','junction')=='junction')");
                    Check(host.UnloadMod("test.native").isOk(), "unload mod loaded through a junction");
                }
                const auto direct = NativeProvider::Load(
                    *ParseManifestString(ManifestText("test.native") + ProviderText()).value, via / "mod", policy);
                Check(direct.isOk(), "provider load through a junction ancestor");
            }
            if (innerMade) {
                ModHost host(context, {}, policy);
                const auto result = host.LoadModFromDirectory((real / "inner").string());
                Check(result.code == ErrorCode::PermissionDenied, "reject junction inside the mod");
                RemoveJunction(real / "inner/provider");
            }
            if (rootMade) {
                ModHost host(context, {}, policy);
                const auto result = host.LoadModFromDirectory((real / "linked-root").string());
                Check(result.code == ErrorCode::PermissionDenied, "reject junction as the mod root");
                RemoveJunction(real / "linked-root");
            }
            if (viaMade) RemoveJunction(via);
            Check(service.initialized == service.shutdown, "junction providers shut down");
        }
#endif
    }
    for (const std::string path : {"../escape.dll", "/absolute.dll", "C:/evil.dll", "a/../../evil.dll", "a\\evil.dll", "a/./evil.dll"}) {
        Check(!ParseManifestString(ManifestText("test.invalid")+ProviderText(path)).isOk(), "reject path " + path);
    }
    Check(!ParseManifestString(ManifestText("test.invalid")+"provider='oops'\n").isOk(), "provider type");
    Check(!ParseManifestString(ManifestText("test.invalid")+ProviderText()+"unknown='x'\n").isOk(), "unknown provider field");
    Check(!ParseManifestString(ManifestText("test.invalid")+"[provider]\nabi_version='1.0'\n").isOk(), "missing binary");
    Check(!ParseManifestString(ManifestText("test.invalid")+
        "kind='core_extension'\nload_phase='pre_game'\n"+ProviderText()).isOk(),
        "core extension requires ABI 1.1");
    Check(!ParseManifestString(ManifestText("test.invalid")+ProviderText("provider/module.bin", "1.3")+
        "host_fingerprints=['" + std::string(64, 'a') + "']\n").isOk(),
        "host_fingerprints only for core extensions");
    Check(!ParseManifestString(ManifestText("test.invalid")+"kind='core_extension'\nload_phase='pre_game'\n"+
        ProviderText("provider/module.bin", "1.3")+"host_fingerprints=['xyz']\n").isOk(),
        "host_fingerprints must be SHA-256");
    Check(!ParseManifestString(ManifestText("test.invalid")+
        "load_phase='pre_game'\n"+ProviderText()).isOk(),
        "pre_game phase is reserved for core extensions");
    {   // ABI 1.4 (RFC 0029): host_layout_id em provider 1.4 (D15); fingerprints em core extension 1.3 e 1.4.
        const std::string core = "kind='core_extension'\nload_phase='pre_game'\n";
        const std::string layout = "host_layout_id='" + std::string(64, 'C') + "'\n";
        const auto v14 = ProviderText("provider/module.bin", "1.4");
        const auto parsed = ParseManifestString(ManifestText("test.layout") + core + v14 + layout);
        Check(parsed.isOk() && parsed.value->provider->hostLayoutId == std::string(64, 'c'),
              "1.4 core extension accepts host_layout_id normalized to lowercase");
        Check(ParseManifestString(ManifestText("test.layout") + core + v14).isOk(),
              "1.4 core extension without layout or fingerprints");
        Check(ParseManifestString(ManifestText("test.layout") + core + v14 + layout +
                                  "host_fingerprints=['" + std::string(64, 'a') + "']\n").isOk(),
              "1.4 core extension accepts both gates");
        Check(ParseManifestString(ManifestText("test.layout") + v14).isOk(), "ordinary mod may negotiate ABI 1.4");
        Check(!ParseManifestString(ManifestText("test.layout") + core +
                                   ProviderText("provider/module.bin", "1.3") + layout).isOk(),
              "host_layout_id requires ABI 1.4");
        // SDK v1 D15: host_layout_id vale para qualquer provider ABI 1.4, não só core extension.
        Check(ParseManifestString(ManifestText("test.layout") + v14 + layout).isOk(),
              "host_layout_id is accepted in an ordinary ABI 1.4 provider (D15)");
        for (const auto& bad : std::vector<std::string>{
                 "host_layout_id='xyz'\n", "host_layout_id='" + std::string(63, 'a') + "'\n",
                 "host_layout_id='" + std::string(64, 'g') + "'\n", "host_layout_id=7\n"}) {
            Check(!ParseManifestString(ManifestText("test.layout") + core + v14 + bad).isOk(),
                  "reject malformed host_layout_id: " + bad);
        }
    }
    for (const std::string range : {">=0.4.1", "*", ">0.4.999", ">=0.5.0-alpha"}) {
        auto source = ManifestText("test.invalid") + ProviderText();
        source.replace(source.find(">=1.0.0 <2.0.0"), std::string(">=1.0.0 <2.0.0").size(), range);
        Check(!ParseManifestString(source).isOk(), "native range excludes legacy versions: " + range);
    }
    // Arquivos de teste exclusivamente sob diretório temporário único desta execução.
    fs::remove_all(root);
    if (failures) { std::cerr << failures << " failures\n"; return 1; }
    std::cout << "Native providers: directory, package, ABI, services, isolation and rollback passed (oot/mm).\n";
    return 0;
}
