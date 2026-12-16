import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import audit_libraries
import build
import dxvk


class PhysicsSourcesTest(unittest.TestCase):
    def test_pinned_wrapper_sources(self):
        manifest = list(build.physics_sources())
        self.assertEqual(len(manifest), len(dict(manifest)))
        self.assertEqual(sum(name.endswith(".cpp") for name, _ in manifest), 44)
        self.assertEqual(sum(name.endswith(".h") for name, _ in manifest), 128)
        self.assertTrue({"LICENSE", "thirdpartylegalnotices.txt"} <= dict(manifest).keys())
        for name, digest in manifest:
            with self.subTest(name=name):
                data = (build.PHYSICS_SOURCES / name).read_bytes().replace(b"\r\n", b"\n")
                self.assertEqual(hashlib.sha256(data).hexdigest(), digest)


class DependencyTest(unittest.TestCase):
    def test_message_generation_uses_local_compiler(self):
        out = Path("build folder")
        messages = build.message_sources(["matchmaking_ds"])
        self.assertEqual(messages, ["gcsdk/steammessages.proto", "gcsdk/gcsdk_gcmessages.proto"])
        self.assertEqual(build.message_sources(["gc"]), messages + ["game/shared/base_gcmessages.proto"])
        self.assertEqual(build.message_sources(["protoc", "tier0"]), [])
        with patch.object(build, "run") as run:
            build.generate_messages(out, messages)
        command, log = run.call_args.args
        self.assertEqual(command[0], out / "tools/protoc.exe")
        self.assertEqual(command[-2:], messages)
        self.assertEqual(log, out / "generated/protoc.log")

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

    def test_shader_backends(self):
        specs = build.all_specs()
        dx9, vk = specs["shaderapidx9"], specs["shaderapivk"]
        self.assertIn("shaderapivk", build.DEFAULT_TARGETS)
        self.assertEqual(dx9["sources"], vk["sources"])
        self.assertEqual(dx9["includes"], vk["includes"])
        self.assertEqual(set(vk["defines"]) - set(dx9["defines"]),
                         {"DLLNAME=shaderapivk", "MEMOVERRIDE_MODULE=shaderapivk", "SHADERAPIVK"})
        self.assertEqual(set(dx9["defines"]) - set(vk["defines"]),
                         {"DLLNAME=shaderapidx9", "MEMOVERRIDE_MODULE=shaderapidx9"})
        rtx = specs["shaderapirtx"]
        self.assertIn("shaderapirtx", build.DEFAULT_TARGETS)
        self.assertEqual(dx9["sources"], rtx["sources"])
        self.assertEqual(set(rtx["defines"]) - set(dx9["defines"]),
                         {"DLLNAME=shaderapirtx", "MEMOVERRIDE_MODULE=shaderapirtx", "SHADERAPIRTX"})
        providers = {"d3d9", "dxvk_d3d9", "remix_d3d9"}
        for target, wanted in (("shaderapidx9", "d3d9"), ("shaderapivk", "dxvk_d3d9"),
                               ("shaderapirtx", "remix_d3d9")):
            order = build.build_order([target], specs)
            self.assertLess(order.index(wanted), order.index(target))
            self.assertIn("d3dx9_43", order)
            self.assertEqual(providers.intersection(order), {wanted})
        self.assertEqual(build.import_names(specs["remix_d3d9"]), (["Direct3DCreate9"], ["_Direct3DCreate9@4"]))
        self.assertEqual(build.import_names(specs["dxvk_d3d9"]), (["Direct3DCreate9"], ["_Direct3DCreate9@4"]))

    def test_cycle(self):
        specs = {"a": {"libraries": ["@b.lib"]}, "b": {"libraries": ["@a.lib"]}}
        with self.assertRaisesRegex(ValueError, "Circular dependency on a"):
            build.build_order(["a"], specs)

    def test_manifests_build_all_project_libraries(self):
        manifests = build.all_specs()
        available = set(manifests) | set(build.HELPERS)
        generated = {f"@{name}.lib" for name in available}
        for target, spec in manifests.items():
            for path in spec.get("libraries", []):
                self.assertIn(path, generated, f"{target} needs a build recipe for {path}")


