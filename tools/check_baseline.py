#!/usr/bin/env python3
"""Freeze and verify the Link-Span 1.0.0 public contract baseline (R5 / D44 / D48).

Usage:
    python tools/check_baseline.py --check
    python tools/check_baseline.py --write
"""
from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_BASELINE = REPO_ROOT / "schema" / "BASELINE-1.0.0.json"

SCHEMA_FILES = [
    "schema/api.yml",
    "schema/capabilities.yml",
    "schema/events.yml",
    "schema/manifest.schema.json",
]

GENERATED_CONTRACT_FILES = [
    "generated/docs/api-reference.md",
    "generated/docs/api-reference.pt-BR.md",
    "generated/docs/compatibility-matrix.md",
    "generated/include/shiplua/generated/ApiBindings.h",
    "generated/lua/shiplua.lua",
    "generated/lua/shiplua_mock.lua",
    "generated/lua/shiplua_validate.lua",
    "generated/tests/api_contract.lua",
    "generated/tests/mock_contract.lua",
]

ABI_HEADER = "include/shiplua/native/ship_native_abi.h"

LAYOUT_ID_OOT_V1 = "25059b7ca99130c28e83f99f08db451a752ecee3d5a5bf0e2341b9ca18dc2ae1"


def sha256_lf(path: pathlib.Path) -> str:
    data = path.read_bytes().replace(b"\r\n", b"\n")
    return hashlib.sha256(data).hexdigest()


def read_api_version(repo_root: pathlib.Path) -> str:
    data = json.loads((repo_root / "schema" / "api.yml").read_text(encoding="utf-8"))
    ver = data.get("api_version")
    if not isinstance(ver, str) or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", ver):
        raise ValueError("api_version not found or invalid in schema/api.yml")
    return ver


def read_native_abi(repo_root: pathlib.Path) -> str:
    text = (repo_root / ABI_HEADER).read_text(encoding="utf-8")
    m_maj = re.search(r"(?m)^#define\s+SHIP_NATIVE_ABI_MAJOR\s+([0-9]+)u?\b", text)
    m_min = re.search(r"(?m)^#define\s+SHIP_NATIVE_ABI_MINOR\s+([0-9]+)u?\b", text)
    if not m_maj or not m_min:
        raise ValueError(f"SHIP_NATIVE_ABI_MAJOR/MINOR not found in {ABI_HEADER}")
    return f"{m_maj.group(1)}.{m_min.group(1)}"


def build_baseline(repo_root: pathlib.Path) -> dict:
    return {
        "schema_version": 1,
        "release_tag": "sdk-v1.0.0",
        "api_version": read_api_version(repo_root),
        "native_abi": read_native_abi(repo_root),
        "layout_id_oot": LAYOUT_ID_OOT_V1,
        "upstream_base": {
            "oot": {
                "name": "Shipwright 9.3.0",
                "commit": "ecd889c2",
                "libultraship_commit": "62e973ae",
            }
        },
        "schemas": {rel: sha256_lf(repo_root / rel) for rel in SCHEMA_FILES},
        "generated_contracts": {
            rel: sha256_lf(repo_root / rel) for rel in GENERATED_CONTRACT_FILES
        },
    }


def verify_baseline(repo_root: pathlib.Path, baseline_path: pathlib.Path) -> list[str]:
    errors: list[str] = []
    if not baseline_path.is_file():
        return [f"Baseline file missing: {baseline_path}"]
    data = json.loads(baseline_path.read_text(encoding="utf-8"))

    live_api = read_api_version(repo_root)
    if data.get("api_version") != live_api:
        errors.append(
            f"api_version mismatch: baseline={data.get('api_version')} live={live_api}"
        )

    live_abi = read_native_abi(repo_root)
    if data.get("native_abi") != live_abi:
        errors.append(
            f"native_abi mismatch: baseline={data.get('native_abi')} live={live_abi}"
        )

    for section in ("schemas", "generated_contracts"):
        entries = data.get(section, {})
        if not isinstance(entries, dict) or not entries:
            errors.append(f"Empty or invalid section: {section}")
            continue
        for rel, expected in entries.items():
            full = repo_root / rel
            if not full.is_file():
                errors.append(f"Missing {section} file: {rel}")
                continue
            actual = sha256_lf(full)
            if actual != expected:
                errors.append(
                    f"Hash mismatch in {rel}: baseline={expected[:12]} live={actual[:12]}"
                )
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Check or write SDK 1.0.0 contract baseline.")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--check", action="store_true", help="Verify tree against baseline JSON.")
    group.add_argument("--write", action="store_true", help="Write baseline JSON from current tree.")
    parser.add_argument("--baseline", type=pathlib.Path, default=DEFAULT_BASELINE)
    parser.add_argument("--root", type=pathlib.Path, default=REPO_ROOT)
    args = parser.parse_args(argv)

    if args.write:
        baseline = build_baseline(args.root)
        content = json.dumps(baseline, indent=2, ensure_ascii=False) + "\n"
        args.baseline.write_bytes(content.encode("utf-8"))
        print(f"Baseline written: {args.baseline} (api={baseline['api_version']}, abi={baseline['native_abi']})")
        return 0

    errors = verify_baseline(args.root, args.baseline)
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1
    data = json.loads(args.baseline.read_text(encoding="utf-8"))
    total = len(data.get("schemas", {})) + len(data.get("generated_contracts", {}))
    print(
        f"Baseline OK: {args.baseline.name} (api={data['api_version']}, "
        f"abi={data['native_abi']}, layout_oot={data['layout_id_oot'][:8]}, {total} files verified)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
