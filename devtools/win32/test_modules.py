"""Test codecs, graphics, TrackIR, tool libraries, DLL imports, matchmaking and the Game Coordinator."""
import argparse
import csv
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
from uuid import uuid4

from build import HERE, OUT, ROOT, VC, WIN, all_specs, find_tools, import_names, msvc_environment, run
import inventory


def check_protoc(out, work):
    # A fixed fixture catches even warning directives that change generated __LINE__ values.
    (work / "compat.proto").write_bytes(b"message Probe { optional uint32 id = 1; }\n")
    sp.run([out / "tools/protoc.exe", "--cpp_out=.", "compat.proto"], cwd=work, check=True, timeout=30)
    # SHA-256 from the bundled 2.3.0 compiler, which is not needed to run the test.
    expected = {
        "compat.pb.h": "b3b8c5ff45d5067037101451f32ddf2df7da1df1b7b4cdf1bf93f7d375d471be",
        "compat.pb.cc": "b288a80aab98c1369aa1963e8fbffca948805b14f5765c742757a6950c19a9b2",
    }
    for name, digest in expected.items():
        if inventory.digest(work / name) != digest:
            raise RuntimeError(f"Unexpected protoc output in {work / name}")
    print("Protobuf compiler output matches the legacy fixture")


def check_imports(out, tools):
    # A successful link can still leave x86 name decoration wrong at load time.
    with (out / inventory.REPORT).open(encoding="utf-8-sig", newline="") as stream:
        products = {r["Targets"]: out / r["Path"] for r in csv.DictReader(stream)
                    if r["Kind"].startswith("Built ")}
    if "dxvk_d3d9" in products:
        text = sp.check_output([tools / "dumpbin.exe", "/nologo", "/exports", "/loadconfig",
                                products["dxvk_d3d9"]], encoding="mbcs", errors="replace")
        if not re.search(r"^ +37 +[0-9A-F]+ +[0-9A-F]{8} +Direct3DCreate9\b", text, re.M):
            raise RuntimeError("DXVK is missing Direct3DCreate9 at ordinal 37")
        if not re.search(r"^ +[1-9A-F][0-9A-F]* Safe Exception Handler Count", text, re.M):
            raise RuntimeError("DXVK is missing its x86 SafeSEH table")
        if (out / "bin/d3d9.dll").exists():
            raise RuntimeError("A local d3d9.dll would override the default renderer")
        print("DXVK entry point, SafeSEH and runtime filename checks passed")
    manifests = all_specs()
    # Every provider exports Direct3DCreate9. Verify the DLL as well as the symbol.
    for target, provider in (("shaderapidx9", "d3d9.dll"), ("shaderapivk", "dxvk_d3d9.dll"),
                             ("shaderapirtx", "remix_d3d9.dll")):
        if target not in products:
            continue
        text = sp.check_output([tools / "dumpbin.exe", "/nologo", "/imports", products[target]],
                               encoding="mbcs", errors="replace")
        modules = set(re.findall(r"^\s+(\S+\.dll)\s*$", text.lower(), re.M))
        if modules.intersection({"d3d9.dll", "dxvk_d3d9.dll", "remix_d3d9.dll"}) != {provider}:
            raise RuntimeError(f"Wrong D3D9 provider for {target}, expected only {provider}")
    for name, spec in manifests.items():
        if "imports" not in spec:
            continue
        dll = name + ".dll"
        expected = {s.split()[0] for s in import_names(spec)[0]}
        consumers = {target for target, manifest in manifests.items()
                     if f"@{name}.lib" in manifest.get("libraries", [])}
        found = set()
        checked = consumers.intersection(products)
        for target in sorted(checked):
            product = products[target]
            text = sp.check_output([tools / "dumpbin.exe", "/nologo", "/imports:" + dll, product],
                                   encoding="mbcs", errors="replace")
            names = set(re.findall(r"^[ \t]*[A-F0-9]+[ \t]+([\w@]+)[ \t\r]*$", text, re.M))
            if not names or names - expected:
                raise RuntimeError(f"Unexpected {dll} imports in {target}: {sorted(names)}")
            found.update(names)
        if checked == consumers and found != expected:
            raise RuntimeError(f"Unused {dll} imports: {sorted(expected - found)}")
        if checked:
            print(f"Checked {len(found)} names from {dll} in {len(checked)} products")


