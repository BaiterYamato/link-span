#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <miniz.h>

#include "shiplua/host/ModHost.h"

namespace {

int failures = 0;

void Check(bool condition, const std::string &message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
  }
}

void WriteText(const std::filesystem::path &path, const std::string &contents) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << contents;
}

std::string Manifest(const std::string &id, const std::string &extra = {}) {
  return "id = \"" + id + "\"\nname = \"" + id +
         "\"\nversion = \"1.0.0\"\n"
         "api = \">=1.0.0 <2.0.0\"\nentrypoint = \"main.lua\"\n" +
         extra;
}

void WriteDirectoryMod(const std::filesystem::path &root,
                       const std::string &folder, const std::string &manifest,
                       const std::string &source = "loaded = true\n") {
  WriteText(root / folder / "manifest.toml", manifest);
  WriteText(root / folder / "main.lua", source);
}

bool WritePackage(const std::filesystem::path &path,
                  const std::string &manifest, const std::string &source) {
  mz_zip_archive archive{};
  if (!mz_zip_writer_init_file(&archive, path.string().c_str(), 0)) {
    return false;
  }
  bool ok = mz_zip_writer_add_mem(&archive, "manifest.toml", manifest.data(),
                                  manifest.size(), MZ_BEST_COMPRESSION) != 0;
  ok = mz_zip_writer_add_mem(&archive, "main.lua", source.data(), source.size(),
                             MZ_BEST_COMPRESSION) != 0 &&
       ok;
  ok = mz_zip_writer_finalize_archive(&archive) != 0 && ok;
  mz_zip_writer_end(&archive);
  return ok;
}

ShipLua::ModHost MakeHost(const std::string &game = "oot",
                          const std::string &version = "9.1.2",
                          std::vector<std::string> availableGames = {}) {
  ShipLua::LuaApiHostContext context{game, version, "0.1.0", {}};
  context.availableGames = std::move(availableGames);
  return ShipLua::ModHost(std::move(context));
}

void TestDeterministicDependencies(const std::filesystem::path &root) {
  const auto mods = root / "dependencies";
  std::filesystem::create_directories(mods);
  WriteDirectoryMod(
      mods, "feature",
      Manifest("example.feature",
               "[dependencies]\n\"example.core\" = \">=1.0 <2.0\"\n"));
  WriteDirectoryMod(mods, "core", Manifest("example.core"));

  auto host = MakeHost();
  auto result = host.LoadModsFromRoot(mods, root / "cache-dependencies");
  Check(result.isOk(), "dependency root should load: " + result.message);
  Check(result.isOk() &&
            result.value->loadedIds ==
                std::vector<std::string>{"example.core", "example.feature"},
        "dependencies should determine load order");
  Check(host.Count() == 2, "both dependency mods should remain loaded");
}

void TestCompatibilityAndFailureIsolation(const std::filesystem::path &root) {
  const auto mods = root / "compatibility";
  std::filesystem::create_directories(mods);
  WriteDirectoryMod(mods, "healthy",
                    Manifest("example.healthy", "games = [\"oot\"]\n"));
  WriteDirectoryMod(mods, "wrong-game",
                    Manifest("example.wrong_game", "games = [\"mm\"]\n"));
  WriteDirectoryMod(
      mods, "wrong-host",
      Manifest("example.wrong_host", "[host]\nshipwright = \">=10.0\"\n"));
  WriteDirectoryMod(
      mods, "wrong-api",
      "id = \"example.wrong_api\"\nname = \"example.wrong_api\"\n"
      "version = \"1.0.0\"\napi = \">=0.5.0 <0.6.0\"\n"
      "entrypoint = \"main.lua\"\n");
  WriteDirectoryMod(mods, "broken", Manifest("example.broken"),
                    "error('boom')\n");
  WriteDirectoryMod(
      mods, "dependent",
      Manifest("example.dependent",
               "[dependencies]\n\"example.broken\" = \">=1.0 <2.0\"\n"));

  auto host = MakeHost();
  auto result = host.LoadModsFromRoot(mods, root / "cache-compatibility");
  Check(result.isOk(), "per-mod failures should not abort the root");
  Check(result.isOk() && result.value->loadedIds ==
                             std::vector<std::string>{"example.healthy"},
        "only compatible healthy mod should load");
  Check(result.isOk() && result.value->rejected.contains("example.wrong_game"),
        "wrong game should be reported");
  Check(result.isOk() && result.value->rejected.contains("example.wrong_host"),
        "wrong host version should be reported");
  Check(result.isOk() && result.value->rejected.contains("example.wrong_api"),
        "wrong API version should be reported");
  Check(result.isOk() && result.value->rejected.contains("example.broken"),
        "script failure should be reported");
  Check(result.isOk() && result.value->rejected.contains("example.dependent"),
        "dependent of a failed script should be rejected");
}

