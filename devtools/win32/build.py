"""Build the Win32 core in a fresh directory, without a game installation."""
import argparse
from collections import defaultdict
from datetime import datetime
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys
from uuid import uuid4

import dxvk
import gc_schema
import inventory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "out/win32"
SDK = Path(os.environ.get("PORTAL2_SDK", ROOT / ".build-tools/sdk")).resolve()
VC = SDK / "vc_stdx86/Program Files/Microsoft Visual Studio 10.0/VC"
WIN = SDK / "WinSDKBuild/Program Files/Microsoft SDKs/Windows/v7.1"
GC_SCHEMA = ROOT / "game/gc/portal2/portal2_gcschema.sch"
PHYSICS_SOURCES = ROOT / "thirdparty/source-engine-vphysics"
DONOR = Path(os.environ.get("PORTAL2_SOURCE_ENGINE") or PHYSICS_SOURCES).resolve()
SDK10 = "10.0.19041.0"
KITS = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10"
TARGETS = (
    "engine", "server", "client",
    "datacache", "filesystem_stdio", "inputsystem", "launcher", "scenefilecache",
    "soundemittersystem", "studiorender", "vstdlib", "vgui2", "vguimatsurface",
    "materialsystem", "shaderapidx9", "shaderapivk", "shaderapirtx", "stdshader_dbg", "stdshader_dx9",
    "tier0", "vscript", "serverbrowser", "vbsp", "vrad", "vrad_dll", "vvis", "vvis_dll",
    "dedicated", "srcds", "adminserver", "shaderapiempty", "serverplugin_empty",
    "soundsystem", "vaudio_miles", "vaudio_speex", "valve_avi", "localize",
    "mdllib", "bsppack", "vtex_dll", "texturecompile_dll",
    "bugreporter_public", "bugreporter_filequeue", "unitlib", "traceperf", "simdtest",
    "portal2", "matchmaking", "matchmaking_ds", "gc",
)
OPTIONAL_TARGETS = ("vphysics", "filesystemopendialog")
# Standalone VPC projects have no DLL or executable consumer in this build.
STANDALONE_LIBRARIES = ("resourcefile", "vbsp2lib")
DEFAULT_TARGETS = TARGETS + STANDALONE_LIBRARIES
BUILD_TOOLS = ("protoc",)
MANIFEST_ALIASES = {"jpeglib_mfc": "jpeglib", "shaderapivk": "shaderapidx9", "shaderapirtx": "shaderapidx9"}
# Each alternative renderer loads Direct3D 9 from its own game-local DLL.
SHADER_BACKENDS = {"shaderapivk": ("dxvk_d3d9", "SHADERAPIVK"), "shaderapirtx": ("remix_d3d9", "SHADERAPIRTX")}
SELECTABLE = DEFAULT_TARGETS + OPTIONAL_TARGETS + BUILD_TOOLS + ("dxvk_d3d9",)
HELPERS = {
    "puzzlemaker_lib": "puzzlemaker/build_editor.ps1",
    "responserules_runtime": "responserules/runtime/build_runtime.ps1",
}
SCRIPTS = {
    "vscript": ["vscript/languages/squirrel/vsquirrel/init.nut"],
    "client": ["game/client/vscript_client.nut"],
    "server": ["game/server/vscript_server.nut", "game/server/spawn_helper.nut"],
}


