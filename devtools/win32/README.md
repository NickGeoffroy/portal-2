# Win32 core build

From the repository root in PowerShell, run

```powershell
.\build_all.bat --check
.\build_all.bat
```

The default build creates 22 DLLs, three map executables and the bitmap,
bzip2, response runtime, VMPI and Puzzle Maker libraries.
Other dependencies include precompiled libraries from
the repository. The command leaves the installed game untouched. It builds
`launcher.dll` but still requires an existing game executable and assets to play.

| Output directory | Targets |
| --- | --- |
| `portal2\bin` | client, server |
| `bin` | engine, launcher, filesystem_stdio, datacache, inputsystem, scenefilecache, soundemittersystem, vstdlib |
| `bin` | vgui2, vguimatsurface, studiorender, materialsystem, shaderapidx9, stdshader_dbg, stdshader_dx9 |
| `bin` | tier0, vscript, serverbrowser, vrad_dll, vvis_dll |
| `bin` | vbsp.exe, vvis.exe, vrad.exe |
| `bin` | vphysics (optional) |

## Local prerequisites

Use a short checkout path on 64-bit Windows. The legacy toolchain has path
length and code page limits. The tested setup uses

- Python 3.12 on PATH as `python` and Windows PowerShell.
- Visual Studio 2022 with the MSVC x86/x64 C++ tools. The scripts use
  `vswhere` to locate the compiler for Puzzle Maker and response rules, and the
  librarian and linker for all targets.
- Windows 10 SDK x86 tools. Tier0 uses `mc.exe` and `rc.exe` to generate and
  embed its event tracing resources. The build does not register any providers.
- The x86 Visual C++ 2010 compiler and Windows SDK 7.1 headers and libraries.
  Use the extracted SDK layout shown below. Keep all support files, including
  the IDE DLLs, with the compiler.
- Zig 0.13.0 with its distribution files for the four Puzzle Maker assembly
  sources. Only the client needs Zig.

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
  zig\zig.exe
  zig\lib\
```

You can set `PORTAL2_SDK` to the directory containing `vc_stdx86` and
`WinSDKBuild`, and `PORTAL2_ZIG` to the full path of `zig.exe`. The tool
distributions are local and excluded from Git. The build uses the repository's
`gcsdk\bin\protoc.exe` to generate the message sources. It embeds each
selected VScript file as bytes with a terminating zero.

## Options and outputs

```powershell
.\build_all.bat --target engine
.\build_all.bat --target server --target client --jobs 8
.\build_all.bat --target vbsp --target vvis --target vvis_dll --target vrad --target vrad_dll
```

- `--check` checks the primary tools, manifest sources and library files for
  the selected targets. It skips compilation and cannot catch missing headers
  included indirectly by C++ sources.
- `--jobs` sets the VC10 parallel compile limit, which defaults to the smaller
  of 12 and the logical processor count.
- Every run starts in a new `out\win32\<run>` directory. Allow about 2 GiB
  per full build. The console prints the path. Only a successful build of all
  25 default targets updates `out\win32\latest.txt`. To find the last full build,
  run

```powershell
$build = Join-Path .\out\win32 (Get-Content .\out\win32\latest.txt -Raw).Trim()
Get-ChildItem "$build\bin", "$build\portal2\bin" -File
```

Each run keeps `lib\`, `generated\` and per-project directories with build
logs and intermediates. Each DLL's project directory contains its PDB, map
and response files. Failed runs keep their logs. Older run directories can be
removed when no longer needed.

The map tool launchers load their corresponding worker DLLs. Select both
`vvis` and `vvis_dll`, or both `vrad` and `vrad_dll`, for partial builds.
Running the tools still requires runtime dependencies and game content.

## Optional VPhysics build

The original Portal 2 wrapper is incomplete. The compatibility build uses
wrapper, Tier1 and math sources from a separate `..\source-engine` checkout.
Set `PORTAL2_SOURCE_ENGINE` to its root if it lives elsewhere. Install the
Windows 10 SDK version `10.0.19041.0` alongside the VS 2022 C++ tools.

```powershell
.\build_all.bat --check --with-physics
.\build_all.bat --with-physics
.\build_all.bat --target vphysics
```

The second command includes the default targets. The third builds just
VPhysics and its dependencies. Both rebuild the five IVP and Havok libraries
from this checkout with MSVC 2022. The wrapper script patches copies of the
external sources inside the run folder and enables Portal collision, dynamics
and prediction. This build-only path uses the repository's Tier0 and VStdLib
import libraries and skips the standalone wrapper script's game-based probes.

## Checking the inventory

Every successful run writes `Build inventory.csv` in its output directory.
Filter **Kind** for built DLLs, EXEs, import libraries, static libraries or precompiled
inputs. Output paths are relative to the run. Precompiled paths are relative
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
It scans DLLs, EXEs and LIBs in the game root and under `bin`, `portal2\bin`
and `lib`. **Installed status** compares the local and Steam files by SHA-256.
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
