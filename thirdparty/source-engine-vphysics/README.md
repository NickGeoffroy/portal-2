# Source Engine files for the Win32 VPhysics wrapper

These files come from [nillerusr/source-engine at 9f9a2053](https://github.com/nillerusr/source-engine/commit/9f9a2053b7a449ec8389c3eeaad693aa113396ec).
The snapshot includes 44 C++ translation units, 128 headers, the upstream
[Source 1 SDK license](LICENSE) and [third-party notices](thirdpartylegalnotices.txt).
The upstream files are unmodified. Keep both notices with the source.

The wrapper needs the matching Tier1, math and public interface definitions.
Its PowerShell scripts adapt copies of these files to the Portal 2 ABI under
the build directory. The five underlying IVP and Havok libraries come from
the main project's `ivp` directory.

## Checking the snapshot

`SHA256SUMS` records SHA-256 digests of the upstream Git blobs using LF line
endings. The local Git attributes check them out with CRLF because some
PowerShell patches match multiline strings. Run
`python -B devtools/win32/test_build.py` from the repository root to verify
the contents independently of checkout line endings.

For an update, start from a pinned upstream revision. Review the explicit
source lists and patched inputs in `vphysics/build_legacy_wrapper.ps1` and
the two Portal patch scripts. Use MSVC `/showIncludes` with the standalone
legacy, collision and prediction builds to identify required headers. Include
the original headers for files copied to the patch directory. Check all paths
and hashes against the selected commit, then repeat the
[build and physics probes](../../devtools/win32/README.md#optional-vphysics-build)
before updating the revision and checksums.