def find_tools():
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = sp.check_output([where, "-latest", "-products", "*", "-version", "[17.0,18.0)",
                          "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                          "-property", "installationPath"], text=True).strip()
    if not vs:
        raise RuntimeError("Install Visual Studio 2022 with the C++ x86/x64 tools")
    vc = Path(vs) / "VC"
    version = (vc / "Auxiliary/Build/Microsoft.VCToolsVersion.default.txt").read_text().strip()
    return vc / "Tools/MSVC" / version / "bin/Hostx64/x86"


def mfc_root(tools):
    local = ROOT / ".build-tools/atlmfc"
    default = local if local.is_dir() else tools.parents[2] / "atlmfc"
    return Path(os.environ.get("PORTAL2_MFC", default)).resolve()


def resource_compiler():
    kits = KITS / "bin"
    compilers = sorted(kits.glob("10.*/x86/rc.exe"), reverse=True)
    if not compilers:
        raise RuntimeError("The Windows 10 SDK x86 resource compiler (rc.exe) is required")
    return compilers[0]


def run(args, log, cwd=ROOT, env=None):
    with log.open("wb") as stream:
        result = sp.run(args, cwd=cwd, env=env, stdout=stream, stderr=sp.STDOUT)
    if result.returncode:
        lines = log.read_text(encoding="mbcs", errors="replace").splitlines()
        errors = [line for line in lines if "error " in line.lower()]
        print("\n".join(errors[:12] or lines[-12:]))
        raise RuntimeError(f"{args[0]} failed ({result.returncode}), see {log}")


def import_names(spec):
    """Return DLL export lines and x86 stdcall symbols for the librarian."""
    exports, symbols = [], []
    for entry in spec["imports"]:
        match = re.fullmatch(r"(_[A-Za-z0-9_]+)@(\d+)", entry)
        if match:
            symbols.append(entry)
            exports.append(match[1][1:] if spec.get("undecorate") else entry)
        elif not spec.get("undecorate") and re.fullmatch(r"[A-Za-z_]\w*( DATA)?", entry):
            exports.append(entry)
        else:
            raise ValueError(f"Invalid x86 import {entry}")
    if not exports or len({s.split()[0] for s in exports}) != len(exports):
        raise ValueError("Empty or duplicate DLL exports")
    return exports, symbols


def verify_exports(dll, exports, tools):
    if not dll.is_file():
        raise FileNotFoundError(f"Missing import source {dll}")
    text = sp.check_output([tools / "dumpbin.exe", "/nologo", "/headers", "/exports", dll],
                           encoding="mbcs", errors="replace")
    if not re.search(r"^\s*14C machine \(x86\)", text, re.M | re.I):
        raise ValueError(f"Expected an x86 DLL: {dll}")
    names = set(re.findall(r"^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)", text, re.M))
    missing = [line.split()[0] for line in exports if line.split()[0] not in names]
    if missing:
        raise ValueError(f"{dll} lacks required exports: {', '.join(missing)}")
    print(f"Verified {len(exports)} exports in {dll}")


def build_import(name, spec, out, tools):
    work = out / name
    work.mkdir()
    exports, symbols = import_names(spec)
    definition = work / f"{name}.def"
    definition.write_text(f"LIBRARY {name}.dll\nEXPORTS\n    " + "\n    ".join(exports) + "\n",
                          encoding="ascii")
    args = [tools / "lib.exe", "/nologo", "/machine:x86", f"/def:{definition.name}",
            f"/out:{out / 'lib' / name}.lib"]
    if symbols:
        # LIB needs the decorated public names to distinguish _Foo@4 from Foo.
        # These absolute symbols supply spelling only. No function code is emitted.
        source = [".386", ".model flat", "option casemap:none"]
        for symbol in symbols:
            source.extend([f"public {symbol}", f"{symbol} equ 0"])
        (work / "names.asm").write_text("\n".join(source + ["end", ""]), encoding="ascii")
        run([tools / "ml.exe", "/nologo", "/safeseh", "/c", "names.asm"], work / "names.log", work)
        args.append("names.obj")
    run(args, work / "import.log", work)


def message_sources(targets):
    if not {"client", "server", "gc", "matchmaking", "matchmaking_ds"}.intersection(targets):
        return []
    messages = ["gcsdk/steammessages.proto", "gcsdk/gcsdk_gcmessages.proto"]
    if {"client", "server", "gc"}.intersection(targets):
        messages.append("game/shared/base_gcmessages.proto")
    return messages


def generate_messages(out, messages):
    folder = out / "generated"
    run([out / "tools/protoc.exe", "-Igcsdk", "-Igame/shared", "-Ithirdparty/protobuf-2.3.0/src",
         f"--cpp_out={folder}", *messages], folder / "protoc.log")


def generate(folder, targets):
    scripts = [ROOT / s for t in targets for s in SCRIPTS.get(t, [])]
    folder.mkdir()
    if "tier0" in targets:
        run([resource_compiler().with_name("mc.exe"), "-um", "-z", "ValveETWProviderEvents",
             ROOT / "tier0/valveetwprovider.man"], folder / "mc.log", folder)
    if "gc" in targets:
        gc_schema.generate(GC_SCHEMA, folder)
    for src in scripts:
        data = src.read_bytes() + b"\0"
        with (folder / f"{src.stem}_nut.h").open("w", encoding="ascii") as f:
            f.write(f"static unsigned char g_Script_{src.stem}[] = {{\n")
            for i in range(0, len(data), 16):
                f.write("    " + ", ".join(f"0x{b:02x}" for b in data[i:i+16]) + ",\n")
            f.write("};\n")


def helper(name, out):
    work = out / name
    args = ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
            ROOT / HELPERS[name], "-SdkRoot", SDK, "-BuildOnly", "-BuildDirectory", work]
    run(args, out / f"{name}.log")
    shutil.copyfile(work / f"{name}.lib", out / "lib" / f"{name}.lib")


def physics_sources():
    for line in (PHYSICS_SOURCES / "SHA256SUMS").read_text(encoding="ascii").splitlines():
        digest, name = line.split("  ", 1)
        yield name, digest


def build_physics(out):
    work = out / "vphysics"
    run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
         ROOT / "vphysics/build_legacy_wrapper.ps1", "-SourceEngineRoot", DONOR,
         "-WindowsSdkVersion", SDK10, "-PortalPrediction", "-BuildOnly",
         "-BuildDirectory", work, "-LibraryDirectory", out / "lib"], out / "vphysics.log")
    (out / "bin").mkdir(exist_ok=True)
    for folder, product in (("bin", "vphysics.dll"), ("lib", "vphysics.lib")):
        shutil.copyfile(work / "bin" / product, out / folder / product)


