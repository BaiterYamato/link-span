#!/usr/bin/env python3
"""Link-Span mod development CLI — scaffold, validation, tests and diagnostics.

Subcommands (plan-sdk.md §16, release v0.1.0-alpha.1 §29):

- ``new``      — creates a mod scaffold (manifest.toml, main.lua, README.md, tests/).
- ``validate`` — validates manifests (directory, manifest.toml or .zip/.shipmod package).
- ``test``     — runs the mod tests on the mock runtime via shiplua_mod_test_runner.
- ``doctor``   — diagnoses the development environment and repository health;
  with paths, checks ABI, exports and imports of native mods.

Exit codes: 0 = success; 1 = failure (invalid/tests failed/checks failed);
2 = invalid usage; 3 = required tool missing.
"""

from __future__ import annotations

import argparse
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python < 3.11: fallback de validação indisponível
    tomllib = None  # type: ignore[assignment]

REPO_ROOT = Path(__file__).resolve().parents[1]

EXIT_OK = 0
EXIT_FAILURE = 1
EXIT_USAGE = 2
EXIT_MISSING_TOOL = 3

SEMVER = re.compile(
    r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)"
    r"(-[0-9A-Za-z.-]+)?(\+[0-9A-Za-z.-]+)?$"
)
SLUG = re.compile(r"^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$")
GAMES = {"oot", "mm"}
MANIFEST_REQUIRED_FIELDS = ("id", "name", "version", "api", "entrypoint")
# SDK v1 (D1/D17/D18): engine is a top-level key with one of these values.
ENGINE_VALUES = ("upstream", "extended")
VERSION_MAJOR = re.compile(r"^v?(\d+)")


def api_requires_v1(api: object) -> bool:
    """Mirrors the core's VersionRange::RequiresAtLeast("1.0.0-0") (SDK v1 D17).

    True when a ``=``, ``>`` or ``>=`` comparator names a version with major >= 1;
    ``>=1.0.0-alpha.N`` therefore counts as 1.0, like the core after NEI-PIN2.
    """
    if not isinstance(api, str):
        return False
    for token in api.split():
        if token.startswith(("<", "<=")):
            continue
        version = token.lstrip(">=")
        match = VERSION_MAJOR.match(version)
        if match and int(match.group(1)) >= 1:
            return True
    return False


def nested_engine_table(data: dict, path: str = "") -> str:
    """Dotted name of the first table below the top level, at any depth (arrays of
    tables and inline tables included), that holds an ``engine`` key; "" if none.

    Same walk as the core's ``FindNestedEngine`` (ManifestParser.cpp, SDK v1 D17/D22 N1):
    keys in sorted order, a table before its subtables.
    """
    for key in sorted(data):
        value = data[key]
        name = f"{path}.{key}" if path else key
        for table in value if isinstance(value, list) else [value]:
            if not isinstance(table, dict):
                continue
            if "engine" in table:
                return name
            found = nested_engine_table(table, name)
            if found:
                return found
    return ""


def check_engine(data: dict) -> list[tuple[str, str, str]]:
    """Checks the SDK v1 engine key: its value and that it is a top-level key.

    In TOML a key written after a ``[table]`` header belongs to that table, so an
    ``engine`` placed there would be ignored and the mod would silently get the
    default engine. That is refused (D17), as is any value other than the two
    documented ones (D1).
    """
    checks: list[tuple[str, str, str]] = []
    section = nested_engine_table(data)
    if section:
        checks.append(("falha", "Engine",
                       f"'engine' is inside [{section}]; move engine = \"...\" above the first [table] "
                       "header so it is a top-level key"))
    if "engine" in data:
        engine = data["engine"]
        if not isinstance(engine, str) or engine not in ENGINE_VALUES:
            checks.append(("falha", "Engine", "invalid field 'engine': must be \"upstream\" or \"extended\""))
        else:
            checks.append(("ok", "Engine", f"engine = \"{engine}\""))
    elif api_requires_v1(data.get("api")):
        checks.append(("ok", "Engine", "no engine key; api requires 1.0, so the mod resolves to \"upstream\""))
    else:
        checks.append(("aviso", "Engine",
                       "legacy api without engine: the host resolves it to \"extended\"; declare "
                       "engine = \"upstream\" unless the mod needs the extended engine"))
    return checks

# ---------------------------------------------------------------------------
# Descoberta de ferramentas compiladas do repositório
# ---------------------------------------------------------------------------


