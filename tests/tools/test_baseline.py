import json
import pathlib
import shutil
import tempfile
import unittest

import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import check_baseline  # noqa: E402


class BaselineTests(unittest.TestCase):
    def test_repo_baseline_matches_live_tree(self) -> None:
        errors = check_baseline.verify_baseline(
            REPO_ROOT, REPO_ROOT / "schema" / "BASELINE-1.0.0.json"
        )
        self.assertEqual(errors, [])

    def test_baseline_detects_schema_mutation(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            for rel in (
                check_baseline.SCHEMA_FILES
                + check_baseline.GENERATED_CONTRACT_FILES
                + [check_baseline.ABI_HEADER]
            ):
                dst = root / rel
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(REPO_ROOT / rel, dst)

            baseline_path = root / "schema" / "BASELINE-1.0.0.json"
            shutil.copyfile(REPO_ROOT / "schema" / "BASELINE-1.0.0.json", baseline_path)
            self.assertEqual(check_baseline.verify_baseline(root, baseline_path), [])

            # Mutate a schema file (keeping valid JSON) and confirm detection
            api_yml = root / "schema" / "api.yml"
            api_yml.write_text(api_yml.read_text(encoding="utf-8") + "\n", encoding="utf-8")
            errors = check_baseline.verify_baseline(root, baseline_path)
            self.assertTrue(any("schema/api.yml" in e for e in errors), errors)

            # Mutate baseline api_version and confirm detection
            data = json.loads(baseline_path.read_text(encoding="utf-8"))
            data["api_version"] = "0.5.0"
            baseline_path.write_text(json.dumps(data), encoding="utf-8")
            errors2 = check_baseline.verify_baseline(root, baseline_path)
            self.assertTrue(any("api_version mismatch" in e for e in errors2), errors2)


if __name__ == "__main__":
    unittest.main()
