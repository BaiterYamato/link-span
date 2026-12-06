#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "shiplua/generated/ApiBindings.h"
#include "shiplua/manifest/ManifestParser.h"
#include "shiplua/manifest/PackageExtractor.h"
#include "shiplua/manifest/PackageFormat.h"
#include "shiplua/manifest/SemVersion.h"

namespace {

class TempDirectory {
  public:
    explicit TempDirectory(std::filesystem::path path) : mPath(std::move(path)) {}
    ~TempDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(mPath, ignored);
    }
    const std::filesystem::path& Path() const { return mPath; }

  private:
    std::filesystem::path mPath;
};

std::string MensagemParaAutor(ShipLua::ErrorCode code, const std::string& detalhe) {
    const auto missing = detalhe.find("missing required field");
    if (missing != std::string::npos) {
        const auto fields = detalhe.find('\'', missing);
        return "missing required field" +
               (fields == std::string::npos ? std::string{} : ": " + detalhe.substr(fields));
    }
    // SDK v1 D1: a chave engine leva o motivo, para o autor ver os valores aceitos.
    const auto invalidEngine = detalhe.find("invalid field 'engine'");
    if (invalidEngine != std::string::npos) {
        return detalhe.substr(invalidEngine);
    }
    const auto invalidField = detalhe.find("invalid field '");
    if (invalidField != std::string::npos) {
        const auto begin = invalidField + 15;
        const auto end = detalhe.find('\'', begin);
        return "invalid field '" + detalhe.substr(begin, end - begin) + "'";
    }
    const auto dependency = detalhe.find("invalid dependency range for '");
    if (dependency != std::string::npos) {
        const auto begin = dependency + 30;
        const auto end = detalhe.find('\'', begin);
        return "invalid range for dependency '" + detalhe.substr(begin, end - begin) + "'";
    }
    if (detalhe.find("TOML parse error") != std::string::npos) {
        const auto line = detalhe.find("line ");
        const auto column = detalhe.find("column ");
        if (line != std::string::npos && column != std::string::npos) {
            const auto lineEnd = detalhe.find(',', line);
            const auto columnEnd = detalhe.find(':', column);
            return "TOML syntax error at line " +
                   detalhe.substr(line + 5, lineEnd - line - 5) + ", column " +
                   detalhe.substr(column + 7, columnEnd - column - 7);
        }
        return "TOML syntax error";
    }
    if (detalhe == "path does not exist") {
        return "path does not exist";
    }
    if (detalhe == "path is a symbolic link") {
        return "path is a symbolic link";
    }
    if (detalhe == "path is unreadable") {
        return "path is unreadable";
    }
    switch (code) {
        case ShipLua::ErrorCode::PermissionDenied:
            return "the package contains an unsafe or forbidden path";
        case ShipLua::ErrorCode::ResourceLimit:
            return "the package exceeds the safety limits";
        case ShipLua::ErrorCode::HostFailure:
            return "system failure while reading or preparing the package";
        default:
            return "invalid structure or content";
    }
}

ShipLua::Result<ShipLua::Manifest> ValidarEntrada(const std::filesystem::path& entrada) {
    std::error_code error;
    const auto status = std::filesystem::symlink_status(entrada, error);
    if (status.type() == std::filesystem::file_type::not_found ||
        error == std::errc::no_such_file_or_directory) {
        return ShipLua::Result<ShipLua::Manifest>::err(
            ShipLua::ErrorCode::InvalidArgument, "path does not exist");
    }
    if (std::filesystem::is_symlink(status)) {
        return ShipLua::Result<ShipLua::Manifest>::err(
            ShipLua::ErrorCode::PermissionDenied, "path is a symbolic link");
    }
    if (error) {
        return ShipLua::Result<ShipLua::Manifest>::err(
            ShipLua::ErrorCode::HostFailure, "path is unreadable");
    }
    if (std::filesystem::is_directory(status)) {
        return ShipLua::ParseManifestFile((entrada / "manifest.toml").string());
    }
    if (!std::filesystem::is_regular_file(status)) {
        return ShipLua::Result<ShipLua::Manifest>::err(
            ShipLua::ErrorCode::InvalidArgument, "path is neither a regular file nor a folder");
    }
    if (!ShipLua::HasModPackageExtension(entrada)) {
        return ShipLua::ParseManifestFile(entrada.string());
    }
    if (!ShipLua::HasModPackageManifest(entrada)) {
        return ShipLua::Result<ShipLua::Manifest>::err(
            ShipLua::ErrorCode::InvalidArgument, "invalid ZIP or no regular manifest.toml at its root");
    }

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    TempDirectory temp(std::filesystem::temp_directory_path() /
                       ("shiplua-validator-" + std::to_string(stamp)));
    const auto extracted = temp.Path() / "conteudo";
    auto extraction = ShipLua::ExtractShipmod(entrada, extracted);
    if (!extraction.isOk()) {
        return ShipLua::Result<ShipLua::Manifest>::err(extraction.code, extraction.message);
    }
    return ShipLua::ParseManifestFile((extracted / "manifest.toml").string());
}