def find_repo_tool(executable: str, env_var: str) -> Path | None:
    """Localiza um executável produzido pelo build do repositório.

    Ordem de busca: variável de ambiente explícita, diretórios ``build*`` na
    raiz do repositório (raiz e um nível, cobrindo geradores single-config e
    multi-config) e, por fim, o PATH do sistema.
    """
    override = os.environ.get(env_var)
    if override:
        candidate = Path(override)
        return candidate if candidate.is_file() else None

    names = (executable, executable + ".exe")
    for build_dir in sorted(REPO_ROOT.glob("build*")):
        if not build_dir.is_dir():
            continue
        for name in names:
            for candidate in (build_dir / name, *build_dir.glob(f"*/{name}")):
                if candidate.is_file():
                    return candidate

    on_path = shutil.which(executable)
    return Path(on_path) if on_path else None


# ---------------------------------------------------------------------------
# shipmod new
# ---------------------------------------------------------------------------

MANIFEST_TEMPLATE = """\
id = {mod_id}
name = {display_name}
version = "0.1.0"
api = ">=0.1 <0.6"
entrypoint = "main.lua"
description = {description}
authors = [{author}]
games = ["oot", "mm"]
"""

MAIN_LUA_TEMPLATE = """\
local ship = require("ship")

ship.events.on("game.ready", function()
    ship.log.info({mod_id} .. " loaded in " .. ship.game.id())
end)
"""

README_TEMPLATE = """\
# {display_name}

{description}

## Validate

```powershell
python tools/shipmod.py validate mods/{name}
```

## Test (no game needed, using the mock runtime)

```powershell
python tools/shipmod.py test mods/{name}
```

The test in `tests/` uses the `describe`/`it`/`assert` DSL of
`shiplua_mod_test_runner` and runs without the game or a ROM.
"""

TEST_LUA_TEMPLATE = """\
-- Test generated by `shipmod new`: runs in the mock runtime, without the game or a ROM.
-- The runner executes the entrypoint and emits game.ready before this file.
local ship = require("ship")

describe("{mod_id}", function()
    it("logs the load on game.ready", function()
        local found = false
        for _, entry in ipairs(mock.log.entries()) do
            if string.find(entry.message, "{mod_id} loaded", 1, true) ~= nil then
                found = true
                break
            end
        end
        assert.is_true(found, "expected the mod's load message in the log")
    end)
end)
"""


def _git_author() -> str | None:
    try:
        result = subprocess.run(
            ["git", "config", "user.name"],
            capture_output=True,
            text=True,
            timeout=10,
        )
    except OSError:
        return None
    name = result.stdout.strip()
    return name or None


def cmd_new(args: argparse.Namespace) -> int:
    name: str = args.nome
    if not SLUG.fullmatch(name):
        print(
            f"Error: invalid mod name '{name}': use lowercase letters, "
            "digits and hyphens (e.g. kafei-puppet).",
            file=sys.stderr,
        )
        return EXIT_USAGE

    target = Path(args.dir) / name
    if target.exists() and any(target.iterdir()):
        print(f"Error: the folder {target} already exists and is not empty.", file=sys.stderr)
        return EXIT_FAILURE

    mod_id = args.id or "community." + name.replace("-", "_")
    display_name = name.replace("-", " ").title()
    description = args.desc or f"{display_name} mod generated by shipmod new."
    author = args.autor or _git_author() or "unknown"
    test_slug = name.replace("-", "_")

    files = {
        target / "manifest.toml": MANIFEST_TEMPLATE.format(
            mod_id=json.dumps(mod_id, ensure_ascii=False),
            display_name=json.dumps(display_name, ensure_ascii=False),
            description=json.dumps(description, ensure_ascii=False),
            author=json.dumps(author, ensure_ascii=False),
        ),
        target / "main.lua": MAIN_LUA_TEMPLATE.format(
            mod_id=json.dumps(mod_id, ensure_ascii=False)
        ),
        target / "README.md": README_TEMPLATE.format(
            display_name=display_name, description=description, name=name
        ),
        target / "tests" / f"{test_slug}_test.lua": TEST_LUA_TEMPLATE.format(mod_id=mod_id),
    }
    for path, content in files.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
        print(f"Created: {path}")

    print()
    print(f"Mod '{name}' created in {target} (id={mod_id}).")
    print("Next steps:")
    print(f"  python tools/shipmod.py validate {target}")
    print(f"  python tools/shipmod.py test {target}")
    return EXIT_OK


# ---------------------------------------------------------------------------
# shipmod validate
# ---------------------------------------------------------------------------


def _validate_manifest_data(data: object, origem: str) -> list[str]:
    """Basic structural manifest check (fallback without the C++ validator)."""
    errors: list[str] = []
    if not isinstance(data, dict):
        return [f"{origem}: the root document must be a TOML table"]
    for field in MANIFEST_REQUIRED_FIELDS:
        value = data.get(field)
        if not isinstance(value, str) or not value.strip():
            errors.append(f"{origem}: required field '{field}' is missing or invalid")
    version = data.get("version")
    if isinstance(version, str) and version and not SEMVER.fullmatch(version):
        errors.append(f"{origem}: field 'version' is not SemVer ({version!r})")
    games = data.get("games")
    if games is not None:
        if not isinstance(games, list) or any(g not in GAMES for g in games):
            errors.append(f"{origem}: field 'games' must list only 'oot' and/or 'mm'")
    errors.extend(f"{origem}: {detail}" for status, _, detail in check_engine(data) if status == "falha")
    return errors


