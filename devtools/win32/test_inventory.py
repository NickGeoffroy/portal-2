import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import inventory


def read_rows(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return {row["Path"]: row for row in csv.DictReader(stream)}


def put(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


class InventoryTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.out, self.game, self.steam = (root / s for s in ("run", "local", "steam"))
        for folder in (self.game, self.steam):
            put(folder / "portal2.exe", b"baseline")
        put(self.out / "portal2/bin/client.dll", b"fresh")
        put(self.out / "lib/client.lib", b"import")
        put(self.out / "lib/bzip2.lib", b"static")
        put(root / "lib/public/tier0.lib", b"supplied")
        specs = {"client": {"libraries": ["@bzip2.lib", "lib/public/tier0.lib"]}}
        with patch.object(inventory, "ROOT", root):
            inventory.write_build(self.out, ["client"], specs, ["bzip2.lib"])

    def test_partial_run(self):
        rows = read_rows(self.out / inventory.REPORT)
        self.assertEqual(len(rows), 4)
        self.assertEqual(rows["portal2/bin/client.dll"]["Kind"], "Built DLL")
        self.assertEqual(rows["lib/public/tier0.lib"]["Kind"], "Precompiled input")
        self.assertEqual(rows["lib/client.lib"]["Kind"], "Import library")
        self.assertEqual(rows["lib/bzip2.lib"]["Kind"], "Static library")


if __name__ == "__main__":
    unittest.main()
