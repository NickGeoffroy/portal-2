"""Build an original editor axis marker for generic_actor in a staging game directory."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def write_marker(stream):
    print('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend', file=stream)
    print('triangles', file=stream)
    # The existing editor/axis_helper texture has vertical red, green and blue bands.
    for axis, u in enumerate((0.16, 0.5, 0.84)):
        def vertex(length, y, z):
            xyz = (length, y, z)
            return xyz[-axis:] + xyz[:-axis]

        def triangle(a, b, c):
            ab = [y - x for x, y in zip(a, b)]
            ac = [z - x for x, z in zip(a, c)]
            normal = [ab[i - 2] * ac[i - 1] - ab[i - 1] * ac[i - 2] for i in range(3)]
            length = sum(n * n for n in normal) ** 0.5
            print('axis_helper', file=stream)
            # SMD faces use clockwise winding.
            for point in (a, c, b):
                print(0, *point, *(n / length for n in normal), u, 0.5, file=stream)

        def ring(x, radius):
            return [vertex(x, y * radius, z * radius)
                    for y, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]

        base, shaft, head = ring(0, 1), ring(12, 1), ring(12, 2)
        for i in range(4):
            j = (i + 1) % 4
            triangle(base[i], base[j], shaft[j])
            triangle(base[i], shaft[j], shaft[i])
            triangle(head[i], head[j], vertex(17, 0, 0))
            triangle(head[i], shaft[i], shaft[j])
            triangle(head[i], shaft[j], head[j])
        triangle(base[0], base[2], base[1])
        triangle(base[0], base[3], base[2])
    print('end', file=stream)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('studiomdl', type=Path)
    parser.add_argument('stage', type=Path, help='New directory for compiled model files')
    args = parser.parse_args()
    compiler = args.studiomdl.resolve(strict=True)
    stage = args.stage.resolve()
    stage.mkdir(parents=True)
    (stage / 'gameinfo.txt').write_text(
        '"GameInfo"\n{\n game "Axis marker"\n FileSystem\n {\n  SteamAppId 620\n'
        '  SearchPaths\n  {\n   Game |gameinfo_path|.\n  }\n }\n}\n', encoding='ascii')
    with tempfile.TemporaryDirectory() as work:
        with (Path(work) / 'marker.smd').open('w', encoding='ascii') as stream:
            write_marker(stream)
        (Path(work) / 'marker.qc').write_text(
            '$modelname "editor/axis_helper_thick.mdl"\n$cdmaterials "editor/"\n'
            '$body "axis" "marker.smd"\n$sequence "idle" "marker.smd" ACT_IDLE 1 loop\n',
            encoding='ascii')
        subprocess.run([compiler, '-nop4', '-game', stage, 'marker.qc'], cwd=work, check=True)
    model = stage / 'models/editor/axis_helper_thick.mdl'
    if b'ACT_IDLE\x00' not in model.read_bytes():
        raise RuntimeError('Missing idle activity')
    for suffix in ('.vvd', '.dx90.vtx'):
        if not model.with_suffix(suffix).stat().st_size:
            raise RuntimeError(f'Empty model companion {suffix}')


if __name__ == '__main__':
    main()
