"""Check the canonical CLI diagnostic for a missing manifest path."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--validator", type=Path, required=True)
    parser.add_argument("--parent", choices=("existing", "missing"), required=True)
    args = parser.parse_args()

    with tempfile.TemporaryDirectory(prefix="shiplua-validator-") as scratch:
        missing = Path("parent") / "manifest.toml"
        if args.parent == "existing":
            (Path(scratch) / missing.parent).mkdir()

        result = subprocess.run(
            [str(args.validator.resolve()), str(missing)],
            cwd=scratch, capture_output=True, timeout=30,
        )

    # Skip the Invalid: marker, the space-free relative path and the separator.
    diagnostic = result.stderr.strip().split(maxsplit=3)[3:]
    if result.returncode != 1 or diagnostic != [b"path does not exist"]:
        raise AssertionError(
            f"{args.parent} parent: expected exit 1 and 'path does not exist'; "
            f"got exit {result.returncode}, stdout={result.stdout!r}, stderr={result.stderr!r}"
        )


if __name__ == "__main__":
    main()