def check_physics(out, work, tools):
    # Keep the probes and the exact DLLs under test together, outside the installed game.
    folder = work / "physics"
    folder.mkdir()
    for dll in ("tier0.dll", "vstdlib.dll", "vphysics.dll"):
        shutil.copyfile(out / "bin" / dll, folder / dll)

    env = msvc_environment(tools)
    for probe in ("collision", "dynamics", "prediction"):
        name = f"portal_{probe}_probe"
        exe = folder / f"{name}.exe"
        run([tools / "cl.exe", "/nologo", "/MT", "/EHsc", "/DNDEBUG", "/DWIN32",
             "/DCOMPILER_MSVC", "/DCOMPILER_MSVC32", "/DPORTAL2_RETAIL_PHYSICS",
             f"/I{ROOT / 'public'}", f"/I{ROOT / 'public/tier0'}", f"/I{ROOT / 'public/tier1'}",
             ROOT / "vphysics/traceperf" / f"{name}.cpp", out / "lib/tier0.lib",
             f"/Fe{exe}", "/link", "/SAFESEH"], folder / f"{name}-build.log", folder, env)
        checks = [[]]
        if probe == "collision":
            checks += [["--capture", "packed.bin"], ["--packed", "packed.bin"]]
        elif probe == "prediction":
            checks = [["--verify-controller-replay"]]
        for args in checks:
            step = args[0].lstrip("-") if args else "run"
            log = folder / f"{name}-{step}.log"
            with log.open("wb") as stream:
                result = sp.run([exe, *args], cwd=folder, stdout=stream, stderr=sp.STDOUT, timeout=60)
            if result.returncode:
                raise RuntimeError(f"VPhysics {probe} failed ({result.returncode}), see {log}")
        print(f"VPhysics {probe} checks passed")


