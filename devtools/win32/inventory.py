"""Record actual Win32 build outputs and SHA-256 hashes."""
import csv
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REPORT = "Build inventory.csv"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_build(out, targets, specs, static):
    # Use only the requested products, never intermediate libraries or old runs.
    rows = []
    for name in targets:
        folder = "portal2/bin" if name in ("client", "server") else "bin"
        rows.append(("Built DLL", f"{folder}/{name}.dll", name))
        rows.append(("Import library", f"lib/{name}.lib", name))
    for filename in sorted(static):
        rows.append(("Static library", f"lib/{filename}", Path(filename).stem))

    inputs = {}
    for name, spec in specs.items():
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
