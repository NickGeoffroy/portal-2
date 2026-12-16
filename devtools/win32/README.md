# Win32 core build

From the repository root in PowerShell, run

```powershell
.\build_all.bat --check
.\build_all.bat
```

The default build creates 43 DLLs, seven executables and 38 static libraries.
These include both matchmaking base libraries and both Game Coordinator
SDK variants. The command leaves the installed game untouched. It builds
`portal2.exe` and `launcher.dll`. Playing also requires the game data and
runtime dependencies from a Portal 2 installation and the 32-bit DirectX
helper `D3DX9_43.dll`.

| Output directory | Targets |
| --- | --- |
| `portal2\bin` | client, server, matchmaking, matchmaking_ds |
| `portal2\bin\gc` | gc |
| `bin` | engine, launcher, filesystem_stdio, datacache, inputsystem, scenefilecache, soundemittersystem, vstdlib |
| `bin` | vgui2, vguimatsurface, studiorender, materialsystem, shaderapidx9, shaderapivk, shaderapirtx, stdshader_dbg, stdshader_dx9 |
| `bin` | tier0, vscript, serverbrowser, vrad_dll, vvis_dll |
| Run root | portal2.exe, srcds.exe |
| `bin` | dedicated, adminserver, shaderapiempty, serverplugin_empty |
| `bin` | soundsystem, vaudio_miles, vaudio_speex, valve_avi, localize |
| `bin` | mdllib, bsppack, vtex_dll, texturecompile_dll, bugreporter_public, bugreporter_filequeue, unitlib |
| `bin` | simdtest.exe, traceperf.exe |
| `bin` | vbsp.exe, vvis.exe, vrad.exe |
| `bin` | vphysics, filesystemopendialog and dxvk_d3d9 (optional) |

## Choosing a renderer