class DxvkTest(unittest.TestCase):
    def test_source_revision_and_submodules(self):
        with TemporaryDirectory() as folder, patch.object(dxvk.sp, "check_output") as git:
            src = Path(folder)
            (src / "meson.build").touch()
            git.return_value = "wrong"
            with self.assertRaisesRegex(ValueError, "commit"):
                dxvk.check_source(src)
            git.return_value = dxvk.REVISION
            with self.assertRaisesRegex(FileNotFoundError, "submodules"):
                dxvk.check_source(src)
            for path in dxvk.NOTICES:
                (src / path).parent.mkdir(parents=True, exist_ok=True)
                (src / path).touch()
            git.side_effect = [dxvk.REVISION, " M include/vulkan", dxvk.REVISION, ""]
            with self.assertRaisesRegex(ValueError, "pinned"):
                dxvk.check_source(src)
            dxvk.check_source(src)

    def test_dxvk_stays_separate_from_windows_d3d9(self):
        self.assertIn("dxvk_d3d9", build.SELECTABLE)
        self.assertNotIn("dxvk_d3d9", build.DEFAULT_TARGETS)
        with TemporaryDirectory() as folder:
            out = Path(folder)
            work = out / "dxvk_d3d9"
            src = out / "source"
            for path in dxvk.NOTICES:
                (src / path).parent.mkdir(parents=True, exist_ok=True)
                (src / path).write_text(path)
            commands = []

            def run(args, log, env):
                commands.append(args)
                if args[0] == "ninja":
                    dll = work / "meson/src/d3d9/d3d9.dll"
                    dll.parent.mkdir(parents=True)
                    dll.write_bytes(b"runtime")

            dll = dxvk.build_runtime(src, out, {"NINJA": "ninja"}, 4, run)
            self.assertIn("--wrap-mode=nodownload", commands[0])
            self.assertIn("-Denable_d3d9=true", commands[0])
            self.assertEqual(commands[1][-2:], ["-j", "4"])
            self.assertEqual(dll, out / "bin/dxvk_d3d9.dll")
            self.assertEqual(dll.read_bytes(), b"runtime")
            self.assertFalse((out / "bin/d3d9.dll").exists())
            for path in dxvk.NOTICES:
                self.assertEqual((out / "licenses/dxvk" / path).read_text(), path)


class ImportLibraryTest(unittest.TestCase):
    def test_stdcall_and_data_names(self):
        direct3d = {"imports": ["_Direct3DCreate9@4"], "undecorate": True}
        self.assertEqual(build.import_names(direct3d), (["Direct3DCreate9"], ["_Direct3DCreate9@4"]))
        miles = {"imports": ["_AIL_startup@0"]}
        self.assertEqual(build.import_names(miles), (["_AIL_startup@0"], ["_AIL_startup@0"]))
        steam = {"imports": ["SteamClient", "g_pSteamClientGameServer DATA"]}
        self.assertEqual(build.import_names(steam), (steam["imports"], []))

    def test_invalid_or_ambiguous_names(self):
        for spec in ({"imports": []}, {"imports": ["Bad name"]},
                     {"imports": ["X", "X DATA"]},
                     {"imports": ["_Foo@4", "_Foo@8"], "undecorate": True}):
            with self.subTest(spec=spec), self.assertRaises(ValueError):
                build.import_names(spec)

    @patch.object(build.sp, "check_output")
    def test_installed_exports(self, dump):
        dll = Path(__file__)
        dump.return_value = "    14C machine (x86)\n   1  0  00004200  _BinkOpen@8\n"
        build.verify_exports(dll, ["_BinkOpen@8"], dll.parent)
        with self.assertRaisesRegex(ValueError, "lacks required exports"):
            build.verify_exports(dll, ["BinkOpen"], dll.parent)
        dump.return_value = "    8664 machine (x64)\n"
        with self.assertRaisesRegex(ValueError, "x86 DLL"):
            build.verify_exports(dll, ["BinkOpen"], dll.parent)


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
