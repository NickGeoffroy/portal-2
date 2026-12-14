from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import build
import gc_schema


class SchemaTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.source = self.folder / "portal2" / "test.sch"
        self.source.parent.mkdir()

    def test_portal2_schema_matches_legacy_generator(self):
        # Hash the original SchemaCompiler output without machine paths, timestamps,
        # comments, blank lines or indentation. Table and field order are part of the ABI.
        expected = {
            "h": "6022cc0ed089247a8989873f7b8ff845750947bc93d4badee851f5f40607cb25",
            "cpp": "61f6c5beeed084fd0755bfff4ca33c352004f2ef03c8d94693cf6def6ef6961e",
        }
        gc_schema.generate(build.GC_SCHEMA, self.folder)
        for suffix, digest in expected.items():
            text = (self.folder / f"portal2_gcschema.{suffix}").read_text(encoding="utf-8")
            lines = [line.partition("//")[0].strip() for line in text.splitlines()]
            code = "\n".join(line for line in lines if line)
            self.assertEqual(sha256(code.encode()).hexdigest(), digest, suffix)

    def test_included_table_precedes_local_table(self):
        shared = self.folder / "base.sch"
        shared.write_text("START_TABLE(k_ESchemaCatalogMain, Shared, TABLE_PROP_NORMAL)\n"
                          "MEM_FIELD_VAR_CHAR_LEN(name, Name, 20)\nEND_TABLE\n")
        self.source.write_text('START_SCHEMA(GC, cbase.h)\nINCLUDE_SCHEMA("..\\base.sch")\n'
                               "START_TABLE(k_ESchemaCatalogMain, Local, TABLE_PROP_NORMAL)\n"
                               "MEM_FIELD_INT(id, ID, uint32)\nPRIMARY_KEY_CLUSTERED(80, id)\nEND_TABLE\n")
        gc_schema.generate(self.source, self.folder)
        cpp = (self.folder / "portal2_gcschema.cpp").read_text()
        self.assertIn("CSchShared::k_iTable = 0;", cpp)
        self.assertIn("CSchLocal::k_iTable = 1;", cpp)
        self.assertEqual(cpp.count("DoInit();"), 1)
        self.assertIn('pSchema->PrimaryKey( true, 80, "id" )', cpp)

    def test_bad_directives_report_location(self):
        for line in ("UNSUPPORTED(id)", "MEM_FIELD_INT(other, Other, uint128)",
                     "PRIMARY_KEY_CLUSTERED(80, missing)", "MEM_FIELD_INT(id, ID, uint32)",
                     "MEM_FIELD_INT(bad, ID, )", "END_TABLE()"):
            with self.subTest(line=line):
                self.source.write_text("START_SCHEMA(GC, cbase.h)\n"
                                       "START_TABLE(k_ESchemaCatalogMain, Test, TABLE_PROP_NORMAL)\n"
                                       "MEM_FIELD_INT(id, ID, uint32)\n" + line + "\nEND_TABLE\n")
                with self.assertRaisesRegex(ValueError, r"test\.sch:4:"):
                    gc_schema.parse(self.source)

    def test_cycle_and_unclosed_table(self):
        self.source.write_text('INCLUDE_SCHEMA("test.sch")\n')
        with self.assertRaisesRegex(ValueError, "duplicate or invalid schema include"):
            gc_schema.parse(self.source)
        self.source.write_text("START_TABLE(k_ESchemaCatalogMain, Test, TABLE_PROP_NORMAL)\n")
        with self.assertRaisesRegex(ValueError, "missing END_TABLE for Test"):
            gc_schema.parse(self.source)


if __name__ == "__main__":
    unittest.main()
