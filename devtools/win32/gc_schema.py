"""Generate the Portal 2 Game Coordinator records and SQL schema from its .sch files."""
from dataclasses import dataclass, field
from pathlib import Path
import re


INTEGER_BITS = {"uint8": 8, "uint16": 16, "uint32": 32, "uint64": 64, "RTime32": 32}


@dataclass
class Table:
    name: str
    fields: dict[str, str] = field(default_factory=dict)
    indexes: list[str] = field(default_factory=list)
    calls: list[str] = field(default_factory=list)

    @property
    def base(self):
        return "CRecordVar" if "GCSDK::CVarCharField" in self.fields.values() else "CRecordBase"

    def add_field(self, name, kind):
        if name in self.fields:
            raise ValueError(f"duplicate field {name}")
        self.fields[name] = kind

    def add_index(self, name, method, columns, prefix=""):
        if name in self.indexes:
            raise ValueError(f"duplicate index {name}")
        if not columns or any(c not in self.fields for c in columns):
            raise ValueError(f"invalid columns for {name}: {columns}")
        self.indexes.append(name)
        self.calls.append(f'CSch{self.name}::m_n{name}ID = pSchema->{method}( {prefix}"{",".join(columns)}" );')

    def directive(self, op, args):
        match op, args:
            case "MEM_FIELD_INT", [member, column, kind] if kind in INTEGER_BITS:
                self.add_field(member, kind)
                self.calls.append(f'pSchema->AddIntField( "{member}", "{column}", '
                                  f'k_EGCSQLType_int{INTEGER_BITS[kind]}, sizeof( {kind} ) );')
            case "MEM_FIELD_VAR_CHAR_LEN", [member, column, limit]:
                self.add_field(member, "GCSDK::CVarCharField")
                self.calls.append(f'pSchema->AddField( "{member}", "{column}", k_EGCSQLType_String, '
                                  f'sizeof( GCSDK::CVarCharField ), {limit} );')
            case "PRIMARY_KEY_CLUSTERED", [fill, member] if fill.isdecimal():
                self.add_index("PrimaryKey", "PrimaryKey", [member], f"true, {fill}, ")
            case "PRIMARY_KEYS_CLUSTERED", [fill, *columns] if fill.isdecimal():
                self.add_index("PrimaryKey", "PrimaryKeys", columns, f"true, {fill}, ")
            case "PRIMARY_KEYS", columns:
                self.add_index("PrimaryKey", "PrimaryKeys", columns, "false, 0, ")
            case "INDEX_FIELD", [name, member]:
                self.add_index(name, "IndexField", [member], f'"{name}", ')
            case "INDEX_FIELDS" | "UNIQUE_FIELDS", [name, *columns]:
                method = "IndexFields" if op == "INDEX_FIELDS" else "UniqueFields"
                self.add_index(name, method, columns, f'"{name}", ')
            case "CLUSTERED_INDEX_FIELDS", [fill, name, *columns] if fill.isdecimal():
                self.add_index(name, "ClusteredIndexFields", columns, f'{fill}, "{name}", ')
            case "AUTOINCREMENT_FIELD", [member] if member in self.fields:
                self.calls.append(f'pSchema->AutoIncrementField( "{member}" );')
            case "FOREIGN_KEY_CONSTRAINT", [name, column, table, key, delete, update]:
                self.calls.append(f'pSchema->AddFK( "{name}", "{column}", "{table}", "{key}", '
                                  f'{delete}, {update} );')
            case "WIPE_TABLE_BETWEEN_TESTS", [policy]:
                self.calls.append(f"pSchema->SetTestWipePolicy( GCSDK::{policy} );")
            case "ALLOW_WIPE_TABLE_IN_PRODUCTION", ["true" | "false" as allow]:
                self.calls.append(f"pSchema->SetBAllowWipeTableInProd( {allow} );")
            case _:
                raise ValueError(f"unsupported or malformed directive {op}{args}")