def check(out, steam_api, codecs_only=False, physics_only=False):
    work = out / ("module-tests-" + uuid4().hex[:8])
    work.mkdir()
    print(f"Test directory {work}")
    tools = find_tools()
    if physics_only:
        check_physics(out, work, tools)
        return
    env = os.environ.copy()
    env["INCLUDE"] = f"{VC / 'include'};{WIN / 'Include'}"
    env["LIB"] = f"{VC / 'lib'};{WIN / 'Lib'}"
    env["PATH"] = f"{VC / 'bin'};{VC.parent / 'Common7/IDE'};{env['PATH']}"
    run([VC / "bin/cl.exe", "/nologo", "/c", "/MT", "/O2", "/TC",
         f"/I{ROOT / 'public/libpng'}", f"/I{ROOT / 'thirdparty/zlib-1.2.5'}",
         HERE / "tests/codecs.c"], work / "codecs-compile.log", work, env)
    run([tools / "link.exe", "/nologo", "/SAFESEH", "/MACHINE:X86", "/OPT:REF",
         "/SUBSYSTEM:CONSOLE", "/OUT:codecs.exe", "codecs.obj", out / "lib/libpng.lib",
         out / "lib/zlib.lib", "kernel32.lib"], work / "codecs-link.log", work, env)
    sp.run([work / "codecs.exe"], cwd=work, check=True, timeout=30)
    if codecs_only:
        return

    for name, libraries in (("texture_blocks", ["bitmap.lib"]), ("trackir", []),
                            ("d3dx", ["d3dx9_43.lib"])):
        run([VC / "bin/cl.exe", "/nologo", "/c", "/MT", "/O2", "/DWIN32", "/DNDEBUG",
             f"/I{ROOT / 'public'}", f"/I{ROOT / 'game/client'}", f"/I{ROOT / 'dx9sdk/include'}",
             HERE / "tests" / f"{name}.cpp"], work / f"{name}-compile.log", work, env)
        run([tools / "link.exe", "/nologo", "/SAFESEH", "/MACHINE:X86", "/OPT:REF",
             "/SUBSYSTEM:CONSOLE", f"/OUT:{name}.exe", f"{name}.obj", "kernel32.lib",
             *[out / "lib" / lib for lib in libraries]], work / f"{name}-link.log", work, env)
        sp.run([work / f"{name}.exe"], cwd=work, check=True, timeout=30)

    if (out / "bin/vphysics.dll").is_file():
        check_physics(out, work, tools)
    check_protoc(out, work)
    check_imports(out, tools)
    for dll in ("tier0.dll", "vstdlib.dll"):
        shutil.copyfile(out / "bin" / dll, work / dll)
    shutil.copyfile(steam_api, work / "steam_api.dll")
    includes = [ROOT / p for p in ("public", "public/tier0", "public/tier1", "common",
                                   "gcsdk/steamextra", "thirdparty/protobuf-2.3.0/src", ".")]
    for name, modules in (("tool_libraries", []),
                          ("matchmaking", ["matchmaking.dll", "matchmaking_ds.dll"]),
                          ("coordinator", ["gc/gc.dll"])):
        flags = ["/nologo", "/c", "/MT", "/O2", "/Gy", "/DNDEBUG", "/DWIN32",
                 "/DCOMPILER_MSVC", "/DCOMPILER_MSVC32", "/D_CRT_SECURE_NO_DEPRECATE"]
        libs = []
        if name == "tool_libraries":
            libs += [out / "lib" / lib for lib in ("resourcefile.lib", "vbsp2lib.lib",
                                                    "fgdlib.lib", "tier2.lib")]
        elif name == "coordinator":
            flags += ["/DGC", "/DRELEASE_ASSERTS"]
            libs += [out / "lib/gcsdk_gc.lib", out / "lib/libprotobuf.lib"]
        flags += [f"/I{p}" for p in [out / "generated", *includes]]
        run([VC / "bin/cl.exe", *flags, HERE / "tests" / f"{name}.cpp",
             ROOT / "public/tier0/memoverride.cpp"], work / f"{name}-compile.log", work, env)
        exe = work / f"{name}.exe"
        run([tools / "link.exe", "/nologo", "/SAFESEH", "/MACHINE:X86", "/OPT:REF",
             "/SUBSYSTEM:CONSOLE", f"/OUT:{exe}", f"{name}.obj", "memoverride.obj", *libs,
             f"/LIBPATH:{out / 'lib'}", "tier1.lib", "tier0.lib", "vstdlib.lib",
             "interfaces.lib", "mathlib.lib", "user32.lib", "advapi32.lib", "ws2_32.lib"],
            work / f"{name}-link.log", work, env)
        if not modules:
            sp.run([exe], cwd=work, check=True, timeout=30)
        for module in modules:
            path = out / "portal2/bin" / module
            print(f"Checking {module}")
            sp.run([exe, path], cwd=work, check=True, timeout=30)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", type=Path, help="build directory, defaults to the last full build")
    subset = parser.add_mutually_exclusive_group()
    subset.add_argument("--physics-only", action="store_true", help="test a VPhysics build without Steam")
    subset.add_argument("--codecs-only", action="store_true", help="test zlib and libpng without Steam")
    parser.add_argument("--steam-api", type=Path, default=Path(r"C:\Portal2\bin\steam_api.dll"))
    args = parser.parse_args()
    try:
        folder = args.run or OUT / (OUT / "latest.txt").read_text(encoding="ascii").strip()
        check(folder.resolve(), args.steam_api, args.codecs_only, args.physics_only)
    except (OSError, RuntimeError, sp.SubprocessError) as error:
        sys.exit(f"Module check failed: {error}")