def msvc_environment(tools):
    env = os.environ.copy()
    includes10 = KITS / "Include" / SDK10
    env["INCLUDE"] = os.pathsep.join(map(str, [
        tools.parents[2] / "include", includes10 / "ucrt", includes10 / "um", includes10 / "shared"]))
    libs10 = KITS / "Lib" / SDK10
    env["LIB"] = os.pathsep.join(map(str, [
        tools.parents[2] / "lib/x86", libs10 / "ucrt/x86", libs10 / "um/x86"]))
    return env


def build(name, spec, out, tools, jobs):
    project = ROOT / spec["project"]
    # Keep launcher intermediates separate from the game's portal2/bin directory.
    work = out / ("launcher_main" if name == "portal2" else name)
    work.mkdir()
    modern = spec.get("compiler") == "msvc2022"
    if modern:
        compiler = tools / "cl.exe"
        env = msvc_environment(tools)
    else:
        env = os.environ.copy()
        env["INCLUDE"] = f"{VC / 'include'};{WIN / 'Include'}"
        env["LIB"] = f"{VC / 'lib'};{WIN / 'Lib'}"
        env["PATH"] = f"{VC / 'bin'};{VC.parent / 'Common7/IDE'};{env['PATH']}"
        compiler = VC / "bin/cl.exe"
    if spec.get("mfc"):
        mfc = mfc_root(tools)
        env["INCLUDE"] += os.pathsep + str(mfc / "include")
        env["LIB"] += os.pathsep + str(mfc / "lib/x86")

    def invoke(step, exe, options):
        rsp = work / f"{step}.rsp"
        rsp.write_text("\n".join(options) + "\n", encoding="mbcs")
        run([exe, "@" + str(rsp)], work / f"{step}.log", project, env)

    flags = ("/c /Z7 /nologo /WX- /O2 /Oi /Ot /Oy- /GF /Gm- /MT /GS- /Gy "
             "/fp:fast /Zc:wchar_t /Zc:forScope /GR /Gd /analyze- /FC").split()
    flags += ["/W3", "/Ob1"] if spec["project"].startswith("ivp/") else ["/W4", "/Ob2"]
    if modern:
        flags.append("/Zc:inline")
    if spec.get("mfc") or name in ("libprotobuf", "protoc"):
        flags.append("/EHsc")
    flags += ["/arch:SSE" if name == "engine" else "/arch:SSE2",
              f'/Fo"{work}//"', f'/D"PROJECTDIR={project}"']
    if name in ("client", "gc", "blobulator"):
        flags.append(r"/FItier0\platform.h")
    if name in ("gcsdk", "gcsdk_gc"):
        flags.append("/YlGCSDK_PCH_Symbol")
    flags += [f'/D"{d}"' for d in spec["defines"]]
    includes = [f'/I"{out / "generated"}"'] + [f'/I"{ROOT / inc}"' for inc in spec["includes"]]

    # Group by PCH mode for parallel compilation but preserve the link order.
    groups = defaultdict(list)
    objects = []
    for entry in spec["sources"]:
        src, _, mode = entry.partition(" ")
        path = out / "generated" / src[1:] if src.startswith("@") else ROOT / src
        groups[mode].append(f'"{path}"')
        objects.append(f'"{work / path.stem}.obj"')
    if len(set(s.lower() for s in objects)) != len(objects):
        raise RuntimeError(f"Object name collision in {name}")
    for i, mode in enumerate(sorted(groups, key=lambda m: not m.startswith("create:"))):
        batch = groups[mode]
        options = [f"/MP{jobs}"] if len(batch) > 1 else []
        options.append("/TC" if name == "bzip2" or mode == "/TC" else "/TP")
        if mode.startswith(("create:", "use:")):
            action, header = mode.split(":")
            options += [f'/Y{action[0]}"{header}"', f'/Fp"{work / Path(header).name}.pch"']
        elif mode == "windows-sdk":
            # DeviceTopology.h needs the matching Windows 7 ksmedia.h ahead of DirectX 9.
            options += [f'/I"{VC / "include"}"', f'/I"{WIN / "Include"}"']
        elif mode == "/EHsc":
            options.append(mode)
        elif mode in ("squirrel", "/EHa squirrel", "/EHa"):
            if "squirrel" in mode:
                options.append("/DPROTECTED_THINGS_DISABLE")
            if "/EHa" in mode:
                options.append("/EHa")
        elif mode and mode != "/TC":
            raise RuntimeError(f"Unknown compilation mode {mode}")
        print(f"  Compiling {len(batch)} source(s) {mode}".rstrip())
        invoke(f"compile-{i}", compiler, flags + options + includes + batch)

    libraries = [out / "lib" / s[1:] if s.startswith("@") else ROOT / s for s in spec.get("libraries", [])]
    inputs = objects + [f'"{p}"' for p in libraries]
    if "resource" in spec:
        res = work / f"{name}.res"
        run([resource_compiler(), "/nologo", "/l", "0x409", "/D", "NDEBUG",
             "/i", out / "generated", "/fo", res, ROOT / spec["resource"]],
            work / "resource.log", project, env)
        inputs.insert(0, f'"{res}"')
    if name not in TARGETS + OPTIONAL_TARGETS + BUILD_TOOLS:
        invoke("archive", tools / "lib.exe",
               ["/nologo", "/machine:x86", f'/out:"{out / "lib" / name}.lib"']
               + spec.get("system_libraries", []) + inputs)
        return
    product = out / inventory.product_path(name, spec)
    product.parent.mkdir(parents=True, exist_ok=True)
    link = ("/INCREMENTAL:NO /NOLOGO /NODEFAULTLIB:LIBC /NODEFAULTLIB:LIBCD "
            "/NODEFAULTLIB:LIBCMTD /MANIFEST:NO /DEBUG /OPT:REF "
            "/OPT:ICF /TLBID:1 /DYNAMICBASE /NXCOMPAT /MACHINE:X86 /SAFESEH").split()
    if spec.get("executable"):
        link.append("/SUBSYSTEM:" + spec.get("subsystem", "CONSOLE"))
    else:
        link += ["/DLL", "/SUBSYSTEM:WINDOWS"]
    link += [f'/OUT:"{product}"', f'/PDB:"{work / name}.pdb"', f'/MAP:"{work / name}.map"',
             f'/IMPLIB:"{out / "lib" / name}.lib"', f'/LIBPATH:"{out / "lib"}"']
    if name == "portal2":
        link += ["/LARGEADDRESSAWARE", "/FIXED:NO"]
    if name == "engine":
        link.append("/NODEFAULTLIB:msvcrt.lib")
    invoke("link", tools / "link.exe", link + spec["system_libraries"] + inputs)
    print(f"  Linked {product}")


