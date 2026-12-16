from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent / "remix"))
import retarget_markers


class RetargetMarkersTest(unittest.TestCase):
    # Marker 0 and marker 102: the names in p2-rtx-base-mod, and the names that
    # Remix 1.6.1 gave the same quads in a capture of this build.
    KNOWN = {b"mesh_CD3AC707D0042E79": b"mesh_22BB026016E147BA",
             b"mesh_1E4506B16AB0F103": b"mesh_F1C4C3D6AC55986E"}

    def test_renames_match_the_hashes_remix_reported(self):
        pairs = retarget_markers.renames()
        self.assertEqual(256, len(pairs))
        for fork, stock in self.KNOWN.items():
            self.assertEqual(stock, pairs[fork])

    def test_retarget_rewrites_layers_and_reverts(self):
        text = b'over "mesh_CD3AC707D0042E79" {}\nover "mesh_1E4506B16AB0F103" {}\nover "mesh_0000000000000001" {}\n'
        with TemporaryDirectory() as folder:
            layer = Path(folder, "mod", "comp.usda")
            layer.parent.mkdir()
            layer.write_bytes(text)
            Path(folder, "mod", "other.txt").write_bytes(text)
            self.assertEqual((1, 2), retarget_markers.retarget(folder))
            self.assertIn(b"mesh_22BB026016E147BA", layer.read_bytes())
            self.assertIn(b"mesh_0000000000000001", layer.read_bytes())
            self.assertEqual((0, 0), retarget_markers.retarget(folder))
            self.assertEqual((1, 2), retarget_markers.retarget(folder, revert=True))
            self.assertEqual(text, layer.read_bytes())
            self.assertEqual(text, Path(folder, "mod", "other.txt").read_bytes())


if __name__ == "__main__":
    unittest.main()