The Win32 launcher uses `shaderapidx9.dll` by default. Pass `-vulkan` to
select `shaderapivk.dll` or `-rtx` to select `shaderapirtx.dll` for
[RTX Remix](#rtx-remix-renderer). The existing `-noshaderapi` and explicit
`-shaderapi <module>` options still take precedence.

The Vulkan target compiles the same shader API sources as the Direct3D 9
target and links `Direct3DCreate9` to the game's 32-bit `bin\dxvk_d3d9.dll`.
DXVK translates the rendering calls to Vulkan. The graphics driver must
provide 32-bit Vulkan support. By default the game uses the installed DXVK
runtime. Add `--with-dxvk` to compile the runtime as well. Neither build
changes the Windows Direct3D runtime or the installed game files.

To build and check just the launcher and renderer targets, run

```powershell
.\build_all.bat --target launcher --target shaderapivk --target shaderapidx9 --import-dir C:\Portal2\bin
```

With the rebuilt `bin\launcher.dll` and `bin\shaderapivk.dll` in a playable
copy, launch from that game's root directory.

```powershell
.\portal2.exe -game portal2 -vulkan -windowed -w 1280 -h 720
```

Omit `-vulkan` to switch back to Direct3D 9.

For a local installation, copy both [Vulkan launchers](launchers/) next to
`portal2.exe`. The windowed launcher uses 1280×720. The fullscreen launcher
uses the game's configured resolution. Both accept extra launch arguments
and use the installed `bin\dxvk_d3d9.dll`. Install the output of
`--with-dxvk` there to run DXVK 3.2.1.

## RTX Remix renderer

`-rtx` is an experimental path-traced renderer. It is an early milestone.
With Remix 1.6.1 and the p2-rtx base mod it draws `sp_a1_intro2` with
replaced materials, glass, foliage, lighting and working portals. Only that
map has been looked at. Expect missing effects and a wrong-looking HUD.

[RTX Remix](https://github.com/NVIDIAGameWorks/rtx-remix) builds its scene
from Direct3D 9 draw calls that use no vertex shader. The
[p2-rtx](https://github.com/xoxor4d/p2-rtx) mod gets there by patching the
retail binaries in memory. This build makes the same kind of changes in source.

| Area | Change with `-rtx` |
| --- | --- |
| Launcher | Loads `shaderapirtx.dll` and adds `-no_compressed_verts`, `-disallowhwmorph`, `-softparticlesdefaultoff`, `-disable_d3d9_hacks` and `-limitvsconst` |
| Shader API | Draws without a vertex shader and sets the world, view and projection matrices on the device. Particles, ropes and hardware-skinned meshes keep their shader |
| Shader API | Draws the HUD, menus and full-screen passes as texture times vertex color, without a pixel shader. `rtx_screenspace` selects other modes |
| Shader API | Does not use null-format render targets, which crash Remix 1.6.1 when sampled |
| Shader API | Draws each portal quad with a fixed texture, a texture matrix for the opening animation and a texture factor for the fade, so Remix treats it as a ray portal |
| Engine | Holds the settings Remix depends on at fixed values every frame, including post-processing off, and skips saving `config.cfg` |
| Engine | Keeps world geometry and displacements within `rtx_nocull_distance` (600 units) of the camera, and stops back-face culling world surfaces |
| Engine | Reads `rtx-remix\markers.txt` and, once per frame in the player's view, asks the shader API to draw the marker quads of the current map. `rtx_markers 0` turns them off |
| Shader API | Draws each marker as a small fixed-function quad that the Remix mod attaches its lights to (interface `RtxRemix001` in [`irtxremix.h`](../../public/materialsystem/irtxremix.h)) |
| Client | Stops culling entities against the view frustum |
| Client | Draws one plain quad per portal in place of the stencil views, the refraction pass and the outlines of portals behind walls |

`shaderapirtx.dll` compiles the same sources as the other two renderers and
links `Direct3DCreate9` to `bin\remix_d3d9.dll`. Set `rtx_fixedfunction 0`
to keep every vertex shader, or `rtx_force_settings 0` to change the forced
settings while testing.

### Installing the runtime

The runtime is a separate download and is not built here. Take
`rtx-remix-for-x86-games-release` from a
[Remix release](https://github.com/NVIDIAGameWorks/rtx-remix/releases).
The renderer was written against and run with release 1.6.1.

| From the release | Copy to |
| --- | --- |
| `d3d9.dll` (the 32-bit bridge) | `bin\remix_d3d9.dll` |
| `.trex` folder | `bin\.trex` |
| [`remix/rtx.conf`](remix/rtx.conf) from this folder | next to `portal2.exe` |
| The two PNG files and `white.dds` in [`remix/textures`](remix/textures) | `rtx-remix\textures` next to `portal2.exe` |
| [`remix/markers.txt`](remix/markers.txt) from this folder | `rtx-remix\markers.txt` next to `portal2.exe` |
| `mods` folder of [p2-rtx-base-mod](https://github.com/xoxor4d/p2-rtx-base-mod) (optional) | `rtx-remix\mods` next to `portal2.exe` |

The bridge starts its 64-bit renderer from the `.trex` folder beside its own
DLL. Renaming the bridge keeps it out of the way of the other two renderers.
Do not leave a `d3d9.dll` in `bin` or next to `portal2.exe`.

The base mod supplies the materials, emissive surfaces and lights. Without
it the scene is flat grey and lit by one lamp at the camera. It has no
license file, so install it locally and keep it out of the repository.
`rtx.conf` includes the texture category lists and the exposure and tone
mapping settings from p2-rtx.

After you install or update the base mod, run this once so that its lights
attach to the markers (see [Lights](#lights)):

```powershell
python devtools\win32\remix\retarget_markers.py C:\Portal2\rtx-remix\mods
```

### Portals

Remix renders a portal by sending rays through it, so the engine's portal
views stay off. A quad becomes a ray portal when its first texture has a
hash listed in `rtx.rayPortalModelTextureHashes`. The game's own portal
material is animated, so the renderer binds `portal_blue.png` and
`portal_orange.png` to the quads. Both files come from p2-rtx and their
hashes match the portal materials of the base mod. Without the two files
the console prints a warning and portals do not show the other side.

Remix keeps the first copy it sees of a mesh whose positions do not change.
The quad is therefore identical every frame. The client passes the opening
and fade amounts in the color of the portal material, and the renderer turns
them into a texture matrix and a texture factor that Remix reads per draw.

The stock runtime supports one portal pair. Co-op needs two.

Copy the two [RTX launchers](launchers/) next to `portal2.exe`, or start
the game from its root directory.

```powershell
.\portal2.exe -game portal2 -rtx -windowed -w 1280 -h 720
```

Press Alt+X in game for the Remix menu.

### Lights

Remix does not use the lights compiled into a map. The base mod carries its
own lights and light blockers for each map and hangs them on marker meshes:
small quads that p2-rtx draws at positions from its `map_settings.toml`.
[`remix/markers.txt`](remix/markers.txt) holds those positions (39 markers
in 14 maps, from p2-rtx under its MIT license), and the engine draws the same
quads. A map without markers is lit by one lamp at the camera
(`rtx.fallbackLightMode = 1`).

Remix names a mesh by its geometry hash combined with its material hash.
The p2-rtx runtime fork lets the game set the material hash of a marker to
100 plus the marker's number. The stock runtime uses the hash of the bound
texture, `white.dds`, so the same quad gets another name and the mod's
lights do not find it. [`retarget_markers.py`](remix/retarget_markers.py)
renames the 16 marker meshes in the installed mod's `.usda` layers to the
names of the stock runtime, and `--revert` puts the fork's names back.
[`marker_hashes.txt`](remix/marker_hashes.txt) holds the geometry hash of
each marker quad. The hashes depend on the exact vertices of the quad and on
the content of `white.dds`, so change neither.

Remix skips a draw call in a depth-only pass or to an off-screen target. The
markers are drawn in the first pass of a frame that Remix would ray trace.

### Differences from p2-rtx

| Topic | p2-rtx | This build |
| --- | --- | --- |
| Engine changes | Hooks retail DLLs by address | Compiled into the engine, client and shader API |
| Vertex layout | Sets one of about 25 hand-picked FVF codes per mesh type | Keeps the engine's vertex declaration, which Remix reads by usage |
| Runtime | Needs xoxor4d's dxvk-remix fork for tagging through unused render states, three portal pairs and video textures | Targets the stock NVIDIA runtime |
| Portals | Portal quads re-textured so Remix treats them as ray portals, up to three pairs | Same technique, one pair. No portal-aware visibility, so geometry far behind the other portal can be missing |
| Culling | Per-map area and leaf overrides, portal-aware visibility | Distance around the camera only |
| Lights | Base mod lights on marker meshes named through the runtime fork, plus Remix API lights from a per-map file | Same markers, with the mod's marker meshes renamed for the stock runtime. No API lights and no per-map fog or volumetric settings |
| Water, paint, particles, HUD text, sky | Handled case by case | Not done yet |

## Building DXVK from source

The optional Win32 runtime uses [doitsujin/dxvk v3.2.1](https://github.com/doitsujin/dxvk/tree/83247ae03db742faee609d31619a86dcdbfe0a3e).
This is a newer implementation than the DXVK Native 1.9.1a derivative in
the tested Steam installation. Keep the Steam runtime available for machines
that cannot run the newer version. Only Vulkan mode uses this DLL.

Use the same Visual Studio 2022 and Windows SDK tools as the game build.
Put `glslang` or `glslangValidator` from the Vulkan SDK on PATH. The tested
setup uses Python 3.12, Meson 1.12.1 and Ninja 1.13.2. From the repository
root, prepare the ignored checkout and Python tools once.

```powershell
python -m pip install meson==1.12.1 ninja==1.13.2
$src = ".build-tools\dxvk-3.2.1"
git clone --branch v3.2.1 --depth 1 https://github.com/doitsujin/dxvk.git $src
git -C $src submodule update --init --depth 1 --recursive -- include/vulkan include/spirv subprojects/dxbc-spirv subprojects/libdisplay-info
```

The build checks the pinned revision and tracked source changes, then runs
Meson with dependency downloads disabled. Use the first two commands for
an input check and a standalone runtime build. The last command builds
the game with all three optional components.

```powershell
.\build_all.bat --check --target dxvk_d3d9
.\build_all.bat --target dxvk_d3d9
.\build_all.bat --with-dxvk --with-physics --with-mfc
```

The game loads the result from `bin\dxvk_d3d9.dll`. The upstream intermediate
`d3d9.dll` stays in the Meson build tree. Placing it in the game's DLL search
path could also redirect the default Direct3D renderer. The generated import
library keeps the game-specific name. The build copies the upstream notices
to `licenses\dxvk` in the output directory and checks the new DLL's architecture
and entry point. With `--with-dxvk`, `--import-dir` still checks other runtime
dependencies but does not require an installed DXVK DLL.

## Library inventory

With VPhysics and the MFC dialog enabled, the build produces 44 static
libraries and 56 import libraries. Adding DXVK builds one more DLL and
reuses the existing import library. The Win32 manifests use no precompiled
repository libraries.
The table accounts for 35 of the 45 original archives. The other ten are
covered below. These counts exclude compiler and system libraries.

| How the build supplies the library | Count | Library names |
| --- | ---: | --- |
| Compiles framework and utility sources | 7 | appframework, interfaces, mathlib, tier1, tier2, tier3, vpklib |
| Compiles game and rendering sources | 8 | blobulator, bonesetup, choreoobjects, meshutils, particles, raytrace, shaderlib, videocfg |
| Compiles UI sources | 3 | matsys_controls, vgui_controls, vgui_surfacelib |
| Compiles tool and serialization sources | 3 | fgdlib, lzma, libprotobuf |
| Compiles compression and image code | 3 | zlib, libpng, ati_compress_mt_vc8 (implemented in bitmap) |
| Compiles the TrackIR client wrapper | 1 | npsclient |
| Reuses existing source recipes across consumers | 3 | dmxloader, jpeglib, vtf |
| Links DLLs first to generate import libraries | 2 | tier0, vstdlib |
| Generates import libraries from the required external DLL symbols | 5 | d3d9, d3dx9_43, binkw32, mss32, steam_api |

VBSP and BSPPack no longer list libmad. Neither Win32 tool pulled any
objects from that archive. Both produced identical executable code sections
when rebuilt without it. The original archive and VPC projects remain in place.

The Win32 manifests also dropped eight unused archives. Controlled relinks
without `ddraw`, `dinput8`, `dsound`, `nvapi`, `libcef`, `libcef_dll_wrapper`,
`ALGO32` and `DK2WIN32` produced identical binaries with debug output disabled.
The engine now instantiates its three DirectSound identifiers from the DirectX
SDK header in `dsound_guids.cpp`, replacing `dxguid.lib`. The identifiers match
the values in the original build. The engine still loads `dsound.dll` at runtime.

### Replacement behavior

- `bitmap/texture_compressor.cpp` implements the subset of the ATI compression
  API used by the Win32 bitmap library. It encodes DXT1 (including one-bit
  alpha), DXT3, DXT5, ATI1N, ATI2N and ATI2N_DXT5. Recompressed textures
  can differ from the original encoder's output. Existing assets stay intact.
- `game/client/npsclient.cpp` supplies the three TrackIR wrapper functions.
  Head tracking still requires NaturalPoint's registered 32-bit `NPClient.dll`.
  The driver is optional for normal play.
- All three shader API builds use the installed 32-bit `D3DX9_43.dll` for math and
  shader compilation in place of the old `d3dx9.lib`. Install the legacy
  DirectX runtime on the target PC if this helper is missing.

For exact paths, consumers and SHA-256 hashes, see [Checking the inventory](#checking-the-inventory).

### Generated import libraries

The Win32 manifests record the subset of installed DLL exports needed by
these targets. The build generates a module definition file and an x86 import
library per dependency. A normal build works offline without an installed
game. The original DLLs still provide the implementations at runtime.

| Runtime DLL | Required exports | Consumers |
| --- | ---: | --- |
| `d3d9.dll` | 2 | shaderapidx9 |
| `dxvk_d3d9.dll` | 1 | shaderapivk |
| `remix_d3d9.dll` | 1 | shaderapirtx |
| `D3DX9_43.dll` | 18 | shaderapidx9, shaderapivk, shaderapirtx |
| `binkw32.dll` | 19 | valve_avi |
| `mss32.dll` | 6 | vaudio_miles |
| `steam_api.dll` | 24 | engine, server, client, inputsystem, launcher, serverbrowser, dedicated, matchmaking |

Use the optional verification step to check the required names and architecture
before compiling. Point it at the game's `bin` directory, which supplies DXVK.
The check looks for `d3d9.dll` and `D3DX9_43.dll` in the Windows x86 system
directory. It skips `remix_d3d9.dll` when the Remix runtime is not installed. It reads export tables with `dumpbin`
without loading or changing the DLLs. Only selected dependencies are checked.

```powershell
.\build_all.bat --check --import-dir C:\Portal2\bin
.\build_all.bat --with-physics --with-mfc --import-dir C:\Portal2\bin
```

In an `imports` manifest, write the x86 stdcall symbol including its byte
count. Direct3D uses `undecorate` to drop the leading underscore and suffix
from the runtime name. Bink and Miles keep both. The assembler supplies
symbol names to the librarian without creating function implementations.
Steam's `g_pSteamClientGameServer` entry uses `DATA`. When adding a new call,
check its signature in the SDK header and its spelling in the installed DLL.

### Checking which libraries contribute to a build

Run this command after a full build, keeping its object and response files.
It uses the latest full run by default. Supply `--run <directory>` to check a
specific trusted local build from this checkout.

```powershell
python -B devtools\win32\audit_libraries.py
```

With no precompiled inputs the audit writes a header-only `Library usage.csv`
and skips the relinks. For builds that still have such inputs the audit
verifies their hashes, then relinks each consumer
with one input omitted at a time. For an embedded input it first rebuilds
the containing archive. The reference and trial links both use reproducible
mode with debug output disabled. The audit keeps its files and
`Library usage.csv` in a new `library-audit-*` directory under the build.

- **Required** means the linker reported unresolved symbols. The CSV records
  the first error and the corresponding log contains the full diagnostics.
- **Identical** means the two linked files have the same SHA-256. For example,
  server and studiorender use bitmap.lib without pulling in ATI compression.
- **Changed** means the link succeeded but produced different bytes. Inspect
  that case before removing a dependency.

The audit covers explicit repository inputs from the build inventory. A
successful omission test does not establish that a runtime DLL can be deleted.

## Compression and PNG sources

The client uses both libraries. VMPI includes the rebuilt zlib objects in
its archive and compiles against the same zlib headers. No download is
required during a build. The following SHA-256 values identify the original
source archives, before selecting library files.

| Upstream source | Archive SHA-256 | Included files |
| --- | --- | --- |
| [zlib 1.2.5](https://zlib.net/fossils/zlib-1.2.5.tar.gz) | `6064e52e513facb0fbb7998c6413406cf253cfb986063d68f4771c2bf7a3f958` | [C library and MiniZip sources, headers and license](../../thirdparty/zlib-1.2.5/README) |
| [libpng 1.5.2](https://codeload.github.com/pnggroup/libpng/tar.gz/refs/tags/v1.5.2) | `6b27e93ff12993fc76c6c7bee4f4be49eac71984af55f0dee45ab2b70fa090e7` | [C library, internal headers and license](../../thirdparty/libpng-1.5.2/LICENSE) |

These releases match the versions in the original Win32 archives. The
three headers in `public/libpng` match the upstream public headers and
`scripts/pnglibconf.h.prebuilt` after line ending normalization. The build
uses the portable C implementation of zlib. These are legacy versions for
compatibility testing with trusted content. Review [zlib's archive notice](https://zlib.net/fossils/OBSOLETE.txt)
and [libpng's release information](https://www.libpng.org/pub/png/libpng.html)
before using the build with untrusted files.

## Local prerequisites

Use a short checkout path on 64-bit Windows. The legacy toolchain has path
length and code page limits. The tested setup uses

- Python 3.12 on PATH as `python` and Windows PowerShell.
- Visual Studio 2022 with the MSVC x86/x64 C++ tools. The scripts use
  `vswhere` to locate the compiler for Puzzle Maker and response rules, and the
  librarian and linker for all targets. The x86 tools include `ml.exe` for
  stdcall import names and `dumpbin.exe` for verification.
- Windows 10 SDK version `10.0.19041.0` for TracePerf's x86 headers and
  libraries. Tier0 uses `mc.exe` and `rc.exe` to generate and
  embed its event tracing resources. The build does not register any providers.
- The x86 Visual C++ 2010 compiler and Windows SDK 7.1 headers and libraries.
  Use the extracted SDK layout shown below. Keep all support files, including
  the IDE DLLs, with the compiler.

```text
.build-tools\
  sdk\
    vc_stdx86\Program Files\Microsoft Visual Studio 10.0\
      Common7\IDE\
      VC\bin\cl.exe
      VC\include\
      VC\lib\
    WinSDKBuild\Program Files\Microsoft SDKs\Windows\v7.1\
      Include\
      Lib\
```

You can set `PORTAL2_SDK` to the directory containing `vc_stdx86` and
`WinSDKBuild`. The tool distributions are local and excluded from Git.
The client builds Puzzle Maker entirely from C++. Only the optional
[Puzzle Maker assembly comparison](../../puzzlemaker/README.md#build-and-compare)
uses Zig.

## Generating messages and the Game Coordinator schema

The Win32 build generates these sources in the run's `generated` directory.
It no longer invokes either executable in `gcsdk\bin`. Existing VPC projects
and their binaries remain available.

- The client, server, matchmaking DLLs and Game Coordinator build
  `tools\protoc.exe` from the included Protobuf 2.3.0 sources. It links
  against the same run's `libprotobuf.lib`. Matchmaking needs two message
  definitions. The client, server and coordinator also use
  `base_gcmessages.proto`. The Win32 manifest sets
  `PORTAL2_PROTOC_LEGACY_WARNINGS` to preserve the bundled compiler's warning
  directives and generated line numbers. All six C++ outputs match the
  bundled compiler byte for byte. Use `build_all.bat --target protoc` to
  build just the compiler and its library.
- For `gc`, `gc_schema.py` reads `portal2_gcschema.sch` and its shared economy
  and base includes in declaration order. It implements the directives used
  by these files. Unsupported directives fail during generation or
  `--check --target gc`. This generator is specific to the Portal 2 Game
  Coordinator. Other schema formats, including `.schproj2`, are outside
  its scope.
- Each selected VScript file is embedded as bytes with a terminating zero.

The schema regression test compares generated code against hashes of the
legacy compiler's output after removing comments, blank lines and outer
whitespace. Review changes to table and field IDs before updating these
hashes, since the ordering affects compatibility.

## Options and outputs

```powershell
.\build_all.bat --target engine
.\build_all.bat --target portal2 --target launcher
.\build_all.bat --target matchmaking --target matchmaking_ds --target gc
.\build_all.bat --target server --target client --jobs 8
.\build_all.bat --target srcds --target dedicated --target adminserver --target shaderapiempty
.\build_all.bat --target soundsystem --target vaudio_miles --target vaudio_speex
.\build_all.bat --target vbsp --target vvis --target vvis_dll --target vrad --target vrad_dll
.\build_all.bat --target resourcefile --target vbsp2lib
```

- `--check` checks the primary tools, manifest sources and library files for
  the selected targets. It skips compilation and cannot catch missing headers
  included indirectly by C++ sources.
- `--jobs` sets the parallel compile limit for manifest sources. It defaults
  to the smaller of 12 and the logical processor count.
- Every run starts in a new `out\win32\<run>` directory. Allow about 2.5 GiB
  per full build. The console prints the path. Only a successful build of all
  50 default runtime products and both standalone libraries updates
  `out\win32\latest.txt`. To find the last full build,
  run

```powershell
$build = Join-Path .\out\win32 (Get-Content .\out\win32\latest.txt -Raw).Trim()
Get-ChildItem "$build\*.exe", "$build\bin", "$build\portal2\bin", "$build\portal2\bin\gc" -File
```

Each run keeps `lib\`, `generated\` and per-project directories with build
logs and intermediates. The manifest-based linker writes PDB, map and
response files in each project directory. Failed runs keep their logs. Older run directories can be
removed when no longer needed.

The default build includes two standalone static libraries. `resourcefile.lib`
handles resource streams and block lookup. `vbsp2lib.lib` provides map geometry
and BSP serialization. The last example builds just these archives in the
run's `lib` directory. Either target can also be selected individually. The
installed comparison looks for them in `lib\public`. No current game or tool
target links them.

The map tool launchers load their corresponding worker DLLs. Select both
`vvis` and `vvis_dll`, or both `vrad` and `vrad_dll`, for partial builds.
Running the tools still requires runtime dependencies and game content.
The dedicated launcher belongs alongside the game's `bin` and `portal2`
directories. A partial build includes the requested targets and their
dependencies, including Tier0 and VStdLib DLLs when their import libraries
are required. It does not stage a runnable server or copy game content.

## Optional MFC file dialog

Install the x86 MFC and ATL components for the VS 2022 toolset, including
the multibyte libraries. The build looks for `include\afx.h` and
`lib\x86\nafxcw.lib` under `PORTAL2_MFC`, then under the local
`.build-tools\atlmfc` directory if available, otherwise in the toolset's
`atlmfc` directory. An explicit `PORTAL2_MFC` overrides both defaults.

```powershell
.\build_all.bat --target filesystemopendialog
.\build_all.bat --with-mfc --with-physics
```

The first command builds the dialog and its JPEG library. The dialog uses
`jpeglib_mfc.lib` compiled with MSVC 2022. The engine and client use
`jpeglib.lib` compiled with Visual C++ 2010. Both use the same source list
and each links against its consumer's C runtime. The second command
builds 52 executables and DLLs with VPhysics and the MFC dialog. Adding
`--with-dxvk` brings the total to 53, excluding the build tool.

## Optional VPhysics build

The compatibility wrapper uses a [pinned source subset](../../thirdparty/source-engine-vphysics/README.md)
included in this repository. It needs the Windows 10 SDK version
`10.0.19041.0` and VS 2022 C++ tools. A sibling checkout is optional.

```powershell
.\build_all.bat --check --with-physics
.\build_all.bat --with-physics
.\build_all.bat --target vphysics
```

The second command includes the default targets. The third builds just
VPhysics and its dependencies. Both rebuild the five IVP and Havok libraries
with MSVC 2022. The wrapper script patches copies of the included sources
inside the run folder and enables Portal collision, dynamics and prediction.
Tier0 and VStdLib import libraries come from the same run.

For development against a different compatible tree, set
`PORTAL2_SOURCE_ENGINE` to its root. The standalone PowerShell wrapper
also accepts `-SourceEngineRoot`, which takes precedence. Clear the variable
to return to the included sources. The original interface layouts matter
to the patch scripts. A newer revision may require changes.

To test a partial build without a game installation, pass its printed output
directory to the module suite. For example, from the repository root run

```powershell
python -B devtools\win32\test_modules.py --physics-only --run "out\win32\<run>"
```

The suite compiles three probes and loads the run's VPhysics, Tier0 and
VStdLib DLLs from an isolated directory. It checks collision, packed descriptor
round trips, dynamics and prediction replay. The dynamics probe holds a
stationary object for 8.5 simulated seconds, moves its target by 70 units,
and verifies that the object follows and can sleep after velocity writes stop.
For a separate comparison
against the Steam DLL, use `vphysics\build_legacy_wrapper.ps1 -PortalPrediction`
with a local development installation containing the runtime and import libraries.

## Local tests

Run the dependency and inventory tests at any time. Run the module tests after a full build.

```powershell
python -B devtools\win32\test_build.py
python -B devtools\win32\test_inventory.py
python -B devtools\win32\test_gc_schema.py
python -B devtools\win32\test_remix.py
python -B devtools\win32\test_modules.py
```

The module tests compile seven small programs in the latest full build directory
and run the three additional physics probes when VPhysics is present.
They also use the rebuilt compiler to generate a fixed Protobuf message and
compare both output hashes with the bundled compiler's results.
Use `--codecs-only` to check streaming compression, CRC-32 and an RGBA PNG
round trip without the game or Steam. This also works with a partial client build.
Use `--run <directory>` to select another full build. The tests copy
`C:\Portal2\bin\steam_api.dll` into their working directory to load the
client matchmaking DLL. Use `--steam-api <file>` to supply a different path.
They check the names imported by the linked products against the seven external
DLL manifests, check player counts and event delivery in both matchmaking DLLs, load
the Game Coordinator interface twice and exercise the SDK's JSON handling.
They also check a generated Protobuf message's descriptor, binary serialization
and handling of truncated data using the newly compiled runtime.
The graphics tests decode compressed blocks to check colors, alpha and normal
channel order, exercise Direct3D math and compile a pixel shader. The TrackIR
test simulates a driver to check setup, data transfer and cleanup. Testing
physical tracking requires a device.
The tool library test checks resource block lookup after relocation, polygon
clipping, plane reuse and vertex welding.
These checks run locally without joining a match or contacting a live coordinator.

## Checking the inventory

Every successful run writes `Build inventory.csv` in its output directory.
Filter **Kind** for built DLLs, EXEs, build tools, import libraries, static
libraries or precompiled inputs. The installed comparison skips build tools.
Output paths are relative to the run. Precompiled paths are relative
to the checkout and cover explicit repository libraries in the manifests.
The list excludes system and compiler libraries.

To compare installed binaries during a build, specify both game directories.
To repeat the comparison for the last full build without compiling, use the
second command. It defaults to the same two directories shown here.

```powershell
.\build_all.bat --game-dir C:\Portal2 --steam-dir "C:\Program Files (x86)\Steam\steamapps\common\Portal 2"
python devtools\win32\inventory.py
```

The comparison writes `Installed binaries.csv` beside the build inventory.
It scans DLLs, EXEs and LIBs in the game root and under `bin`, `portal2\bin`,
`dx9sdk\lib` and `lib`. **Installed status** compares the local and Steam files by SHA-256.
**Matches build** compares the local file with this run's recorded output hash.
A blank indicates the run did not build that file. A mismatch alone cannot
identify who compiled a file. Build paths and timestamps can change hashes.
Use `--run <directory>` with `inventory.py` for a partial or older build that
has an inventory. Neither report replaces files in the game directories.

## Updating the manifests

The JSON lists are the build inputs. Source order determines object order at
link time. Paths are relative to the repository root. An `@` prefix selects a
generated source or a library built during the same run. Add a source to each
target that compiles it, using a unique object basename within that target.
Leave the mode blank for ordinary compilation. Use `create:header.h` once
and `use:header.h` for files sharing that precompiled header. The engine also
uses `/EHa` for structured exceptions and `windows-sdk` for the one audio
source that requires Windows SDK headers ahead of DirectX 9.
