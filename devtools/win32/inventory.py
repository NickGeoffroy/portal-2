"""Record actual Win32 build outputs and compare installed binaries by SHA-256."""
import argparse
import csv
import hashlib
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
RUNS = ROOT / "out/win32"
REPORT = "Build inventory.csv"
COMMON_LIBS = {"binkw32.lib", "mss32.lib", "bzip2.lib", "blobulator.lib", "jpeglib.lib", "jpeglib_mfc.lib",
               "ivp_physics.lib", "ivp_compactbuilder.lib", "havana_constraints.lib",
               "hk_math.lib", "hk_base.lib"}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def product_path(name, spec):
    folder = spec.get("output_dir", "portal2/bin" if name in ("client", "server") else "bin")
    return Path(folder) / (name + (".exe" if spec.get("executable") else ".dll"))


def write_build(out, targets, specs, static):
    # Use only the requested products, never intermediate libraries or old runs.
    rows = []
    for name in targets:
        executable = specs[name].get("executable", False)
        kind = "Built EXE" if executable else "Built DLL"
        if specs[name].get("output_dir") == "tools":
            kind = "Build tool"
        rows.append((kind, product_path(name, specs[name]).as_posix(), name))
        if not executable or (out / "lib" / f"{name}.lib").is_file():
            rows.append(("Import library", f"lib/{name}.lib", name))
    for filename in sorted(static):
        rows.append(("Static library", f"lib/{filename}", Path(filename).stem))

    inputs = {}
    for name, spec in specs.items():
        if "imports" in spec and name not in targets:
            rows.append(("Import library", f"lib/{name}.lib", name))
        for path in spec.get("libraries", []):
            if not path.startswith("@"):
                inputs.setdefault(path, []).append(name)
    rows += [("Precompiled input", path, ", ".join(users)) for path, users in sorted(inputs.items())]

    report = out / REPORT
    with report.open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["Kind", "Path", "Targets", "Bytes", "SHA256"])
        for kind, path, users in rows:
            file = (ROOT if kind == "Precompiled input" else out) / path
            writer.writerow([kind, path, users, file.stat().st_size, digest(file)])
    print(f"Build inventory written to {report}")


def binaries(root):
    # Restrict the comparison to runtime and library locations, skipping backups.
    files = list(root.glob("*.*"))
    for folder in ("bin", "portal2/bin", "lib", "dx9sdk/lib"):
        files.extend((root / folder).rglob("*"))
    return {p.relative_to(root).as_posix().lower(): p for p in files
            if p.suffix.lower() in (".dll", ".exe", ".lib") and p.is_file()}


def compare(out, game, steam):
    for directory in (game, steam):
        if not (directory / "portal2.exe").is_file():
            raise ValueError(f"Expected a Portal 2 installation in {directory}")
    if game.samefile(steam):
        raise ValueError("Select two distinct game directories")

    built = {}
    with (out / REPORT).open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row["Kind"] in ("Precompiled input", "Build tool"):
                continue
            path = row["Path"].lower()
            if path.startswith("lib/"):
                folder = "common" if Path(path).name in COMMON_LIBS else "public"
                if path == "lib/lzma.lib":
                    folder = "common/vc8"
                elif path in ("lib/zlib.lib", "lib/libpng.lib"):
                    folder = "win32/release"
                if path in ("lib/d3d9.lib", "lib/d3dx9_43.lib"):
                    path = "dx9sdk/" + path
                else:
                    path = f"lib/{folder}/{Path(path).name}"
            built[path] = row["SHA256"]

    local = binaries(game)
    original = binaries(steam)
    report = out / "Installed binaries.csv"
    with report.open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["Path", "Installed status", "Matches build", "Installed SHA256",
                         "Steam SHA256", "Build SHA256"])
        for path in sorted(local.keys() | original.keys() | built.keys()):
            installed = digest(local[path]) if path in local else ""
            reference = digest(original[path]) if path in original else ""
            if not installed:
                status = "Missing locally"
            elif not reference:
                status = "Local only"
            elif installed == reference:
                status = "Steam default"
            else:
                status = "Different from Steam"
            match = ""
            if path in built:
                match = "Yes" if installed == built[path] else "No"
            writer.writerow([path, status, match, installed, reference, built.get(path, "")])
    print(f"Installed comparison written to {report}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dir", type=Path, default=Path(r"C:\Portal2"))
    parser.add_argument("--steam-dir", type=Path,
                        default=Path(r"C:\Program Files (x86)\Steam\steamapps\common\Portal 2"))
    parser.add_argument("--run", type=Path, help="build directory, defaults to the last full build")
    args = parser.parse_args()
    try:
        run = args.run or RUNS / (RUNS / "latest.txt").read_text(encoding="ascii").strip()
        compare(run, args.game_dir, args.steam_dir)
    except (OSError, ValueError) as error:
        sys.exit(f"Comparison failed: {error}")