def _validate_basic(path: Path) -> tuple[bool, str]:
    """Validates a manifest, folder or package without the canonical validator."""
    if tomllib is None:
        return False, "the validation fallback requires Python 3.11+ (tomllib)"

    origem = str(path)
    if path.is_dir():
        manifest = path / "manifest.toml"
        if not manifest.is_file():
            return False, f"{origem}: folder without manifest.toml"
        raw = manifest.read_bytes()
    elif path.is_file() and path.suffix.lower() in (".zip", ".shipmod"):
        try:
            with zipfile.ZipFile(path) as archive:
                raw = archive.read("manifest.toml")
        except (OSError, KeyError, zipfile.BadZipFile) as exc:
            return False, f"{origem}: invalid package or no manifest.toml ({exc})"
    elif path.is_file():
        raw = path.read_bytes()
    else:
        return False, f"{origem}: path is missing or unreadable"

    try:
        data = tomllib.loads(raw.decode("utf-8"))
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as exc:
        return False, f"{origem}: TOML syntax error ({exc})"

    errors = _validate_manifest_data(data, origem)
    if errors:
        return False, "; ".join(errors)
    assert isinstance(data, dict)
    return True, f"id={data['id']}, version={data['version']}"


def _run_delegated(command: list[str]) -> int:
    """Runs a delegated tool and diagnoses executable load failures."""
    try:
        result = subprocess.run(command)
    except OSError as exc:
        print(f"Error running {Path(command[0]).name}: {exc}", file=sys.stderr)
        return EXIT_MISSING_TOOL
    if result.returncode not in (EXIT_OK, EXIT_FAILURE, EXIT_USAGE):
        print(
            f"Warning: {Path(command[0]).name} exited with code {result.returncode}; "
            "check that the toolchain runtime (e.g. the MinGW DLLs) is on PATH.",
            file=sys.stderr,
        )
    return result.returncode


def cmd_validate(args: argparse.Namespace) -> int:
    paths: list[str] = args.caminhos
    validator = find_repo_tool("shiplua_manifest_validator", "SHIPLUA_MANIFEST_VALIDATOR")
    if validator is not None:
        return _run_delegated([str(validator), *paths])

    print(
        "Warning: shiplua_manifest_validator not found; using the basic "
        "structural check.",
        file=sys.stderr,
    )
    print(
        "For canonical validation, build it: "
        "cmake --build build --target shiplua_manifest_validator",
        file=sys.stderr,
    )
    if tomllib is None:
        print("Error: the validation fallback requires Python 3.11+ (tomllib).", file=sys.stderr)
        return EXIT_MISSING_TOOL

    all_valid = True
    for raw_path in paths:
        ok, message = _validate_basic(Path(raw_path))
        if ok:
            print(f"Valid (basic check): {raw_path} — {message}")
        else:
            all_valid = False
            print(f"Invalid: {message}", file=sys.stderr)
    return EXIT_OK if all_valid else EXIT_FAILURE


# ---------------------------------------------------------------------------
# shipmod test
# ---------------------------------------------------------------------------


def cmd_test(args: argparse.Namespace) -> int:
    runner = find_repo_tool("shiplua_mod_test_runner", "SHIPLUA_MOD_TEST_RUNNER")
    if runner is None:
        print("Error: shiplua_mod_test_runner not found.", file=sys.stderr)
        print(
            "The mod test runner (mock runtime) is built from the Link-Span "
            "repository and must be compiled before use.",
            file=sys.stderr,
        )
        print("Build the runner with:", file=sys.stderr)
        print("  cmake --build build --target shiplua_mod_test_runner", file=sys.stderr)
        print(
            "Or point to an existing executable with the "
            "SHIPLUA_MOD_TEST_RUNNER environment variable.",
            file=sys.stderr,
        )
        return EXIT_MISSING_TOOL

    command = [str(runner), args.caminho]
    if args.game:
        command += ["--game", args.game]
    for capability in args.capability:
        command += ["--capability", capability]
    return _run_delegated(command)


# ---------------------------------------------------------------------------
# shipmod doctor
# ---------------------------------------------------------------------------

STATUS_ICONS = {"ok": "[ok]  ", "aviso": "[warn]", "falha": "[fail]"}


def _run_first_line(command: list[str]) -> str | None:
    try:
        result = subprocess.run(
            command, capture_output=True, text=True, timeout=30
        )
    except (OSError, subprocess.TimeoutExpired):
        return None
    if result.returncode != 0:
        return None
    lines = result.stdout.strip().splitlines()
    return lines[0] if lines else None


