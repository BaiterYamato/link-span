// SDK v1: regras de manifesto da SDK-V1-NEI-PIN2 (D13, D15, D17), só parser.
#include <iostream>
#include <optional>
#include <string>
#include <utility>

#include "shiplua/manifest/ManifestParser.h"

using namespace ShipLua;

namespace {
int failures = 0;
void Check(bool ok, const std::string& message) {
    if (!ok) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

const std::string kLayout(64, 'A');
const std::string kSha(64, 'b');

std::string Head(const std::string& api = ">=0.5.0 <0.6.0") {
    return "id='test.sdkv1'\nname='t'\nversion='1.0.0'\napi='" + api + "'\nentrypoint='main.lua'\n";
}
const std::string kCore = "kind='core_extension'\nload_phase='pre_game'\n";
std::string Provider(const std::string& abi, const std::string& extra = {}) {
    return "[provider]\nabi_version='" + abi + "'\nwin64='provider/a.dll'\n" + extra;
}
const std::string kLayoutLine = "host_layout_id='" + kLayout + "'\n";
const std::string kAccess = "internal_access='nei-core'\n";
const std::string kPins = "patch_pins='provider/patch-pins.json'\npatch_pins_sha256='" + kSha + "'\n";

bool Refused(const Result<Manifest>& result, const std::string& text) {
    return !result.isOk() && result.message.find(text) != std::string::npos;
}
} // namespace

int main() {
    // D15: host_layout_id em qualquer provider ABI 1.4.
    {
        const auto mod = ParseManifestString(Head() + Provider("1.4", kLayoutLine));
        Check(mod.isOk() && mod.value->kind == ModKind::Mod &&
                  mod.value->provider->hostLayoutId == std::string(64, 'a'),
              "D15: ordinary ABI 1.4 mod declares host_layout_id: " + mod.message);
        Check(ParseManifestString(Head() + kCore + Provider("1.4", kLayoutLine)).isOk(),
              "D15: core extension keeps host_layout_id");
        Check(Refused(ParseManifestString(Head() + Provider("1.3", kLayoutLine)), "requires provider ABI 1.4"),
              "D15: host_layout_id still needs ABI 1.4");
    }

    // D13: internal_access + host_layout_id; patch_pins exigem internal_access.
    {
        const auto ok = ParseManifestString(Head() + kCore + Provider("1.4", kLayoutLine + kAccess + kPins));
        Check(ok.isOk() && ok.value->provider->internalAccess == "nei-core" &&
                  ok.value->provider->patchPins == "provider/patch-pins.json" &&
                  ok.value->provider->patchPinsSha256 == kSha && ok.value->warnings.empty(),
              "D13: internal access manifest parses: " + ok.message);
        Check(Refused(ParseManifestString(Head() + kCore + Provider("1.4", kAccess)),
                      "internal_access requires provider.host_layout_id"),
              "D13: internal_access without host_layout_id is refused");
        Check(Refused(ParseManifestString(Head() + Provider("1.4", kLayoutLine + kAccess)),
                      "internal_access requires a pre_game core_extension with ABI 1.4"),
              "D13: internal_access in an ordinary mod is refused");
        Check(Refused(ParseManifestString(Head() + kCore + Provider("1.3", kAccess)),
                      "internal_access requires a pre_game core_extension with ABI 1.4"),
              "D13: internal_access needs ABI 1.4");
        Check(Refused(ParseManifestString(Head() + kCore + Provider("1.4", kLayoutLine + kPins)),
                      "patch_pins requires provider.internal_access"),
              "D13: patch_pins without internal_access is refused");
        Check(Refused(ParseManifestString(Head() + kCore +
                                          Provider("1.4", kLayoutLine + kAccess +
                                                              "patch_pins='provider/patch-pins.json'\n")),
                      "go together"),
              "D13: patch_pins without patch_pins_sha256 is refused");
        Check(!ParseManifestString(Head() + kCore + Provider("1.4", kLayoutLine + "internal_access='NEI core'\n"))
                   .isOk(),
              "D13: internal_access must be a list name");
        Check(!ParseManifestString(Head() + kCore +
                                   Provider("1.4", kLayoutLine + kAccess +
                                                       "patch_pins='../x.json'\npatch_pins_sha256='" + kSha + "'\n"))
                   .isOk(),
              "D13: patch_pins path cannot traverse");
    }

    // D7/D13: host_fingerprints aceito com aviso de depreciado.
    {
        const auto fp = ParseManifestString(Head() + kCore +
                                            Provider("1.4", "host_fingerprints=['" + std::string(64, 'c') + "']\n"));
        Check(fp.isOk() && fp.value->warnings.size() == 1 &&
                  fp.value->warnings[0].find("host_fingerprints is deprecated") != std::string::npos,
              "host_fingerprints parses with a deprecation warning");
    }

    // D17 (2): api pré-release 1.0 sem engine conta como 1.0 (upstream), não como legado.
    {
        struct Case {
            const char* api;
            EngineMode mode;
            bool legacy;
        };
        for (const auto& c : {Case{">=1.0.0-alpha.1", EngineMode::Upstream, false},
                              Case{">=1.0.0-alpha.7 <2.0.0", EngineMode::Upstream, false},
                              Case{">=1.0.0-0", EngineMode::Upstream, false},
                              Case{">=1.0.0", EngineMode::Upstream, false},
                              Case{">=0.9.9 <1.0.0", EngineMode::Extended, true},
                              Case{">=0.5.0 <0.6.0", EngineMode::Extended, true}}) {
            const auto parsed = ParseManifestString(Head(c.api));
            Check(parsed.isOk(), std::string("api parses: ") + c.api);
            if (!parsed.isOk()) continue;
            const auto resolved = ResolveEngineMode(*parsed.value);
            Check(resolved.mode == c.mode && resolved.legacyDefault == c.legacy,
                  std::string("D17: engine default for api ") + c.api);
        }
    }

    // D17 (3): chave engine depois de um [table] não é mais ignorada calada.
    {
        for (const std::string section : {"host", "capabilities", "load", "permissions", "limits", "resources"}) {
            const auto parsed =
                ParseManifestString(Head(">=1.0.0") + "[" + section + "]\nengine = \"extended\"\n");
            Check(Refused(parsed, "'engine' is inside [" + section + "]"),
                  "D17: engine inside [" + section + "] is refused: " + parsed.message);
        }
        const auto inProvider = ParseManifestString(Head() + Provider("1.4", "engine = \"extended\"\n"));
        Check(Refused(inProvider, "'engine' is inside [provider]"), "D17: engine inside [provider] is refused");
        const auto top = ParseManifestString(Head(">=1.0.0") + "engine = \"extended\"\n[host]\nshipwright='>=9.3'\n");
        Check(top.isOk() && top.value->engine == EngineMode::Extended, "D17: top-level engine still works");
    }

    // SDK-V1-INTEGRATE2 (D22/N1): qualquer tabela conta, conhecida ou não, em qualquer profundidade, com a mesma
    // mensagem (antes [metadata] passava calado como upstream e [dependencies] dava "invalid range").
    {
        const std::pair<std::string, std::string> cases[] = {
            { "[metadata]\nengine = \"extended\"\n", "metadata" },
            { "[mod]\nengine = \"extended\"\n", "mod" },
            { "[dependencies]\nengine = \"extended\"\n", "dependencies" },
            { "[metadata.extra]\nengine = \"extended\"\n", "metadata.extra" },
            { "[[blocks]]\nengine = \"extended\"\n", "blocks" },
            { "info = { engine = \"extended\" }\n", "info" },
        };
        for (const auto& [text, section] : cases) {
            const auto parsed = ParseManifestString(Head(">=1.0.0") + text);
            Check(Refused(parsed, "'engine' is inside [" + section + "]"),
                  "N1: engine inside [" + section + "] is refused with the D17 message: " + parsed.message);
        }
        const auto other = ParseManifestString(Head(">=1.0.0") + "[metadata]\nmotor = \"extended\"\n");
        Check(other.isOk() && other.value->engine == std::nullopt, "N1: unrelated key in an unknown table is ignored");
    }

    if (failures) {
        std::cerr << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "manifest sdk v1 tests passed\n";
    return 0;
}