def parse(source: Path):
    # Table numbers follow the depth-first include order, including the shared economy tables.
    root = source.resolve().parents[1]
    tables = {}
    seen = set()

    def read(path):
        path = path.resolve()
        if path in seen or not path.is_relative_to(root) or path.suffix != ".sch":
            raise ValueError(f"duplicate or invalid schema include {path}")
        seen.add(path)
        current = None
        for line_no, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
            line = line.partition("//")[0].strip()
            if not line:
                continue
            try:
                if line == "END_TABLE" and current and current.fields:
                    current = None
                    continue
                include = re.fullmatch(r'INCLUDE_SCHEMA\(\s*"([^"]+)"\s*\)', line)
                if include and not current:
                    read(path.parent / include[1].replace("\\", "/"))
                    continue
                call = re.fullmatch(r"(\w+)\(\s*([\w.,:\s]+)\s*\)", line)
                if not call:
                    raise ValueError(f"unexpected statement {line}")
                op = call[1]
                args = [s.strip() for s in call[2].split(",")]
                if op == "START_SCHEMA" and not current and args == ["GC", "cbase.h"]:
                    continue
                if not all(re.fullmatch(r"\w+(?:::\w+)?", s) for s in args):
                    raise ValueError(f"invalid arguments {line}")
                if current:
                    current.directive(op, args)
                elif (op == "START_TABLE" and len(args) == 3 and
                      args[0] == "k_ESchemaCatalogMain" and args[2] == "TABLE_PROP_NORMAL"):
                    if args[1] in tables:
                        raise ValueError(f"duplicate table {args[1]}")
                    current = tables[args[1]] = Table(args[1])
                else:
                    raise ValueError(f"unexpected directive {line}")
            except ValueError as exc:
                raise ValueError(f"{path}:{line_no}: {exc}") from exc
        if current:
            raise ValueError(f"{path}: missing END_TABLE for {current.name}")

    read(source)
    if not tables:
        raise ValueError(f"{source}: empty schema")
    return list(tables.values())


def generate(source: Path, folder: Path):
    tables = parse(source)
    banner = "// Generated from the Portal 2 GC schema. Do not edit."
    header = [banner, "#ifndef PORTAL2_GCSCHEMA_H", "#define PORTAL2_GCSCHEMA_H",
              "#ifdef _WIN32", "#pragma once", "#endif", '#include "gcsdk/gcschema.h"',
              "#pragma pack(push, 1)"]
    cpp = [banner, '#include "cbase.h"', '#include "portal2_gcschema.h"']
    indexes, init, ids = [], [], []
    for number, table in enumerate(tables):
        cls = "CSch" + table.name
        base = table.base
        header.extend(["", f"class {cls} : public GCSDK::{base}", "{", "public:",
                       "    const static int k_iTable;", f"    {cls}();",
                       "    int GetITable() const;", f"    {cls}( const {cls} &that );",
                       f"    void operator=( const {cls} &that );"])
        for member, kind in table.fields.items():
            header.append(f"    {kind} m_{member};")
        if base == "CRecordVar":
            header.append("    GCSDK::VarFieldBlockInfo_t m_VarFieldBlockInfo;")
        for index in table.indexes:
            header.append(f"    static int m_n{index}ID;")
            indexes.append(f"int {cls}::m_n{index}ID;")
        for i, member in enumerate(table.fields):
            header.append(f"    const static int k_iField_{member} = {i};")
        header.extend([f"    const static int k_iFieldMax = {len(table.fields)};", "};"])

        cpp.extend(["", f"{cls}::{cls}()", "{"])
        if base == "CRecordVar":
            cpp.append("    DoInit();")
        cpp.extend(["    memset( PubRecordFixed(), 0, CubRecordFixed() );", "}",
                    f"int {cls}::GetITable() const {{ return k_iTable; }}",
                    f"{cls}::{cls}( const {cls} &that ) {{ *this = that; }}",
                    f"void {cls}::operator=( const {cls} &that ) {{ {base}::operator =( that ); }}"])
        ids.append(f"const int {cls}::k_iTable = {number};")
        init.extend(["", f'pSchema = schemaFull.AddNewSchema( {cls}::k_iTable, '
                     f'GCSDK::k_ESchemaCatalogMain, "{table.name}" );',
                     f"pSchema->EnsureFieldCount( {cls}::k_iFieldMax );",
                     "pSchema->SetReportingInterval( 0 );", *table.calls, "pSchema->CalcOffsets();",
                     f"schemaFull.CheckSchema( pSchema, {cls}::k_iFieldMax, "
                     f"sizeof( {cls} ) - sizeof( GCSDK::{base} ) );", "pSchema->PrepareForUse();"])

    function = "void GenerateIntrinsicSQLSchema( GCSDK::CSchemaFull &schemaFull )"
    namespace = ["", "namespace PORTAL2_GCSCHEMA", "{"]
    header.extend([*namespace, f"const int ITABLE_STATS_BEGIN = {len(tables)};",
                   "const int k_iTableStatsFirst = -1;", "const int k_iTableStatsMax = -1;",
                   "const int NUM_BASE_STATS_TABLES = 0;", f"extern {function};",
                   "}", "#pragma pack(pop)", "#endif"])
    cpp.extend(["", *indexes, *namespace, function, "{", "    GCSDK::CSchema *pSchema;"])
    cpp.extend("    " + s if s else "" for s in init)
    cpp.extend(["    schemaFull.FinishInit();", "}", "}", "", *ids])
    for suffix, lines in (("h", header), ("cpp", cpp)):
        (folder / f"portal2_gcschema.{suffix}").write_text("\n".join(lines) + "\n", encoding="utf-8")