def _parse_version(text: str) -> tuple[int, ...] | None:
    match = re.search(r"(\d+(?:\.\d+)+)", text)
    if not match:
        return None
    return tuple(int(part) for part in match.group(1).split("."))


def _check_python() -> tuple[str, str, str]:
    version = platform.python_version()
    parsed = _parse_version(version) or ()
    if parsed >= (3, 11):
        return "ok", "Python", f"{version} (tomllib available for the validation fallback)"
    if parsed >= (3, 10):
        return (
            "aviso",
            "Python",
            f"{version}: the CLI works, but the validation fallback requires 3.11+",
        )
    return "falha", "Python", f"{version}: the CLI requires Python 3.10+"


def _check_git() -> tuple[str, str, str]:
    line = _run_first_line(["git", "--version"])
    if line is None:
        return "falha", "git", "not found on PATH"
    return "ok", "git", line


def _check_cmake() -> tuple[str, str, str]:
    line = _run_first_line(["cmake", "--version"])
    if line is None:
        return "falha", "CMake", "not found on PATH (>= 3.20 required)"
    parsed = _parse_version(line)
    if parsed is not None and parsed < (3, 20):
        return "falha", "CMake", f"{line}: the project requires >= 3.20"
    return "ok", "CMake", line


def _check_ninja() -> tuple[str, str, str]:
    line = _run_first_line(["ninja", "--version"])
    if line is None:
        return "aviso", "Ninja", "not found (recommended; alternative: the Visual Studio generator)"
    return "ok", "Ninja", f"version {line}"


def _check_compiler() -> tuple[str, str, str]:
    gpp = _run_first_line(["g++", "--version"])
    if gpp is not None:
        return "ok", "C++ compiler", gpp
    cl = _run_first_line(["cl"])
    if cl is not None:
        return "ok", "C++ compiler", cl
    return "aviso", "C++ compiler", "no g++/cl found on PATH"


def _check_repo_python_tools() -> tuple[str, str, str]:
    expected = [
        "generate_api_docs.py",
        "generate_cpp_api.py",
        "generate_api_contracts.py",
        "validate_api_schemas.py",
    ]
    missing = [name for name in expected if not (REPO_ROOT / "tools" / name).is_file()]
    if missing:
        return "falha", "Repository Python tools", "missing: " + ", ".join(missing)
    return "ok", "Repository Python tools", ", ".join(expected)


def _check_cpp_tool(executable: str, env_var: str, ausente: str) -> tuple[str, str, str]:
    found = find_repo_tool(executable, env_var)
    if found is not None:
        return "ok", executable, str(found)
    return "aviso", executable, ausente


