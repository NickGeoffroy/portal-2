import json
from pathlib import Path
import unittest

import build


class DependencyTest(unittest.TestCase):
    def test_nested_imports_and_shared_archives(self):
        specs = {
            "client": {"libraries": ["@vstdlib.lib", "@tier1.lib"]},
            "server": {"libraries": ["@tier1.lib", "@tier0.lib"]},
            "vstdlib": {"libraries": ["@tier0.lib", "@tier1.lib"]},
            "tier0": {"libraries": ["vendor/external.lib"]},
            "tier1": {},
        }
        order = build.build_order(["client", "server", "tier0"], specs)
        self.assertEqual(order, ["tier0", "tier1", "vstdlib", "client", "server"])

    def test_cycle(self):
        specs = {"a": {"libraries": ["@b.lib"]}, "b": {"libraries": ["@a.lib"]}}
        with self.assertRaisesRegex(ValueError, "Circular dependency on a"):
            build.build_order(["a"], specs)

    def test_manifests_use_available_builds(self):
        manifests = {p.stem: json.loads(p.read_text(encoding="utf-8"))
                     for p in build.HERE.glob("*.json")}
        available = set(manifests) | set(build.HELPERS)
        for target, spec in manifests.items():
            for path in spec.get("libraries", []):
                if Path(path).stem in available:
                    self.fail(f"{target} uses {path} despite a local build recipe")


if __name__ == "__main__":
    unittest.main()
