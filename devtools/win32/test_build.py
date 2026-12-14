import json
from pathlib import Path
import unittest

import audit_libraries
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


class LibraryAuditTest(unittest.TestCase):
    def test_isolate_outputs_and_remove_only_one_input(self):
        work = Path("trial folder")
        flags = ["/DEBUG", '/OUT:"bin/example.dll"', '/IMPLIB:"lib/example.lib"',
                 '/MAP:"example/example.map"', '/PDB:"example/example.pdb"',
                 '"vendor/a.lib"', '"elsewhere/a.lib"', '"example.obj"']
        product, args = audit_libraries.replay(flags, work, {Path("vendor/a.lib"): None})
        self.assertEqual(product, work / "example.dll")
        self.assertEqual(args, ["/DEBUG:NONE", f'/OUT:"{product}"',
                                f'/IMPLIB:"{work / "example.lib"}"',
                                f'/MAP:"{work / "example.map"}"', f'/PDB:"{work / "example.pdb"}"',
                                '"elsewhere/a.lib"', '"example.obj"'])

    def test_replace_embedded_archive(self):
        work = Path("trial")
        flags = ['/out:"bin/test.dll"', '"lib/bitmap.lib"']
        alternative = work / "bitmap.lib"
        _, args = audit_libraries.replay(flags, work, {Path("lib/bitmap.lib"): alternative})
        self.assertEqual(args[-1], f'"{alternative}"')
        with self.assertRaises(ValueError):
            audit_libraries.replay(flags, work, {Path("vendor/missing.lib"): None})
        with self.assertRaises(ValueError):
            audit_libraries.replay(['"lib/bitmap.lib"'], work, {})


if __name__ == "__main__":
    unittest.main()
