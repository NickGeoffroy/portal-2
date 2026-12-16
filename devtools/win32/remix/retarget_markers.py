"""Make the marker meshes of an installed p2-rtx Remix mod match the stock RTX Remix runtime.

RTX Remix names a mesh by (geometry hash XOR material hash). The p2-rtx runtime fork lets
the game set the material hash of a marker quad to 100 + marker index. The stock runtime
uses the hash of the bound texture (white.dds) instead, so it gives every marker another
mesh name and the lights that the mod hangs on the markers never appear.

This rewrites the mesh names in the mod's .usda layers from the fork's hash to the stock
hash. Run it again after you update the mod. Use --revert to put the fork's names back.
"""
import argparse
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
WHITE_TEXTURE_HASH = 0xEF81C567C6E569A7  # stock runtime's hash of textures/white.dds
FORK_HASH_BASE = 100  # p2-rtx sets render state 150 to 100 + marker index


def renames(revert=False):
    """Map each marker's mesh name on the fork to its name on the stock runtime."""
    lines = (HERE / "marker_hashes.txt").read_text(encoding="ascii").splitlines()
    hashes = [int(line, 16) for line in lines if line and not line.startswith("#")]
    pairs = {}
    for index, geometry in enumerate(hashes):
        fork = f"mesh_{geometry ^ (FORK_HASH_BASE + index):016X}".encode()
        stock = f"mesh_{geometry ^ WHITE_TEXTURE_HASH:016X}".encode()
        pairs[stock if revert else fork] = fork if revert else stock
    return pairs


def retarget(mods, revert=False):
    """Rewrite every .usda layer below mods. Returns (files changed, names changed)."""
    pairs = renames(revert)
    files = names = 0
    for path in sorted(Path(mods).rglob("*.usda")):
        data = path.read_bytes()
        found = [old for old in pairs if old in data]
        if not found:
            continue
        for old in found:
            names += data.count(old)
            data = data.replace(old, pairs[old])
        path.write_bytes(data)
        files += 1
    return files, names


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("mods", type=Path, help=r"the mods folder, such as C:\Portal2\rtx-remix\mods")
    parser.add_argument("--revert", action="store_true", help="put the names of the p2-rtx fork back")
    args = parser.parse_args(argv)
    if not args.mods.is_dir():
        parser.error(f"{args.mods} is not a folder")
    files, names = retarget(args.mods, args.revert)
    print(f"Renamed {names} marker mesh reference(s) in {files} layer(s) below {args.mods}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