void TestPackageOwnership(const std::filesystem::path &root) {
  const auto mods = root / "packages";
  const auto cache = root / "cache-packages";
  std::filesystem::create_directories(mods);
  Check(WritePackage(mods / "example.zip", Manifest("example.package"),
                     "loaded = true\n"),
        "package fixture should be created");

  auto host = MakeHost();
  auto result = host.LoadModsFromRoot(mods, cache);
  Check(result.isOk() && result.value->loadedIds ==
                             std::vector<std::string>{"example.package"},
        "ZIP package should load from root");
  Check(std::filesystem::exists(cache), "package cache should exist");
  Check(host.UnloadMod("example.package").isOk(), "package should unload");
  Check(std::filesystem::is_empty(cache),
        "unload should remove owned extraction directory");
}

void TestVLink4DualGameRequirement(const std::filesystem::path &root) {
  const auto mods = root / "dual-requirement";
  const std::string dual = "requires_both_games = true\n"
                           "games = [\"oot\", \"mm\"]\n";
  WriteDirectoryMod(mods, "unpacked", Manifest("example.dual.unpacked", dual));
  Check(WritePackage(mods / "packed.shipmod",
                     Manifest("example.dual.packed", dual), "loaded = true\n"),
        "dual-world package fixture should be created");

  auto singleHost = MakeHost();
  auto rejected = singleHost.LoadModsFromRoot(mods, root / "cache-dual-single");
  Check(rejected.isOk(), "dual-world rejection should be isolated per mod");
  Check(rejected.isOk() && rejected.value->loadedIds.empty(),
        "single-game runtime must not load dual-world mods");
  Check(rejected.isOk() &&
            rejected.value->rejected.contains("example.dual.unpacked") &&
            rejected.value->rejected.contains("example.dual.packed"),
        "both unpacked and .shipmod dual-world mods must be rejected");

  auto dualHost = MakeHost("oot", "9.1.2", {"oot", "mm"});
  auto accepted = dualHost.LoadModsFromRoot(mods, root / "cache-dual-ready");
  Check(accepted.isOk() && accepted.value->loadedIds.size() == 2,
        "runtime with both games available should load dual-world mods");
}

void TestLoadedDirectories(const std::filesystem::path& root) {
  const auto mods = root / "reported-directories";
  const auto cache = root / "cache-reported-directories";
  WriteDirectoryMod(mods, "a-rejected", Manifest("example.shared", "games = [\"mm\"]\n"));
  WriteDirectoryMod(mods, "b-loaded", Manifest("example.shared", "games = [\"oot\"]\n"));
  WriteDirectoryMod(mods, "broken", Manifest("example.broken"), "error('boom')\n");
  Check(WritePackage(mods / "packed.shipmod", Manifest("example.packed"), "loaded = true\n"),
        "fixture .shipmod criada");
  Check(WritePackage(mods / "zipped.zip", Manifest("example.zipped"), "loaded = true\n"),
        "fixture ZIP criada");
  auto host = MakeHost();
  auto result = host.LoadModsFromRoot(mods, cache);
  Check(result.isOk(), "relatório da raiz disponível");
  if (!result.isOk()) return;
  const auto& directories = result.value->loadedDirectories;
  Check(directories.size() == 3 && result.value->loadedIds.size() == 3,
        "só mods carregados recebem origem");
  const auto shared = directories.find("example.shared");
  Check(shared != directories.end() &&
            shared->second == std::filesystem::absolute(mods / "b-loaded").lexically_normal() &&
            shared->second != std::filesystem::absolute(mods / "a-rejected").lexically_normal(),
        "mesmo id não aceita a origem rejeitada");
  Check(directories.find("example.broken") == directories.end(), "falha de script não recebe origem");
  for (const auto* id : {"example.packed", "example.zipped"}) {
    const auto found = directories.find(id);
    Check(found != directories.end(), "pacote carregado tem origem");
    if (found == directories.end()) continue;
    Check(found->second.is_absolute() &&
              found->second.parent_path() == std::filesystem::absolute(cache).lexically_normal() &&
              std::filesystem::is_regular_file(found->second / "manifest.toml"),
          "origem do pacote é a pasta extraída, não o arquivo fonte");
  }
  host.UnloadAll();
}