def _run_repo_script(script: str, *extra: str) -> tuple[bool, str]:
    try:
        result = subprocess.run(
            [sys.executable, str(REPO_ROOT / "tools" / script), *extra],
            capture_output=True,
            text=True,
            cwd=REPO_ROOT,
            timeout=120,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return False, f"failed to run {script}: {exc}"
    if result.returncode == 0:
        return True, ""
    detail = (result.stderr or result.stdout).strip().splitlines()
    return False, detail[0] if detail else f"{script} exited with code {result.returncode}"


def _check_schemas() -> tuple[str, str, str]:
    ok, detail = _run_repo_script("validate_api_schemas.py")
    if ok:
        return "ok", "API schemas", "schema/*.yml valid"
    return "falha", "API schemas", detail


def _check_codegen() -> tuple[str, str, str]:
    problems: list[str] = []
    for script in (
        "generate_cpp_api.py",
        "generate_api_docs.py",
        "generate_api_contracts.py",
    ):
        ok, detail = _run_repo_script(script, "--check")
        if not ok:
            problems.append(f"{script}: {detail}")
    if problems:
        return "falha", "Codegen drift", "; ".join(problems)
    return "ok", "Codegen drift", "generated/ in sync with schema/"


def _check_examples() -> tuple[str, str, str]:
    examples_dir = REPO_ROOT / "tests" / "fixtures" / "mods"
    manifests = sorted(
        path.parent for path in examples_dir.glob("*/manifest.toml")
    )
    if not manifests:
        return "aviso", "Mod fixtures", "no fixture found in tests/fixtures/mods/"

    validator = find_repo_tool("shiplua_manifest_validator", "SHIPLUA_MANIFEST_VALIDATOR")
    if validator is not None:
        invalid: list[str] = []
        for mod_dir in manifests:
            try:
                result = subprocess.run(
                    [str(validator), str(mod_dir)], capture_output=True, text=True
                )
            except OSError:
                result = None
            if result is None or result.returncode not in (0, 1):
                return (
                    "aviso",
                    "Mod fixtures",
                    "validator found but it does not run (is the toolchain runtime, "
                    "e.g. the MinGW DLLs, on PATH?)",
                )
            if result.returncode != 0:
                invalid.append(mod_dir.name)
        if invalid:
            return "falha", "Mod fixtures", "invalid: " + ", ".join(invalid)
        return "ok", "Mod fixtures", f"{len(manifests)} valid fixture(s) (canonical validator)"

    if tomllib is None:
        return "aviso", "Mod fixtures", "no compiled validator and no Python 3.11+ for the fallback"
    invalid = [mod_dir.name for mod_dir in manifests if not _validate_basic(mod_dir)[0]]
    if invalid:
        return "falha", "Mod fixtures", "invalid (basic check): " + ", ".join(invalid)
    return "ok", "Mod fixtures", f"{len(manifests)} valid fixture(s) (basic check)"


# --- validador de ABI e exports de mods nativos (COREEXT-009, plan §9.9) ---

NATIVE_ABI_VERSIONS = ("1.0", "1.1", "1.2", "1.3", "1.4")
NATIVE_QUERY_EXPORT = "ShipNative_Query"
PE_MACHINE_AMD64 = 0x8664
PE_FILE_DLL = 0x2000
DEBUG_CRT_IMPORTS = {"msvcp140d.dll", "vcruntime140d.dll", "vcruntime140_1d.dll", "ucrtbased.dll"}
SHA256_HEX = re.compile(r"^[0-9a-fA-F]{64}$")


def _host_abi_minor() -> int | None:
    """Minor da ABI declarada no cabeçalho do repositório (o que os hosts deste core aceitam)."""
    header = REPO_ROOT / "include" / "shiplua" / "native" / "ship_native_abi.h"
    try:
        match = re.search(r"#define\s+SHIP_NATIVE_ABI_MINOR\s+(\d+)u?", header.read_text(encoding="utf-8"))
    except OSError:
        return None
    return int(match.group(1)) if match else None


def read_pe(data: bytes) -> dict[str, object]:
    """Lê machine, flag de DLL, nomes exportados e DLLs importadas de um PE (PE32/PE32+).

    Lança ValueError quando o arquivo não é PE ou tem diretórios fora do arquivo.
    """
    def u16(offset: int) -> int:
        if offset + 2 > len(data):
            raise ValueError("PE truncado")
        return int.from_bytes(data[offset:offset + 2], "little")

    def u32(offset: int) -> int:
        if offset + 4 > len(data):
            raise ValueError("PE truncado")
        return int.from_bytes(data[offset:offset + 4], "little")

    if data[:2] != b"MZ":
        raise ValueError("no MZ header")
    pe = u32(0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("no PE signature")
    machine = u16(pe + 4)
    section_count = u16(pe + 6)
    optional_size = u16(pe + 20)
    characteristics = u16(pe + 22)
    optional = pe + 24
    magic = u16(optional)
    if magic == 0x20B:
        dir_count, dirs = u32(optional + 108), optional + 112
    elif magic == 0x10B:
        dir_count, dirs = u32(optional + 92), optional + 96
    else:
        raise ValueError(f"optional header desconhecido (0x{magic:x})")
    sections = []
    table = optional + optional_size
    for index in range(section_count):
        entry = table + index * 40
        sections.append((u32(entry + 12), max(u32(entry + 8), u32(entry + 16)), u32(entry + 20)))

    def offset_of(rva: int) -> int:
        for virtual, size, raw in sections:
            if virtual <= rva < virtual + size:
                return raw + (rva - virtual)
        raise ValueError(f"RVA 0x{rva:x} outside the sections")

    def c_string(rva: int) -> str:
        start = offset_of(rva)
        end = data.find(b"\0", start)
        if end < 0:
            raise ValueError("unterminated string")
        return data[start:end].decode("ascii", errors="replace")

    exports: list[str] = []
    if dir_count > 0 and u32(dirs) != 0:
        directory = offset_of(u32(dirs))
        names = offset_of(u32(directory + 32)) if u32(directory + 24) else 0
        exports = [c_string(u32(names + 4 * i)) for i in range(u32(directory + 24))]
    imports: list[str] = []
    if dir_count > 1 and u32(dirs + 8) != 0:
        descriptor = offset_of(u32(dirs + 8))
        while u32(descriptor + 12) != 0 and len(imports) < 4096:
            imports.append(c_string(u32(descriptor + 12)))
            descriptor += 20
    return {
        "machine": machine,
        "dll": bool(characteristics & PE_FILE_DLL),
        "exports": exports,
        "imports": imports,
    }


def _open_mod(path: Path) -> tuple[dict | None, object, str]:
    """Abre diretório/pacote e devolve (manifesto, leitor de arquivo relativo, erro)."""
    if path.is_dir():
        def read_dir(relative: str) -> bytes | None:
            candidate = path / relative
            return candidate.read_bytes() if candidate.is_file() else None
        reader = read_dir
    elif path.is_file() and path.suffix.lower() in (".zip", ".shipmod"):
        try:
            with zipfile.ZipFile(path) as archive:
                entries = {
                    info.filename.replace("\\", "/"): archive.read(info)
                    for info in archive.infolist() if not info.is_dir()
                }
        except (OSError, zipfile.BadZipFile) as exc:
            return None, None, f"invalid package ({exc})"
        reader = entries.get
    else:
        return None, None, "expected a directory, .zip or .shipmod"
    raw = reader("manifest.toml")
    if raw is None:
        return None, None, "no manifest.toml at the root"
    if tomllib is None:
        return None, None, "reading the manifest requires Python 3.11+ (tomllib)"
    try:
        data = tomllib.loads(raw.decode("utf-8"))
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as exc:
        return None, None, f"TOML syntax error ({exc})"
    return data, reader, ""


def _safe_relative(value: str) -> bool:
    normalized = value.replace("\\", "/")
    return bool(normalized) and not normalized.startswith("/") and ":" not in normalized and \
        ".." not in normalized.split("/")


def check_native_mod(path: Path, host_sha256: str | None = None) -> list[tuple[str, str, str]]:
    """Checks de ABI, exports e imports de um mod nativo (diretório, .zip ou .shipmod)."""
    data, reader, error = _open_mod(path)
    if data is None:
        return [("falha", "Manifest", error)]
    mod_id = data.get("id", "?")
    checks: list[tuple[str, str, str]] = check_engine(data)
    provider = data.get("provider")
    if provider is None:
        return checks + [("ok", "Provider", f"{mod_id}: no [provider] (Lua mod, nothing to check)")]
    if not isinstance(provider, dict):
        return checks + [("falha", "Provider", "[provider] must be a table")]

    kind = data.get("kind", "mod")
    phase = data.get("load_phase", "runtime")
    abi = provider.get("abi_version")
    if abi not in NATIVE_ABI_VERSIONS:
        checks.append(("falha", "ABI", f"abi_version {abi!r} not in {', '.join(NATIVE_ABI_VERSIONS)}"))
    else:
        host_minor = _host_abi_minor()
        minor = int(abi.split(".")[1])
        if host_minor is not None and minor > host_minor:
            checks.append(("falha", "ABI", f"{abi} requires a host with ABI 1.{minor}; this core supports up to 1.{host_minor}"))
        else:
            checks.append(("ok", "ABI", f"{abi} (core accepts up to 1.{host_minor if host_minor is not None else '?'})"))
    if kind == "core_extension":
        if phase != "pre_game":
            checks.append(("falha", "Kind", "core_extension requires load_phase = \"pre_game\""))
        elif abi in ("1.0",):
            checks.append(("falha", "Kind", "core_extension requires ABI 1.1 or later"))
        else:
            checks.append(("ok", "Kind", "core_extension, pre_game"))
    elif phase == "pre_game":
        checks.append(("falha", "Kind", "load_phase = \"pre_game\" is reserved for core_extension"))
    fingerprints = provider.get("host_fingerprints")
    layout = provider.get("host_layout_id")
    if fingerprints is not None:
        valid = isinstance(fingerprints, list) and 0 < len(fingerprints) <= 32 and \
            all(isinstance(item, str) and SHA256_HEX.match(item) for item in fingerprints)
        if not valid:
            checks.append(("falha", "Fingerprints", "host_fingerprints needs 1-32 hex SHA-256 values"))
        elif kind != "core_extension" or abi not in ("1.3", "1.4"):
            checks.append(("falha", "Fingerprints", "host_fingerprints requires a core_extension with ABI 1.3 or 1.4"))
        elif host_sha256 is not None:
            listed = host_sha256.lower() in (item.lower() for item in fingerprints)
            checks.append(("ok" if listed else "aviso", "Fingerprints",
                           "host listed" if listed else "host not listed: escape hatch stays UNSUPPORTED"))
        else:
            checks.append(("ok", "Fingerprints", f"{len(fingerprints)} host(s); use --host to check"))
        if valid:
            # SDK v1 D13/D7: internal escape hatch, deprecated for published mods.
            checks.append(("aviso", "Deprecated",
                           "provider.host_fingerprints is deprecated: the package only works on one soh.exe build; "
                           "use internal_access + host_layout_id (+ patch_pins for patches)"))
    elif abi == "1.3" and kind == "core_extension":
        checks.append(("aviso", "Fingerprints", "ABI 1.3 without host_fingerprints: resolve/detour stay UNSUPPORTED"))
    if layout is not None:
        if not isinstance(layout, str) or not SHA256_HEX.match(layout):
            checks.append(("falha", "Layout", "host_layout_id needs the 64-digit hex layout id"))
        elif abi != "1.4":
            # SDK v1 D15: any native provider with ABI 1.4 may declare it (mod or core_extension).
            checks.append(("falha", "Layout", "host_layout_id requires provider ABI 1.4"))
        else:
            checks.append(("ok", "Layout", "the loader disables the mod on a host with another layout id"))
    elif abi == "1.4" and kind == "core_extension" and fingerprints is None:
        checks.append(("aviso", "Layout",
                       "ABI 1.4 without host_layout_id or host_fingerprints: resolve/detour stay UNSUPPORTED"))
    # SDK v1 D13 (internal level): the NEI keys. Same rules as the core parser from NEI-PIN2.
    internal = provider.get("internal_access")
    pins = provider.get("patch_pins")
    pins_sha = provider.get("patch_pins_sha256")
    if internal is not None:
        if not isinstance(internal, str) or not internal:
            checks.append(("falha", "Internal", "internal_access must be a nonempty string"))
        elif kind != "core_extension" or phase != "pre_game" or abi != "1.4":
            checks.append(("falha", "Internal", "internal_access requires a pre_game core_extension with ABI 1.4"))
        elif layout is None:
            checks.append(("falha", "Internal", "internal_access requires host_layout_id"))
        else:
            checks.append(("ok", "Internal", f"internal_access = \"{internal}\" (internal level, no SemVer guarantee)"))
    if pins is not None or pins_sha is not None:
        if internal is None:
            checks.append(("falha", "Pins", "patch_pins requires internal_access"))
        elif pins is None or pins_sha is None:
            checks.append(("falha", "Pins", "patch_pins and patch_pins_sha256 go together"))
        elif not isinstance(pins_sha, str) or not SHA256_HEX.match(pins_sha):
            checks.append(("falha", "Pins", "patch_pins_sha256 needs a 64-digit hex SHA-256"))
        elif not isinstance(pins, str) or not _safe_relative(pins):
            checks.append(("falha", "Pins", "patch_pins must be a relative path inside the mod"))
        else:
            import hashlib
            content = reader(pins.replace("\\", "/"))
            if content is None:
                checks.append(("falha", "Pins", f"{pins} does not exist in the mod"))
            elif hashlib.sha256(content).hexdigest() != pins_sha.lower():
                checks.append(("falha", "Pins", f"{pins} does not match patch_pins_sha256"))
            else:
                checks.append(("ok", "Pins", f"{pins} matches patch_pins_sha256"))

    library = provider.get("win64")
    if not isinstance(library, str) or not library:
        checks.append(("aviso", "win64 library", "missing: the mod does not load on Windows"))
        return checks
    if not _safe_relative(library):
        checks.append(("falha", "win64 library", f"{library!r} must be relative and inside the mod"))
        return checks
    binary = reader(library.replace("\\", "/"))
    if binary is None:
        checks.append(("falha", "win64 library", f"{library} does not exist in the mod"))
        return checks
    try:
        pe = read_pe(binary)
    except ValueError as exc:
        checks.append(("falha", "win64 library", f"{library}: {exc}"))
        return checks
    if pe["machine"] != PE_MACHINE_AMD64 or not pe["dll"]:
        checks.append(("falha", "win64 library",
                       f"{library}: must be an x86-64 DLL (machine 0x{pe['machine']:x}, dll={pe['dll']})"))
    else:
        checks.append(("ok", "win64 library", f"{library}: x86-64 DLL, {len(binary)} bytes"))
    exports = pe["exports"]
    if NATIVE_QUERY_EXPORT in exports:
        checks.append(("ok", "Exports", f"{NATIVE_QUERY_EXPORT} ({len(exports)} export(s))"))
    else:
        checks.append(("falha", "Exports", f"{NATIVE_QUERY_EXPORT} not exported (extern \"C\" + SHIP_NATIVE_EXPORT)"))
    imports = [name.lower() for name in pe["imports"]]
    executables = [name for name in imports if name.endswith(".exe")]
    debug_crt = sorted(set(imports) & DEBUG_CRT_IMPORTS)
    linked_core = [name for name in imports if name.startswith(("lua", "shiplua"))]
    if executables:
        checks.append(("falha", "Imports", "links the executable (" + ", ".join(executables) +
                       "): use services and resolve_symbol, not imports"))
    elif linked_core:
        checks.append(("falha", "Imports", "links Lua/shiplua (" + ", ".join(linked_core) +
                       "): providers only use ship_native_abi.h"))
    elif debug_crt:
        checks.append(("aviso", "Imports", "debug CRT (" + ", ".join(debug_crt) +
                       "): not present on player machines; build in Release"))
    else:
        checks.append(("ok", "Imports", ", ".join(pe["imports"]) or "none"))
    for field in ("linux64", "macos"):
        other = provider.get(field)
        if isinstance(other, str) and other and (not _safe_relative(other) or reader(other.replace("\\", "/")) is None):
            checks.append(("aviso", f"{field} library", f"{other} missing from the mod"))
    return checks


def _print_checks(checks: list[tuple[str, str, str]]) -> tuple[int, int]:
    failures = warnings = 0
    for status, name, detail in checks:
        print(f"{STATUS_ICONS[status]} {name}: {detail}")
        failures += status == "falha"
        warnings += status == "aviso"
    return failures, warnings


def _doctor_mods(paths: list[str], host: str | None) -> int:
    host_sha256 = None
    if host:
        import hashlib
        try:
            host_sha256 = hashlib.sha256(Path(host).read_bytes()).hexdigest()
        except OSError as exc:
            print(f"Error: could not read the host {host} ({exc})", file=sys.stderr)
            return EXIT_USAGE
        print(f"Host: {host} (SHA-256 {host_sha256})")
    total_failures = 0
    for raw_path in paths:
        print(f"shipmod doctor — {raw_path}")
        failures, warnings = _print_checks(check_native_mod(Path(raw_path), host_sha256))
        print(f"Summary: {failures} failure(s), {warnings} warning(s)")
        print()
        total_failures += failures
    return EXIT_FAILURE if total_failures else EXIT_OK


def cmd_doctor(args: argparse.Namespace) -> int:
    if getattr(args, "caminhos", None):
        return _doctor_mods(args.caminhos, getattr(args, "host", None))
    checks = [
        _check_python(),
        _check_git(),
        _check_cmake(),
        _check_ninja(),
        _check_compiler(),
        _check_repo_python_tools(),
        _check_cpp_tool(
            "shiplua_manifest_validator",
            "SHIPLUA_MANIFEST_VALIDATOR",
            "not built: cmake --build build --target shiplua_manifest_validator",
        ),
        _check_cpp_tool(
            "shiplua_mod_test_runner",
            "SHIPLUA_MOD_TEST_RUNNER",
            "not built: cmake --build build --target shiplua_mod_test_runner",
        ),
        _check_schemas(),
        _check_codegen(),
        _check_examples(),
    ]

    print("shipmod doctor: Link-Span development environment check")
    print(f"Repository: {REPO_ROOT}")
    print()
    failures = 0
    warnings = 0
    for status, name, detail in checks:
        print(f"{STATUS_ICONS[status]} {name}: {detail}")
        failures += status == "falha"
        warnings += status == "aviso"
    print()
    print(f"Summary: {len(checks) - failures - warnings} ok, {warnings} warning(s), {failures} failure(s)")
    return EXIT_FAILURE if failures else EXIT_OK


# ---------------------------------------------------------------------------
# Parser e entrada
# ---------------------------------------------------------------------------


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="shipmod",
        description="Link-Span mod development CLI: create, validate and test mods.",
        epilog="Guide: https://github.com/BaiterYamato/link-span/blob/main/docs/shipmod-cli.md",
    )
    parser.add_argument("--version", action="version", version="%(prog)s 0.1.0-alpha.1")
    subparsers = parser.add_subparsers(dest="comando", required=True, metavar="command")

    p_new = subparsers.add_parser("new", help="create a new mod scaffold")
    p_new.add_argument("nome", metavar="name", help="mod folder name (slug, e.g. kafei-puppet)")
    p_new.add_argument("--dir", default=".", help="parent folder (default: current folder)")
    p_new.add_argument("--id", help="mod id (default: community.<name_with_underscores>)")
    p_new.add_argument("--author", "--autor", dest="autor",
                       help="mod author (default: git user.name)")
    p_new.add_argument("--description", "--desc", dest="desc", help="short mod description")
    p_new.set_defaults(func=cmd_new)

    p_validate = subparsers.add_parser(
        "validate", help="validate a mod manifest (folder, manifest.toml, .zip or .shipmod)"
    )
    p_validate.add_argument("caminhos", metavar="path", nargs="+", help="paths to validate")
    p_validate.set_defaults(func=cmd_validate)

    p_test = subparsers.add_parser(
        "test", help="run the mod's tests in the mock runtime"
    )
    p_test.add_argument("caminho", metavar="path", help="mod folder or .zip/.shipmod package")
    p_test.add_argument("--game", choices=sorted(GAMES), help="game simulated by the mock")
    p_test.add_argument(
        "--capability",
        action="append",
        default=[],
        help="extra capability granted to the mock (repeatable)",
    )
    p_test.set_defaults(func=cmd_test)

    p_doctor = subparsers.add_parser(
        "doctor",
        help="diagnoses the environment; with paths, checks ABI, exports and imports of native mods",
    )
    p_doctor.add_argument(
        "caminhos", metavar="path", nargs="*", help="native mods to check (directory, .zip or .shipmod)"
    )
    p_doctor.add_argument(
        "--host", help="game executable, to check ABI 1.3 host_fingerprints"
    )
    p_doctor.set_defaults(func=cmd_doctor)

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
