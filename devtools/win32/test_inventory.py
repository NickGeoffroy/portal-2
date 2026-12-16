import csv
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import inventory


def read_rows(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return {row["Path"]: row for row in csv.DictReader(stream)}


def put(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


class InventoryTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.out, self.game, self.steam = (root / s for s in ("run", "local", "steam"))
        for folder in (self.game, self.steam):
            put(folder / "portal2.exe", b"baseline")
        put(self.out / "portal2/bin/client.dll", b"fresh")
        put(self.out / "lib/client.lib", b"import")
        put(self.out / "lib/bzip2.lib", b"static")
        put(root / "lib/public/tier0.lib", b"supplied")
        specs = {"client": {"libraries": ["@bzip2.lib", "lib/public/tier0.lib"]}}
        with patch.object(inventory, "ROOT", root):
            inventory.write_build(self.out, ["client"], specs, ["bzip2.lib"])

    def test_partial_run(self):
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(len(rows), 4)
        self.assertEqual(rows["portal2/bin/client.dll"]["Kind"], "Built DLL")
        self.assertEqual(rows["lib/public/tier0.lib"]["Kind"], "Precompiled input")
        self.assertEqual(rows["lib/client.lib"]["Kind"], "Import library")
        self.assertEqual(rows["lib/bzip2.lib"]["Kind"], "Static library")

    def test_build_tool_excluded_from_game_comparison(self):
        put(self.out / "tools/protoc.exe", b"compiler")
        specs = {"protoc": {"executable": True, "output_dir": "tools"}}
        inventory.write_build(self.out, ["protoc"], specs, [])
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(rows["tools/protoc.exe"]["Kind"], "Build tool")
        inventory.compare(self.out, self.game, self.steam)
        self.assertNotIn("tools/protoc.exe", read_rows(self.out / "Installed binaries.csv"))

    def test_standalone_libraries_without_runtime_products(self):
        names = ("resourcefile", "vbsp2lib")
        for name in names:
            put(self.out / f"lib/{name}.lib", name.encode())
            put(self.game / f"lib/public/{name}.lib", name.encode())
        inventory.write_build(self.out, [], {n: {} for n in names}, [n + ".lib" for n in names])
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(set(rows), {f"lib/{n}.lib" for n in names})
        inventory.compare(self.out, self.game, self.steam)
        installed = read_rows(self.out / "Installed binaries.csv")
        for name in names:
            self.assertEqual(rows[f"lib/{name}.lib"]["Kind"], "Static library")
            self.assertEqual(installed[f"lib/public/{name}.lib"]["Matches build"], "Yes")

    def test_comparison(self):
        put(self.game / "portal2/bin/client.dll", b"previous")
        put(self.steam / "portal2/bin/client.dll", b"baseline")
        put(self.game / "bin/extra.dll", b"extra")
        put(self.game / ".backup/bin/ignored.dll", b"old")
        put(self.game / "lib/common/bzip2.lib", b"static")
        put(self.game / "lib/public/client.lib", b"import")
        put(self.steam / "bin/absent.dll", b"original")
        inventory.compare(self.out, self.game, self.steam)
        rows = read_rows(self.out / "Installed binaries.csv")
        self.assertEqual(len(rows), 6)
        self.assertEqual(rows["portal2.exe"]["Installed status"], "Steam default")
        self.assertEqual(rows["bin/extra.dll"]["Installed status"], "Local only")
        self.assertEqual(rows["bin/absent.dll"]["Installed status"], "Missing locally")
        self.assertEqual(rows["portal2/bin/client.dll"]["Installed status"], "Different from Steam")
        self.assertEqual(rows["portal2/bin/client.dll"]["Matches build"], "No")
        self.assertEqual(rows["lib/common/bzip2.lib"]["Matches build"], "Yes")
        self.assertEqual(rows["lib/public/client.lib"]["Matches build"], "Yes")

    def test_same_installation_rejected(self):
        with self.assertRaises(ValueError):
            inventory.compare(self.out, self.game, self.game)

    def test_server_launcher_and_dialog(self):
        put(self.out / "srcds.exe", b"launcher")
        put(self.game / "srcds.exe", b"launcher")
        put(self.out / "lib/jpeglib.lib", b"jpeg")
        put(self.game / "lib/common/jpeglib.lib", b"jpeg")
        specs = {"srcds": {"executable": True, "output_dir": "."}}
        inventory.write_build(self.out, ["srcds"], specs, ["jpeglib.lib"])
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(rows["srcds.exe"]["Kind"], "Built EXE")
        self.assertNotIn("lib/srcds.lib", rows)
        inventory.compare(self.out, self.game, self.steam)
        rows = read_rows(self.out / "Installed binaries.csv")
        self.assertEqual(rows["srcds.exe"]["Matches build"], "Yes")
        self.assertEqual(rows["lib/common/jpeglib.lib"]["Matches build"], "Yes")

    def test_launcher_matchmaking_and_coordinator_paths(self):
        products = {
            "portal2": "portal2.exe",
            "matchmaking": "portal2/bin/matchmaking.dll",
            "matchmaking_ds": "portal2/bin/matchmaking_ds.dll",
            "gc": "portal2/bin/gc/gc.dll",
        }
        specs = {}
        for name, path in products.items():
            spec = json.loads(Path(__file__).with_name(f"{name}.json").read_text(encoding="utf-8"))
            specs[name] = {key: spec[key] for key in ("output_dir", "executable") if key in spec}
            for folder in (self.out, self.game):
                put(folder / path, name.encode())
            if path.endswith(".dll"):
                put(self.out / f"lib/{name}.lib", b"import")
        inventory.write_build(self.out, list(specs), specs, [])
        inventory.compare(self.out, self.game, self.steam)
        rows = read_rows(self.out / "Installed binaries.csv")
        for path in products.values():
            self.assertEqual(rows[path]["Matches build"], "Yes", path)

    def test_dxvk_import_and_optional_dll(self):
        name = "dxvk_d3d9"
        specs = {name: {"imports": ["_Direct3DCreate9@4"], "undecorate": True}}
        put(self.out / "lib/dxvk_d3d9.lib", b"import")
        put(self.out / "bin/dxvk_d3d9.dll", b"runtime")
        for selected, kinds in (([], ["Import library"]), ([name], ["Built DLL", "Import library"])):
            inventory.write_build(self.out, selected, specs, [])
            with (self.out / inventory.REPORT).open(encoding="utf-8-sig", newline="") as stream:
                rows = list(csv.DictReader(stream))
            self.assertEqual([row["Kind"] for row in rows], kinds)
            self.assertEqual(rows[-1]["Path"], "lib/dxvk_d3d9.lib")
        put(self.game / "bin/dxvk_d3d9.dll", b"runtime")
        inventory.compare(self.out, self.game, self.steam)
        installed = read_rows(self.out / "Installed binaries.csv")
        self.assertEqual(installed["bin/dxvk_d3d9.dll"]["Matches build"], "Yes")

    def test_external_import_library_locations(self):
        paths = {"d3d9": "dx9sdk/lib", "d3dx9_43": "dx9sdk/lib", "binkw32": "lib/common",
                 "mss32": "lib/common", "steam_api": "lib/public"}
        specs = {}
        for name, folder in paths.items():
            specs[name] = {"imports": ["Example"]}
            put(self.out / f"lib/{name}.lib", name.encode())
            put(self.game / folder / f"{name}.lib", name.encode())
        inventory.write_build(self.out, [], specs, [])
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(len(rows), len(paths))
        inventory.compare(self.out, self.game, self.steam)
        installed = read_rows(self.out / "Installed binaries.csv")
        for name, folder in paths.items():
            self.assertEqual(rows[f"lib/{name}.lib"]["Kind"], "Import library")
            self.assertEqual(installed[f"{folder}/{name}.lib"]["Matches build"], "Yes")

    def test_rebuilt_libraries_and_runtime_imports(self):
        libs = {"blobulator.lib": "common", "lzma.lib": "common/vc8",
                "zlib.lib": "win32/release", "libpng.lib": "win32/release",
                "jpeglib.lib": "common", "jpeglib_mfc.lib": "common",
                "tier1.lib": "public"}
        for name, folder in libs.items():
            put(self.out / "lib" / name, name.encode())
            put(self.game / "lib" / folder / name, name.encode())
        put(self.out / "bin/tier0.dll", b"runtime")
        put(self.out / "lib/tier0.lib", b"import")
        specs = {"tier0": {}, "client": {"libraries": ["@tier0.lib", "@tier1.lib"]}}
        inventory.write_build(self.out, list(specs), specs, list(libs))
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(rows["lib/tier0.lib"]["Kind"], "Import library")
        self.assertEqual(rows["lib/tier1.lib"]["Kind"], "Static library")
        inventory.compare(self.out, self.game, self.steam)
        rows = read_rows(self.out / "Installed binaries.csv")
        for name, folder in libs.items():
            self.assertEqual(rows[f"lib/{folder}/{name}"]["Matches build"], "Yes", name)

    def test_map_tools_and_physics(self):
        for name in ("vbsp", "vrad"):
            put(self.out / f"bin/{name}.exe", b"exe")
        put(self.out / "lib/vrad.lib", b"import")
        put(self.out / "lib/ivp_physics.lib", b"physics")
        put(self.game / "lib/common/ivp_physics.lib", b"physics")
        specs = {"vbsp": {"executable": True}, "vrad": {"executable": True}}
        inventory.write_build(self.out, list(specs), specs, ["ivp_physics.lib"])
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(rows["bin/vbsp.exe"]["Kind"], "Built EXE")
        self.assertNotIn("lib/vbsp.lib", rows)
        self.assertEqual(rows["lib/vrad.lib"]["Kind"], "Import library")
        inventory.compare(self.out, self.game, self.steam)
        rows = read_rows(self.out / "Installed binaries.csv")
        self.assertEqual(rows["lib/common/ivp_physics.lib"]["Matches build"], "Yes")


if __name__ == "__main__":
    unittest.main()