void TestInvalidRoot(const std::filesystem::path &root) {
  auto host = MakeHost();
  auto result = host.LoadModsFromRoot(root / "missing", root / "cache-missing");
  Check(!result.isOk() && result.code == ShipLua::ErrorCode::InvalidArgument,
        "missing root should be a top-level error");
}

// SDK v1 D1: o relatório leva o motor resolvido de cada mod carregado, e só mods carregados contam.
void TestEngineGate(const std::filesystem::path &root) {
  const auto mixed = root / "engine-mixed";
  WriteDirectoryMod(mixed, "legacy",
                    "id = \"engine.legacy\"\nname = \"engine.legacy\"\nversion = \"1.0.0\"\n"
                    "api = \">=0.5 <2.0\"\nentrypoint = \"main.lua\"\n");
  WriteDirectoryMod(mixed, "up", Manifest("engine.up", "engine = \"upstream\"\n"));
  WriteDirectoryMod(mixed, "ext", Manifest("engine.ext", "engine = \"extended\"\n"));
  WriteDirectoryMod(mixed, "bad", Manifest("engine.bad", "engine = \"turbo\"\n"));
  WriteDirectoryMod(mixed, "broken", Manifest("engine.broken", "engine = \"extended\"\n"),
                    "error('boom')\n");
  {
    auto host = MakeHost();
    auto result = host.LoadModsFromRoot(mixed, root / "cache-engine-mixed");
    Check(result.isOk(), "engine root should load");
    if (result.isOk()) {
      const auto &report = *result.value;
      Check(report.loadedIds.size() == 3 && report.engines.size() == 3,
            "legacy, upstream and extended mods load with a resolved engine");
      const auto legacy = report.engines.find("engine.legacy");
      Check(legacy != report.engines.end() &&
                legacy->second.mode == ShipLua::EngineMode::Extended &&
                legacy->second.legacyDefault,
            "legacy mod without engine resolves to extended with warning flag");
      const auto up = report.engines.find("engine.up");
      Check(up != report.engines.end() &&
                up->second.mode == ShipLua::EngineMode::Upstream &&
                !up->second.legacyDefault,
            "explicit upstream wins over the legacy default");
      const auto ext = report.engines.find("engine.ext");
      Check(ext != report.engines.end() &&
                ext->second.mode == ShipLua::EngineMode::Extended &&
                !ext->second.legacyDefault,
            "explicit extended resolves to extended");
      bool badRejected = false;
      for (const auto &[key, reason] : report.rejected)
        badRejected = badRejected || reason.find("invalid field 'engine'") != std::string::npos;
      Check(badRejected && report.engines.count("engine.bad") == 0,
            "invalid engine is rejected with a clear reason and never counts");
      Check(report.rejected.count("engine.broken") == 1 &&
                report.engines.count("engine.broken") == 0,
            "mod that fails to load does not count");
      Check(ShipLua::CountExtendedEngineMods(report) == 2,
            "legacy + extended count, upstream does not");
    }
  }

  const auto upstreamOnly = root / "engine-upstream-only";
  WriteDirectoryMod(upstreamOnly, "up", Manifest("engine.only_up", "engine = \"upstream\"\n"));
  {
    auto host = MakeHost();
    auto result = host.LoadModsFromRoot(upstreamOnly, root / "cache-engine-up");
    Check(result.isOk() && result.value->loadedIds.size() == 1 &&
              ShipLua::CountExtendedEngineMods(*result.value) == 0,
          "a mod with engine = upstream keeps the upstream engine");
  }

  const auto empty = root / "engine-empty";
  std::filesystem::create_directories(empty);
  {
    auto host = MakeHost();
    auto result = host.LoadModsFromRoot(empty, root / "cache-engine-empty");
    Check(result.isOk() && result.value->loadedIds.empty() &&
              ShipLua::CountExtendedEngineMods(*result.value) == 0,
          "no mods keeps the upstream engine");
  }
}

} // namespace

int main() {
  const auto root =
      std::filesystem::temp_directory_path() / "shiplua-mod-root-loader-tests";
  std::error_code ignored;
  std::filesystem::remove_all(root, ignored);
  std::filesystem::create_directories(root);

  TestDeterministicDependencies(root);
  TestCompatibilityAndFailureIsolation(root);
  TestPackageOwnership(root);
  TestVLink4DualGameRequirement(root);
  TestLoadedDirectories(root);
  TestInvalidRoot(root);
  TestEngineGate(root);

  std::filesystem::remove_all(root, ignored);
  if (failures != 0) {
    std::cerr << failures << " test(s) failed\n";
    return 1;
  }
  std::cout << "all mod root loader tests passed\n";
  return 0;
}