// SDK v1 D42: o mesmo teste do ModHost (api do manifesto x kApiVersion do host). Sem ele o validador
// aceitava mods que o jogo recusa (D39: host 0.5.0 x mods >=1.0.0 <2.0.0).
std::string ApiIncompativel(const ShipLua::Manifest& manifest, const ShipLua::SemVersion& hostApi,
                            const std::string& hostApiTexto) {
    const auto range = ShipLua::VersionRange::Parse(manifest.apiRange);
    if (!range.isOk()) {
        return "invalid field 'api': '" + manifest.apiRange + "' is not a version range";
    }
    if (!range.value->Contains(hostApi)) {
        return "mod API range '" + manifest.apiRange + "' does not include host API " + hostApiTexto;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    std::string hostApiTexto(ShipLua::Generated::kApiVersion);
    std::vector<std::filesystem::path> entradas;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--host-api") {
            if (i + 1 >= argc) {
                std::cerr << "Usage: --host-api needs a version (x.y.z)\n";
                return 2;
            }
            hostApiTexto = argv[++i];
            continue;
        }
        entradas.emplace_back(arg);
    }
    if (entradas.empty()) {
        std::cerr << "Usage: shiplua_manifest_validator [--host-api x.y.z] "
                     "<manifest|folder|package.zip|package.shipmod> [...]\n"
                     "  --host-api: host ShipLua API to check 'api' against (default: this build, "
                  << ShipLua::Generated::kApiVersion << ")\n";
        return 2;
    }
    const auto hostApi = ShipLua::SemVersion::Parse(hostApiTexto);
    if (!hostApi.isOk()) {
        std::cerr << "Usage: --host-api '" << hostApiTexto << "' is not a version (x.y.z)\n";
        return 2;
    }

    bool todosValidos = true;
    for (const auto& entrada : entradas) {
        auto resultado = ValidarEntrada(entrada);
        if (resultado.isOk()) {
            const auto api = ApiIncompativel(*resultado.value, *hostApi.value, hostApiTexto);
            if (!api.empty()) {
                todosValidos = false;
                std::cerr << "Invalid: " << entrada.string() << " — " << api << '\n';
                continue;
            }
            const auto engine = ShipLua::ResolveEngineMode(*resultado.value);
            std::cout << "Valid: " << entrada.string() << " — id=" << resultado.value->id
                      << ", version=" << resultado.value->version << ", engine="
                      << (engine.mode == ShipLua::EngineMode::Extended ? "extended" : "upstream") << '\n';
            for (const auto& aviso : resultado.value->warnings) {
                std::cout << "Warning: " << entrada.string() << " — " << aviso << '\n';
            }
            if (engine.legacyDefault) {
                std::cout << "Warning: " << entrada.string()
                          << " — no 'engine' key and api below 1.0: the host turns on the extended engine "
                             "for compatibility; declare engine = \"upstream\" or \"extended\"\n";
            }
        } else {
            todosValidos = false;
            std::cerr << "Invalid: " << entrada.string() << " — "
                      << MensagemParaAutor(resultado.code, resultado.message) << '\n';
        }
    }
    return todosValidos ? 0 : 1;
}