def load_spec(name):
    # The Vulkan and RTX Remix renderers share the shader API sources with the
    # D3D9 build. DXVK or the Remix bridge provides the D3D9 entry point.
    manifest = MANIFEST_ALIASES.get(name, name)
    spec = json.loads((HERE / f"{manifest}.json").read_text(encoding="utf-8"))
    if name in SHADER_BACKENDS:
        provider, define = SHADER_BACKENDS[name]
        libraries = spec["libraries"]
        libraries[libraries.index("@d3d9.lib")] = f"@{provider}.lib"
        defines = spec["defines"]
        for key in ("DLLNAME", "MEMOVERRIDE_MODULE"):
            defines[defines.index(f"{key}=shaderapidx9")] = f"{key}={name}"
        defines.append(define)
    elif name == "jpeglib_mfc":
        # The MFC dialog and game use different C runtimes for JPEG file I/O.
        spec["compiler"] = "msvc2022"
    return spec


def all_specs():
    names = {path.stem for path in HERE.glob("*.json")} | MANIFEST_ALIASES.keys()
    return {name: load_spec(name) for name in sorted(names)}


def build_order(targets, specs):
    """Resolve in-run static and import libraries before their consumers."""
    ordered = []
    active = set()

    def visit(name):
        if name in active:
            raise ValueError(f"Circular dependency on {name}")
        if name in ordered:
            return
        active.add(name)
        if name not in HELPERS:
            for lib in specs[name].get("libraries", []):
                if lib.startswith("@"):
                    visit(Path(lib[1:]).stem)
        active.remove(name)
        ordered.append(name)

    for target in targets:
        visit(target)
    return ordered


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=SELECTABLE, action="append",
                        help="repeat to select multiple targets")
    parser.add_argument("--with-physics", action="store_true", help="also build the optional VPhysics wrapper")
    parser.add_argument("--with-dxvk", action="store_true", help="build the optional DXVK D3D9 runtime")
    parser.add_argument("--with-mfc", action="store_true", help="also build the MFC file dialog")
    parser.add_argument("--jobs", type=int, default=min(12, os.cpu_count() or 1))
    parser.add_argument("--check", action="store_true", help="check inputs without compiling")
    parser.add_argument("--import-dir", type=Path,
                        help="verify import definitions against installed x86 DLLs in the game bin directory")
    parser.add_argument("--game-dir", type=Path, help="custom installation to compare against Steam")
    parser.add_argument("--steam-dir", type=Path, help="Steam installation to use as the reference")
    args = parser.parse_args()
    if bool(args.game_dir) != bool(args.steam_dir):
        parser.error("supply both --game-dir and --steam-dir to compare installed binaries")
    if not 1 <= args.jobs <= 64:
        parser.error("--jobs must be between 1 and 64")
    targets = list(dict.fromkeys(args.target or DEFAULT_TARGETS))
    if args.with_physics and "vphysics" not in targets:
        targets.append("vphysics")
    if args.with_mfc and "filesystemopendialog" not in targets:
        targets.append("filesystemopendialog")
    if args.with_dxvk and "dxvk_d3d9" not in targets:
        targets.append("dxvk_d3d9")
    tools = find_tools()
    needed = [tools / "link.exe", tools / "lib.exe", tools / "cl.exe", VC / "bin/cl.exe",
              VC / "include/stdio.h", VC / "lib/libcmt.lib", WIN / "Include/windows.h",
              WIN / "Lib/kernel32.lib"]
    build_dxvk = "dxvk_d3d9" in targets
    if build_dxvk:
        dxvk.check_source(dxvk.SOURCE)
        sdk_bin = KITS / "bin" / SDK10 / "x86"
        needed += [sdk_bin / "rc.exe", tools.parents[2] / "include/vector",
                   KITS / "Include" / SDK10 / "ucrt/stdio.h", KITS / "Lib" / SDK10 / "um/x86/kernel32.lib"]
        dxvk_env = dxvk.environment(msvc_environment(tools), tools, sdk_bin)
    if "vphysics" in targets:
        needed.extend(DONOR / name for name, _ in physics_sources() if name.endswith((".cpp", ".h")))
    if "gc" in targets and args.check:
        gc_schema.parse(GC_SCHEMA)
    messages = message_sources(targets)
    if messages:
        # Build the compiler and its runtime before any generated source is compiled.
        targets.insert(0, "protoc")
        needed.append(ROOT / "thirdparty/protobuf-2.3.0/src/google/protobuf/descriptor.proto")
        needed.extend(ROOT / path for path in messages)
    specs = {}
    queue = list(targets)
    while queue:
        name = queue.pop(0)
        if name in specs:
            continue
        if name in HELPERS:
            needed.append(ROOT / HELPERS[name])
            continue
        spec = load_spec(name)
        specs[name] = spec
        if "imports" in spec:
            exports, symbols = import_names(spec)
            if symbols:
                needed.append(tools / "ml.exe")
            if args.import_dir and not (build_dxvk and name == "dxvk_d3d9"):
                folder = args.import_dir
                if name in ("d3d9", "d3dx9_43"):
                    windows = Path(os.environ["SystemRoot"])
                    folder = windows / ("SysWOW64" if (windows / "SysWOW64").is_dir() else "System32")
                # The RTX Remix runtime is an optional download. Check it when installed.
                if name != "remix_d3d9" or (folder / f"{name}.dll").is_file():
                    verify_exports(folder / f"{name}.dll", exports, tools)
            continue
        if spec.get("mfc"):
            mfc = mfc_root(tools)
            needed += [mfc / "include/afx.h", mfc / "include/afxres.h", mfc / "lib/x86/nafxcw.lib"]
        if spec.get("compiler") == "msvc2022":
            needed += [KITS / "Include" / SDK10 / "ucrt/stdio.h",
                       KITS / "Lib" / SDK10 / "um/x86/kernel32.lib"]
        if "resource" in spec:
            needed += [resource_compiler(), ROOT / spec["resource"]]
        queue.extend(Path(lib[1:]).stem for lib in spec.get("libraries", []) if lib.startswith("@"))
        for item in spec["sources"] + spec.get("libraries", []) + SCRIPTS.get(name, []):
            if not item.startswith("@"):
                needed.append(ROOT / item.partition(" ")[0])
    order = build_order(targets, specs)
    products = [name for name in order if name in TARGETS + OPTIONAL_TARGETS + BUILD_TOOLS]
    if build_dxvk:
        products.append("dxvk_d3d9")
    if "tier0" in products:
        needed.extend([resource_compiler().with_name("mc.exe"), ROOT / "tier0/valveetwprovider.man"])
    missing = [str(p) for p in dict.fromkeys(needed) if not p.is_file()]
    if missing:
        raise RuntimeError("Missing build inputs\n" + "\n".join(missing))
    print("Inputs found for", ", ".join(name for name in order if name in products or name in STANDALONE_LIBRARIES))
    if args.check:
        return

    # Inherit the checkout's permissions so the interactive account can use the DLLs.
    out = OUT / (datetime.now().strftime("%Y%m%d-%H%M%S-") + uuid4().hex[:8])
    out.mkdir(parents=True)
    print(f"Build directory {out}")
    (out / "lib").mkdir()
    generate(out / "generated", products)
    for target in order:
        print(f"Building {target}")
        if target in HELPERS:
            helper(target, out)
        elif "imports" in specs[target]:
            build_import(target, specs[target], out, tools)
            if build_dxvk and target == "dxvk_d3d9":
                dll = dxvk.build_runtime(dxvk.SOURCE, out, dxvk_env, args.jobs, run)
                verify_exports(dll, import_names(specs[target])[0], tools)
                print(f"  Built {dll}")
        elif target == "vphysics":
            build_physics(out)
        else:
            build(target, specs[target], out, tools, args.jobs)
        if target == "protoc" and messages:
            generate_messages(out, messages)
    static = [name + ".lib" for name in order if name not in products and "imports" not in specs.get(name, {})]
    inventory.write_build(out, products, specs, static)
    if args.game_dir:
        inventory.compare(out, args.game_dir, args.steam_dir)
    if set(order).issuperset(DEFAULT_TARGETS):
        pointer = out / "latest.txt"
        pointer.write_text(out.name + "\n", encoding="ascii")
        pointer.replace(OUT / "latest.txt")
    print(f"Build complete in {out}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, sp.CalledProcessError) as error:
        sys.exit(f"Build failed: {error}")
