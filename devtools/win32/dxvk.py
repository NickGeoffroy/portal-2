"""Build the optional 32-bit DXVK D3D9 runtime from a pinned upstream checkout."""
from importlib.util import find_spec
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys

REVISION = "83247ae03db742faee609d31619a86dcdbfe0a3e"  # doitsujin/dxvk v3.2.1
SOURCE = Path(__file__).resolve().parents[2] / ".build-tools/dxvk-3.2.1"
NOTICES = (
    "LICENSE",
    "include/spirv/LICENSE",
    "include/vulkan/LICENSE.md",
    "include/vulkan/LICENSES/MIT.txt",
    "include/vulkan/LICENSES/Apache-2.0.txt",
    "subprojects/libdisplay-info/LICENSE",
    "subprojects/dxbc-spirv/LICENSE",
    "subprojects/dxbc-spirv/submodules/spirv_headers/LICENSE",
)


def check_source(src):
    if not (src / "meson.build").is_file():
        raise FileNotFoundError(f"Missing DXVK checkout at {src}. See devtools/win32/README.md")

    def git(*args):
        return sp.check_output(["git", "-C", src, *args], text=True).strip()

    if git("rev-parse", "HEAD") != REVISION:
        raise ValueError(f"Expected DXVK commit {REVISION} in {src}")
    for path in NOTICES:
        if not (src / path).is_file():
            raise FileNotFoundError(f"Missing {path} in DXVK. Initialize the required Git submodules")
    if git("status", "--porcelain", "--untracked-files=no", "--ignore-submodules=untracked"):
        raise ValueError("DXVK source or a submodule differs from the pinned revision")


def environment(env, tools, sdk_bin):
    if find_spec("mesonbuild") is None:
        raise RuntimeError("DXVK needs Meson installed for this Python interpreter")
    ninja = shutil.which("ninja")
    if not ninja and find_spec("ninja"):
        import ninja as package
        ninja = shutil.which("ninja", path=package.BIN_DIR)
    if not ninja:
        raise RuntimeError("DXVK needs Ninja on PATH or the Python ninja package")
    if not (shutil.which("glslang") or shutil.which("glslangValidator")):
        raise RuntimeError("DXVK needs glslang or glslangValidator on PATH")
    env.update(CC="cl", CXX="cl", VSCMD_ARG_TGT_ARCH="x86", NINJA=ninja,
               CXXFLAGS="/EHsc /Zc:__cplusplus", LDFLAGS="/SAFESEH")
    env["PATH"] = os.pathsep.join(map(str, (tools, sdk_bin, Path(ninja).parent, env["PATH"])))
    return env


def build_runtime(src, out, env, jobs, run):
    work = out / "dxvk_d3d9"
    build = work / "meson"
    run([sys.executable, "-m", "mesonbuild.mesonmain", "setup", build, src,
         "--buildtype=release", "--wrap-mode=nodownload", "-Db_vscrt=mt",
         "-Denable_dxgi=false", "-Denable_d3d8=false", "-Denable_d3d9=true",
         "-Denable_d3d10=false", "-Denable_d3d11=false"], work / "setup.log", env=env)
    run([env["NINJA"], "-C", build, "-j", str(jobs)], work / "compile.log", env=env)

    # Keep upstream's d3d9.dll in the build tree. Only the Vulkan shader API
    # should pick up this runtime, via its own dxvk_d3d9 import library.
    dll = out / "bin/dxvk_d3d9.dll"
    dll.parent.mkdir(exist_ok=True)
    shutil.copyfile(build / "src/d3d9/d3d9.dll", dll)
    for path in NOTICES:
        dest = out / "licenses/dxvk" / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src / path, dest)
    return dll
