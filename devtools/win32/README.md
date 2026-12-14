# Win32 core build

From the repository root in PowerShell, run

```powershell
.\build_all.bat --check
.\build_all.bat
```

The default build creates `bin\engine.dll`, `portal2\bin\server.dll` and
`portal2\bin\client.dll`. It also builds the bitmap, bzip2, response runtime and
Puzzle Maker libraries. Other dependencies include precompiled libraries from
the repository. This command does not produce a launcher or game assets, install
DLLs, change the Steam installation or start the game.

## Local prerequisites

Use a short checkout path on 64-bit Windows. The legacy toolchain has path
length and code page limits. The tested setup uses

- Python 3.12 on PATH as `python` and Windows PowerShell.
- Visual Studio 2022 with the MSVC x86/x64 C++ tools. The scripts use
  `vswhere` to locate the compiler for Puzzle Maker and response rules, and the
  librarian and linker for all targets.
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
```

- `--check` checks the primary tools, manifest sources and library files for
  the selected targets. It skips compilation and cannot catch missing headers
  included indirectly by C++ sources.
- `--jobs` sets the VC10 parallel compile limit, which defaults to the smaller
  of 12 and the logical processor count.
- Every run starts in a new `out\win32\<run>` directory. Allow about 1.3 GiB
  per full build. The console prints the path. Only a successful build of all
  three targets updates `out\win32\latest.txt`. To find the last full build,
  run

```powershell
$build = Join-Path .\out\win32 (Get-Content .\out\win32\latest.txt -Raw).Trim()
Get-ChildItem "$build\bin", "$build\portal2\bin" -Filter *.dll
```

Each run keeps `lib\`, `generated\` and per-project directories with build
logs and intermediates. Each DLL's project directory contains its PDB, map
and response files. Failed runs keep their logs. Older run directories can be
removed when no longer needed.

## Updating the manifests

The JSON lists are the build inputs. Source order determines object order at
link time. Paths are relative to the repository root. An `@` prefix selects a
generated source or a library built during the same run. Add a source to each
target that compiles it, using a unique object basename within that target.
Leave the mode blank for ordinary compilation. Use `create:header.h` once
and `use:header.h` for files sharing that precompiled header. The engine also
uses `/EHa` for structured exceptions and `windows-sdk` for the one audio
source that requires Windows SDK headers ahead of DirectX 9.
