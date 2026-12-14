"""Replay a trusted local Win32 build with one precompiled input omitted at a time."""
import argparse
import csv
import os
from pathlib import Path
import re
import subprocess
import sys
from uuid import uuid4

import build
import inventory


def replay(options, work, replacements):
    """Keep inputs absolute and redirect every generated file to the audit folder."""
    result = []
    product = None
    pending = set(replacements)
    for arg in options:
        output = re.fullmatch(r'/(OUT|MAP|IMPLIB|PDB):"(.+)"', arg, re.I)
        if output:
            path = work / Path(output[2]).name
            arg = f'/{output[1]}:"{path}"'
            if output[1].upper() == "OUT":
                product = path
        elif arg.startswith('"'):
            path = Path(arg.strip('"'))
            if path in replacements:
                pending.discard(path)
                replacement = replacements[path]
                if replacement is None:
                    continue
                arg = f'"{replacement}"'
        if arg == "/DEBUG":
            # Keep timestamps and PDB identities out of binary comparisons.
            arg = "/DEBUG:NONE"
        result.append(arg)
    if pending or not product:
        raise ValueError(f"Unexpected build response file for {work.name}, missing {pending or '/OUT'}")
    return product, result


def invoke(tool, args, folder, tag, env):
    rsp = folder / (tag + ".rsp")
    log = folder / (tag + ".log")
    rsp.write_text("\n".join(args) + "\n", encoding="mbcs")
    with log.open("wb") as stream:
        result = subprocess.run([tool, "@" + str(rsp)], cwd=folder, env=env,
                                stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        errors = log.read_text(encoding="mbcs", errors="replace").splitlines()
        missing = [line for line in errors if re.search(r"error LNK(2001|2019):", line)]
        if missing and result.returncode == 1120:
            return missing[0]
        raise RuntimeError(f"Tool failed, see {log}")
    return ""


def audit(out):
    tools = build.find_tools()
    env = os.environ.copy()
    env["LIB"] = f"{build.VC / 'lib'};{build.WIN / 'Lib'}"
    work = out / ("library-audit-" + uuid4().hex[:8])
    work.mkdir()
    with (out / inventory.REPORT).open(encoding="utf-8-sig", newline="") as stream:
        inputs = [row for row in csv.DictReader(stream) if row["Kind"] == "Precompiled input"]
    if not inputs:
        print("No precompiled repository libraries in this build. No omission tests needed.")
    links = {f.parent.name: f.read_text(encoding="mbcs").splitlines()
             for f in out.glob("*/link.rsp")}
    baselines = {}
    rows = []
    for row in inputs:
        lib = inventory.ROOT / row["Path"]
        if inventory.digest(lib) != row["SHA256"]:
            raise ValueError(f"Input has changed since this build: {lib}")
        for owner in row["Targets"].split(", "):
            original, replacement = lib, None
            archive = out / owner / "archive.rsp"
            if archive.is_file():
                # Embedded libraries must be removed before relinking the final DLLs.
                folder = work / owner / lib.stem
                folder.mkdir(parents=True)
                original = out / "lib" / (owner + ".lib")
                replacement, args = replay(archive.read_text(encoding="mbcs").splitlines(),
                                           folder, {lib: None})
                invoke(tools / "lib.exe", args, folder, "archive", env)
                targets = [name for name, args in links.items() if f'"{original}"' in args]
                if not targets:
                    raise ValueError(f"No link response file consumes {original}")
            else:
                targets = ["launcher_main" if owner == "portal2" else owner]
            for name in targets:
                folder = work / name
                folder.mkdir(exist_ok=True)
                if name not in baselines:
                    product, args = replay(links[name], folder, {})
                    error = invoke(tools / "link.exe", ["/Brepro", *args], folder, "baseline", env)
                    if error:
                        raise RuntimeError(f"Baseline failed for {name}: {error}")
                    baselines[name] = inventory.digest(product)
                product, args = replay(links[name], folder, {original: replacement})
                error = invoke(tools / "link.exe", ["/Brepro", *args, "/NODEFAULTLIB:" + lib.name],
                               folder, "without-" + lib.stem, env)
                if error:
                    status = "Required"
                elif inventory.digest(product) == baselines[name]:
                    status = "Identical"
                else:
                    status = "Changed"
                rows.append([row["Path"], owner, product.name, status, error])
                print(f"{lib.name} -> {product.name}: {status}")
    report = work / "Library usage.csv"
    with report.open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["Precompiled input", "Direct consumer", "Product", "Without input", "First error"])
        writer.writerows(rows)
    print(f"Report written to {report}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", type=Path, help="build directory, defaults to the latest full build")
    args = parser.parse_args()
    try:
        folder = args.run or build.OUT / (build.OUT / "latest.txt").read_text(encoding="ascii").strip()
        audit(folder.resolve())
    except (OSError, KeyError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(f"Library audit failed: {error}")
