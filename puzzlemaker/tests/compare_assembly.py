"""Compare original Win32 COFF objects with their assembled replacements.

Run in the build output directory with Python and iced-x86 1.21.
Only supports the section, symbol and relocation types used in these objects.
"""
from pathlib import Path
import re
import struct
import sys
from typing import NamedTuple

from iced_x86 import Decoder, OpKind


class Section(NamedTuple):
    name: str
    size: int
    data: bytes
    relocations: dict
    alignment: int
    symbols: list


class Symbol(NamedTuple):
    name: str
    offset: int
    section: int
    kind: int
    storage: int


class Object:
    def __init__(self, path):
        data = Path(path).read_bytes()
        machine, count, table, total = struct.unpack_from("<HH4xII", data)
        assert machine == 0x14C, path
        self.sections = {}
        self.symbols = {}
        self.fallback = {}
        for i in range(count):
            name, size, raw, rel, num, flags = struct.unpack_from(
                "<8s8xIII4xH2xI", data, 20 + i * 40)
            name = name.rstrip(b"\0").decode()
            if name.startswith(".debug") or name == ".drectve":
                continue
            relocations = {}
            for j in range(num):
                offset, target, kind = struct.unpack_from("<IIH", data, rel + 10 * j)
                assert kind in (6, 20)  # IMAGE_REL_I386_DIR32 or REL32
                relocations[offset] = (target, kind)
            align = max(0, ((flags >> 20) & 15) - 1)
            self.sections[i + 1] = Section(name, size, data[raw:raw + size] if raw else b"",
                                           relocations, 1 << align, [])

        strings = table + 18 * total
        i = 0
        while i < total:
            pos = table + 18 * i
            name, value, section, kind, storage, aux = struct.unpack_from("<8sIhHBB", data, pos)
            if name[:4] == bytes(4):
                start = strings + struct.unpack_from("<I", name, 4)[0]
                name = data[start:data.index(b"\0", start)]
            name = name.rstrip(b"\0").decode("ascii", "replace")
            self.symbols[i] = Symbol(name, value, section, kind, storage)
            if storage == 105:  # MSVC weak externals use the linked destructor variant.
                target, search = struct.unpack_from("<II", data, pos + 18)
                # Current MSVC uses SEARCH_NOLIBRARY for some destructor
                # aliases. The reference uses SEARCH_LIBRARY for those slots.
                if search == 1 and Path(path).name == "editorevents.obj":
                    assert name.startswith("??_EQ") and "Event@@" in name, name
                elif search == 1 and Path(path).name == "puzzlemaker_internal.obj":
                    assert name == "??_ECPuzzleMaker@@UAEPAXI@Z", name
                elif search == 1 and Path(path).name == "editortexture.obj":
                    assert name == "??_ECPuzzleTexture@@UAEPAXI@Z", name
                elif search == 1 and Path(path).name == "editormodelsetup.obj":
                    assert name in {"??_E" + cls + "@@UAEPAXI@Z" for cls in (
                        "IHandleEntity", "IClientUnknown", "CDefaultClientRenderable", "CPuzzleModel")}, name
                else:
                    assert search == 2
                self.fallback[i] = target
            if section in self.sections:
                block = self.sections[section]
                if not (storage == 3 and aux and name == block.name):
                    block.symbols.append(i)
            i += 1 + aux

    def source_name(self, i):
        symbol = self.symbols[self.fallback.get(i, i)]
        if symbol.storage == 3 and symbol.section > 0:
            return f"local_{i}_{symbol.name}"
        return symbol.name

    def public(self):
        return {s.name for s in self.symbols.values()
                if s.storage == 2 and s.section in self.sections}


def decode(section, start, end=None, count=None):
    """Compare operands by instruction index, independent of branch relaxation."""
    decoder = Decoder(32, section.data[start:end], ip=start)
    instructions = []
    offsets = []
    for ins in decoder:
        assert not ins.is_invalid
        fields = decoder.get_constant_offsets(ins)
        refs = []
        for pos, size, field in (
            (fields.displacement_offset, fields.displacement_size, "memory_displacement"),
            (fields.immediate_offset, fields.immediate_size, "immediate32"),
        ):
            offset = ins.ip + pos
            if size != 4 or offset not in section.relocations:
                continue
            offsets.append(offset)
            kind = section.relocations[offset][1]
            if kind == 20:
                field = "near_branch32"
            refs.append(field)
            setattr(ins, field, 0x5BAD0000)
        instructions.append((ins, refs))
        if len(instructions) == count:
            break

    indices = {ins.ip: i for i, (ins, _) in enumerate(instructions)}
    result = []
    for ins, refs in instructions:
        if ins.op0_kind == OpKind.NEAR_BRANCH32 and not refs:
            ins.near_branch32 = indices[ins.near_branch_target]
        text = str(ins).replace("near ptr ", "").replace("short ", "")
        result.append((text.replace("st(0)", "st"), refs))
    return result, indices, decoder.ip, offsets


# These exact definitions moved to mainwindow.cpp. Six setters used to be
# emitted by both the chamber and the editor service as discardable COMDATs.
SHARED_SETTERS = {
    "?SetPuzzleCoopState@CQP2EditorMainWindow@@QAEX_N@Z",
    "?SetPuzzleDescription@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
    "?SetPuzzleFileID@CQP2EditorMainWindow@@QAEXI@Z",
    "?SetPuzzleTitle@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
    "?SetTimeStampCreated@CQP2EditorMainWindow@@QAEX_K@Z",
    "?SetTimeStampModified@CQP2EditorMainWindow@@QAEX_K@Z",
}
WINDOW_HELPERS = {
    "datamodel": SHARED_SETTERS,
    "viewport": {"?GetZoomToMouseMode@CQP2EditorViewport@@QAEHXZ"},
    "puzzlemaker_internal": SHARED_SETTERS | {
        "??0QFileInfo@@QAE@ABVQString@@@Z",
        "??1QFileInfo@@QAE@XZ",
        "?DrainPipes@QProcess@@AAEXXZ",
        "?OutlineWipeSpeedChanged@CQP2EditorViewport@@QAEXH@Z",
        "?SetMapFileName@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
        "?SetPuzzleFileName@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
        "?SetScreenShotName@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
        "?SetShouldDrawSelectionMeshes@CQP2EditorViewport@@QAEX_N@Z",
        "?SetSteamIDPath@CQP2EditorMainWindow@@QAEXABVQString@@@Z",
        "?SetZoomToMouseMode@CQP2EditorViewport@@QAEXH@Z",
        "?close@QProcess@@QAEXXZ",
        "?completeBaseName@QFileInfo@@QBEABVQString@@XZ",
        "?exitCode@QProcess@@QAEHXZ",
        "?state@QProcess@@QAE?AW4ProcessState@1@XZ",
    },
}


SERVICE_METHODS = {
    "?EnableInput@CPuzzleMaker@@AAEX_N@Z",
    "?Shutdown@CPuzzleMaker@@UAEXXZ",
    "?GetKeyboardModifiers@CPuzzleMaker@@AAEHXZ",
    "?GetMainWindow@CPuzzleMaker@@QAEPAVCQP2EditorMainWindow@@XZ",
    "?OnCursorMoved@CPuzzleMaker@@UAEXHH@Z",
    "?OnKeyCodeReleased@CPuzzleMaker@@UAEXW4ButtonCode_t@@@Z",
    "?OnKeyCodeTyped@CPuzzleMaker@@UAEXW4ButtonCode_t@@@Z",
    "?OnMouseDoublePressed@CPuzzleMaker@@UAEXW4ButtonCode_t@@@Z",
    "?OnMousePressed@CPuzzleMaker@@UAEXW4ButtonCode_t@@@Z",
    "?OnMouseReleased@CPuzzleMaker@@UAEXW4ButtonCode_t@@@Z",
    "?OnMouseWheeled@CPuzzleMaker@@UAEXH@Z",
    "?Process@QEvent@@UAEXXZ",
    "?ProcessQtEventQueue@CPuzzleMaker@@AAEXXZ",
    "?QueueKeyEvent@CPuzzleMaker@@AAEXHW4ButtonCode_t@@@Z",
    "?QueueMouseEvent@CPuzzleMaker@@AAEXHW4ButtonCode_t@@@Z",
    "?UpdateQProcesses@CPuzzleMaker@@AAE_NXZ",
}


def event_symbols(name, old):
    """Match only the Win32 event classes and their container instantiations."""
    if name == "viewport":
        methods = {key for key in old.public() if re.match(
            r"\?\w+@(QPoint|Q\w*Event)@@|\?\?0QPoint|\?\?G@YA\?AVQPoint", key)}
        assert len(methods) == 14
        return methods, set()
    if name != "puzzlemaker_internal":
        return set(), set()
    keys = {key for key in old.public() if re.search(
        r"(?:IQEvent|Q(?:Input|Mouse|Key|Wheel|ContextMenu)?Event|QPoint)@@", key)}
    # MSVC emits the template constant only where needed.
    keys.remove("?INVALID_INDEX@?$CUtlMemory@PAVIQEvent@@H@@2HB")
    keys.remove("?Process@QEvent@@UAEXXZ")
    metadata = {k for k in keys if k.startswith(("??_7", "??_R"))}
    assert len(keys) == 102 and len(metadata) == 42
    return keys - metadata, metadata


def event_data(obj, key):
    """Compare vtables and RTTI by content, offsets and resolved relocations."""
    symbol, = [s for s in obj.symbols.values() if s.name == key and s.section > 0]
    section = obj.sections[symbol.section]
    # Newer MSVC emits type descriptors into .data$rs instead of .data.
    return (section.name.split("$")[0], symbol.offset, section.data,
            {offset: (obj.source_name(index), kind)
             for offset, (index, kind) in section.relocations.items()})


def widget_symbol(name, key):
    if name == "puzzlemaker_internal":
        return re.match(r"\?\?0QFont@@|\?GetHandle@QFont@@|\?(LoadCustomCursor|SetMouseCursor)@CPuzzleMaker@@", key)
    if name == "datamodel":
        return ("CursorShape@Qt@@" in key or "@QApplication@@" in key) and not key.startswith("?INVALID_INDEX")
    if name == "viewport":
        if "VQCursor@@" in key:
            # The viewport still owns the vector's construction and destruction.
            return not key.startswith(("?INVALID_INDEX", "??0?$", "??1?$", "?ValidateGrowSize"))
        return re.match(r"(?:\?\?[01]|\?\w+@)Q(Cursor|Pixmap|Widget|GLWidget|GLFormat|Timer|ElapsedTimer)@@"
                        r"|\?(InitializeCursors|SetDirectionalCursor|SetExtrudeCursor)@CQP2EditorViewport@@", key)


def cursor_statics(old, obj):
    # MSVC now makes the local static, its guard and its cleanup function private.
    # No remaining method may access this storage except through Stack().
    keys = {k for k in old.public() if "??Stack@QApplication@@" in k}
    assert len(keys) == 3
    for section in old.sections.values():
        if any(old.symbols[i].name in keys for i, _ in section.relocations.values()):
            owner = old.source_name(section.symbols[0])
            assert owner in keys or owner.startswith("?Stack@QApplication@@"), owner
    local = [s for s in obj.symbols.values() if s.storage == 3 and s.section > 0
             and "??Stack@QApplication@@" in s.name]
    assert len(local) == 3
    assert {s.name for s in local if not s.name.startswith("?$S")} == {
        k for k in keys if not k.startswith("??_B")}
    for symbol in local:
        section = obj.sections[symbol.section]
        if symbol.name.startswith("??__F"):
            assert section.name.startswith(".text")
        else:
            assert section.name == ".bss" and section.size == (4 if symbol.name.startswith("?$S") else 20)
    return keys


def startup_symbol(name, key):
    if name == "viewport":
        if "CUtlMap@VQString@@IG@@" in key:
            # Constructors, cleanup and sentinel storage still belong to the viewport.
            return not key.startswith((
                "??0?$", "??1?$", "??0CKeyLess", "??7CKeyLess", "??8Iterator_t", "??9Iterator_t",
                "??_GNode_t", "??$Destruct", "??_B", "?s_Sentinel", "?INVALID_INDEX", "?Count@",
                "?SetLessFunc", "?Purge", "?InvalidIterator", "?IsIdxAfter", "?IsValidIndex",
                "?RemoveAll", "?ValidateGrowSize"))
        if re.search(r"(?:CUtlMemory|CUtlVector)@I[H@]", key):
            return key.startswith(("?ShiftElementsRight@", "?InsertBefore@", "?Base@", "?GrowVector@",
                                   "?Element@", "?NumAllocated@", "?Grow@", "??A?$CUtlMemory",
                                   "?AddToTail@", "?ResetDbgInfo@", "?IsExternallyAllocated@"))
        if re.match(r"\?(initializeGL|resizeGL|LoadOpenGLTexture|LoadOpenGLModel)@CQP2EditorViewport@@", key):
            return True
    return re.match(r"(?:\?\?[04]|\?\w+@)QColor@@", key)


def vector_symbol(key):
    return re.match(r"(?:\?\?[04]|\?\w+@)QVector[234]D@@|\?\?[DGH]@YA\?BVQVector3D@@", key)


def camera_symbol(key):
    return re.match(
        r"\?(?:MovePivot@Camera_t@@|Update@Camera_t@@QAEXABVQVector3D@@|"
        r"(?:FrameUpdate|UpdateAnimatedMotion|Apply(?:Main|Shadow)CameraMatrix|"
        r"InitKineticFlick|ZeroKineticMotion|ApplyKineticFlickDecay|"
        r"Drag(?:Orbit|Pan|Zoom)(?:Start|Update|End)|Constrain(?:Pan|Zoom)|Pan|GetMaxPanningDistance|"
        r"(?:Move|Reset)MainCameraPivot|ViewReset|GetZoomRatio|GetZoomFactor|SetZoomScale|"
        r"NudgeView(?:Orbit)?(?:Up|Down|Left|Right|In|Out))@CQP2EditorViewport@@)", key)


def transform_symbol(key):
    return re.match(r"(?:\?\?[04]|\?\w+@)QMatrix4x4@@|\?Update@Camera_t@@QAEXXZ"
                    r"|\?DrawCameraFrustum@CQP2EditorViewport@@", key)


def check_viewport(old, new, moved):
    # All viewport methods have C++ owners. Templates and internal constants
    # are emitted by the compiler wherever they are used.
    methods = {k for k in old.public() if re.match(r"\?\w+@CQP2EditorViewport@@", k)}
    assert methods <= moved, methods - moved
    getter = "?GetViewport@@YAPAVCQP2EditorViewport@@XZ"
    assert getter in old.public() & new.public()
    fields = {k for k in old.public() if re.match(r"\?\w+@(?:ShadowTweaks@)?@3", k)}
    assert len(fields) == 28 and fields <= new.public(), fields - new.public()

    def initial(obj, key, size):
        symbol, = [s for s in obj.symbols.values() if s.name == key and s.section > 0]
        section = obj.sections[symbol.section]
        assert symbol.offset + size <= section.size, key
        data = bytes(section.size) if section.name.startswith(".bss") else section.data
        return data[symbol.offset:symbol.offset + size]

    # Global QStrings and picking entries are constructed at startup.
    # Check those in the running probe and compare static defaults here.
    scalars = {k for k in fields if not k.endswith(("3VQString@@A", "3PAUPickingInfo_t@@A"))}
    assert len(scalars) == 23
    for key in scalars:
        size = 1 if key.endswith("3_NA") else 4
        assert initial(old, key, size) == initial(new, key, size), key
    print(f"viewport matched {len(methods)} methods, GetViewport and {len(fields)} globals")


def check_service(old, new, moved):
    # MSVC now instantiates the containers, inline helpers and local constants.
    # Check every service method through its C++ owner and compare both tables.
    methods = {k for k in old.public() if re.match(r"\?\w+@CPuzzleMaker@@", k)}
    assert len(methods) == 85 and methods <= moved, methods - moved
    tables = {k for k in old.public() if k.startswith(("??_7", "??_R"))
              and re.search(r"[CI]PuzzleMaker@@", k)}
    assert len(tables) == 12
    for key in tables:
        assert event_data(old, key) == event_data(new, key), key

    service = "?g_PuzzleMaker@@3VCPuzzleMaker@@A"
    interface = "?g_pPuzzleMaker@@3PAVIPuzzleMaker@@A"
    ctor = "??0CPuzzleMaker@@QAE@XZ"
    dtor = "??1CPuzzleMaker@@UAE@XZ"
    required = {service, interface, ctor, dtor, "??_GCPuzzleMaker@@UAEPAXI@Z",
                "??1CQP2EditorMainWindow@@QAE@XZ", "??1PuzzleFilesInfo_t@@QAE@XZ"}
    assert required <= old.public() & new.public(), required - new.public()

    def definition(obj, name):
        sym, = [s for s in obj.symbols.values() if s.name == name and s.section > 0]
        return sym, obj.sections[sym.section]

    def targets(obj, name):
        _, block = definition(obj, name)
        return [obj.symbols[i].name for i, kind in block.relocations.values()]

    init = "??__Eg_PuzzleMaker@@YAXXZ"
    cleanup = "??__Fg_PuzzleMaker@@YAXXZ"
    for obj in (old, new):
        instance, storage = definition(obj, service)
        assert storage.name == ".bss" and storage.alignment >= 8 and instance.offset % 8 == 0
        end = min((obj.symbols[i].offset for i in storage.symbols
                   if obj.symbols[i].offset > instance.offset), default=storage.size)
        assert end - instance.offset == 176
        pointer, data = definition(obj, interface)
        target, kind = data.relocations[pointer.offset]
        assert kind == 6 and obj.symbols[target].name == service
        assert data.data[pointer.offset:pointer.offset + 4] == bytes(4)
        startup = [obj.symbols[i].name for block in obj.sections.values() if block.name == ".CRT$XCU"
                   for i, kind in block.relocations.values() if kind == 6]
        assert startup.count(init) == 1
        assert {service, ctor, cleanup, "_atexit"} <= set(targets(obj, init))
        assert {service, dtor} <= set(targets(obj, cleanup))

    def strings(obj, method):
        for target in targets(obj, method):
            if target.startswith("??_C@"):
                sym, data = definition(obj, target)
                yield data.data[sym.offset:].split(b"\0", 1)[0]

    assert {b"models/error.mdl", b"vgui/white"} <= set(strings(new, ctor))
    assert b"error.mdl" in strings(Object("editormodel.obj"), "?IsValid@CPuzzleModel@@QBE_NXZ")
    print(f"puzzlemaker_internal matched {len(methods)} methods, service tables and global lifetime")


def service_symbols(old, names):
    keys = {k for k in old.public() if "@CPuzzleMaker@@" in k and k[1:].split("@", 1)[0] in names}
    assert len(keys) == len(names), names - {k[1:].split("@", 1)[0] for k in keys}
    return keys


def clock_value(obj, name):
    symbol, = [s for s in obj.symbols.values() if s.name == name and s.section > 0]
    section = obj.sections[symbol.section]
    assert section.size >= symbol.offset + 8
    if section.name == ".bss":
        return 0.0
    return struct.unpack_from("<d", section.data, symbol.offset)[0]


def compare(name):
    old = Object(f"original-{name}.obj")
    new = Object(f"{name}.obj")
    owners = {"mainwindow.obj": WINDOW_HELPERS.get(name, set())}
    methods, metadata = event_symbols(name, old)
    if name == "puzzlemaker_internal":
        # The deferred list is instantiated where the queue is drained.
        deferred = {key for key in methods if "PAVIQEvent@@" in key and "CTSQueue" not in key}
        assert len(deferred) == 24
        owners["editorservice.obj"] = SERVICE_METHODS | deferred
        editorstate_methods = {
            "CompilePuzzle", "CancelCompile", "IsCompiling", "GetCurrentCompileProgress",
            "HasUnsavedChanges", "HasUncompiledChanges", "HasErrors", "IsOverLimits",
            "GetPuzzleInfo", "GetTagsForCurrentPuzzle", "PublishPuzzle_Dev", "AutoSave_Dev",
            "UpdateSaveFileVersion", "DoAutosave", "IsSaving", "UpdateSaveAsync",
            "TakeScreenshotSync", "IsTakingScreenshotASyncNotAutoSave", "UpdateScreenshotAsync",
        }
        owners["editorstate.obj"] = service_symbols(old, editorstate_methods)
        editorpresentation_methods = {
            "Connect", "ClientCmd", "IsInCoopSession", "GetTextSize",
            "FindLocalizedString", "PrecacheSounds", "PlaySound", "RestartSounds",
            "StopSounds", "Show", "LevelInitPostEntity", "GetActive",
            "SetActive", "IsVisible_Internal", "IsVisible", "ShouldRenderWorld",
            "CanShowInGameMenu", "CanQuitGame", "RequestQuitGame", "QuitGame",
        }
        owners["editorpresentation.obj"] = service_symbols(old, editorpresentation_methods)
        editorframe_methods = {
            "FrameUpdate", "EnableMatQueueMode",
        }
        owners["editorframe.obj"] = service_symbols(old, editorframe_methods)
        editorpasses_methods = {
            "RenderPuzzleMaker", "RenderPuzzleMakerGlow", "GLState", "UpdateDepthShadowMap",
            "RenderFlashlightPass",
        }
        owners["editorpasses.obj"] = service_symbols(old, editorpasses_methods)
        editorresources_methods = {
            "LoadOpenGLModel", "LoadOpenGLTexture", "GetOpenGLModel", "GetOpenGLTexture",
            "GetAnimationInfo",
        }
        owners["editorresources.obj"] = service_symbols(old, editorresources_methods)
        owners["editorgraphics.obj"] = {
            "??0GLGlobalState@@QAE@XZ", "??1GLGlobalState@@QAE@XZ", "??0CGLStateScope@@QAE@XZ",
            "??1CGLStateScope@@QAE@XZ", "?ValidateMatrixStack@CGLStateScope@@QAEXXZ",
            "?glMatrixMode@@YAXW4MaterialMatrixMode_t@@@Z", "?glPushMatrix@@YAXXZ", "?glPopMatrix@@YAXXZ",
            "?glLoadIdentity@@YAXXZ", "?glLoadMatrixd@@YAXPBM@Z", "?glTranslatef@@YAXMMM@Z",
            "?glRotatef@@YAXMMMM@Z", "?gluPerspective@@YAXNNNN@Z", "?glOrtho@@YAXNNNNNN@Z",
            "?gluPickMatrix@@YAXNNNNQAH@Z",
        }
        owners["editorrenderstate.obj"] = {
            "?qglColor@@YAXABVQColor@@@Z", "?qglClearColor@@YAXABVQColor@@@Z", "?glColor3ub@@YAXEEE@Z",
            "?glColor4ub@@YAXEEEE@Z", "?glTexCoord2f@@YAXMM@Z", "?glBindTexture@@YAXHH@Z",
            "?glEnable@@YAXH@Z", "?glDisable@@YAXH@Z", "?glDepthMask@@YAX_N@Z", "?glDepthFunc@@YAXH@Z",
            "?glFogi@@YAXII@Z", "?glFogf@@YAXIM@Z", "?glFogfv@@YAXIPAM@Z", "?glHint@@YAXII@Z",
            "?glInitNames@@YAXXZ", "?glSelectBuffer@@YAXHPAI@Z", "?glGetIntegerv@@YAXIPAH@Z",
            "?glBegin_RenderState@@YAXXZ", "?glEnd_RenderState@@YAXXZ", "?glClear@@YAXI@Z",
            "?glLoadName@@YAXI@Z", "?glPushName@@YAXI@Z", "?glPopName@@YAXXZ", "?glRenderMode@@YAHI@Z",
        }
        owners["editortexture.obj"] = {
            "??0CPuzzleTexture@@QAE@PBD_N@Z", "??1CPuzzleTexture@@UAE@XZ", "??_GCPuzzleTexture@@UAEPAXI@Z",
            "?LoadTexture@CPuzzleTexture@@QAE_NXZ", "?UnloadTexture@CPuzzleTexture@@QAEXXZ",
            "?GetMaterial@CPuzzleTexture@@QAEPAVIMaterial@@XZ",
        }
        owners["editormodel.obj"] = {
            "?LoadModel@CPuzzleModel@@QAE_NXZ", "?UnloadModel@CPuzzleModel@@QAEXXZ",
            "?GetSequenceCycleRate@CPuzzleModel@@QAEMH@Z", "?IsSequenceLooping@CPuzzleModel@@QAE_NH@Z",
            "?AddQuad@CPuzzleModel@@QAEXABVVector@@000@Z", "?IsValid@CPuzzleModel@@QBE_NXZ",
        }
        owners["editorgeometry.obj"] = {
            "?glBegin@@YAXHH@Z", "?glEnd@@YAXXZ", "?glVertex3f@@YAXMMM@Z",
            "?qglVertex@@YAXABVQVector3D@@@Z",
        }
        # imesh.h supplies the mesh, vertex and index builders used by glBegin/glEnd.
        builders = {k for k in old.public() if re.search(r"C(?:Mesh|Vertex|Index)Builder@@", k)}
        assert len(builders) == 32
        owners["editorgeometry.obj"] |= builders
        owners["render_utils.obj"] = {"?glBeginLines@@YAXHH@Z"}
        owners["editormodelsetup.obj"] = {
            "??0CPuzzleModel@@QAE@PBD_N@Z", "??1CPuzzleModel@@UAE@XZ", "??_GCPuzzleModel@@UAEPAXI@Z",
            "?GetRenderOrigin@CPuzzleModel@@UAEABVVector@@XZ",
            "?GetRenderAngles@CPuzzleModel@@UAEABVQAngle@@XZ", "?GetModel@CPuzzleModel@@UBEPBUmodel_t@@XZ",
            "?ShouldDraw@CPuzzleModel@@UAE_NXZ",
            "?DrawModel@CPuzzleModel@@UAEHHABURenderableInstance_t@@@Z",
            "?RenderableToWorldTransform@CPuzzleModel@@UAEABUmatrix3x4_t@@XZ",
            "?GetRenderBounds@CPuzzleModel@@UAEXAAVVector@@0@Z",
            "?GetRenderBoundsWorldspace@CPuzzleModel@@UAEXAAVVector@@0@Z",
            "?SetupBones@CPuzzleModel@@UAE_NPAVmatrix3x4a_t@@HHM@Z",
        }
        owners["editormodelrender.obj"] = {
            "?Render@CPuzzleModel@@QAEX_NHM@Z", "?glCallList@@YAXHHM_N@Z",
        }
        owners["editorfiles.obj"] = {
            "?SetPuzzleName@CPuzzleMaker@@AAEXPBD@Z", "?LoadPuzzle_Dev@CPuzzleMaker@@UAEXPBD@Z",
            "?SavePuzzle_Dev@CPuzzleMaker@@UAEXPBD@Z", "?ExportPuzzle_Dev@CPuzzleMaker@@UAEXPBD@Z",
            "?GetSteamIDPath@CPuzzleMaker@@ABE?AVQString@@XZ", "?NewPuzzle@CPuzzleMaker@@UAEX_N@Z",
            "?LoadPuzzle@CPuzzleMaker@@UAEXPBD@Z",
        }
        owners["editormetadata.obj"] = {
            "?TakeScreenshotAsync@CPuzzleMaker@@UAEXP6AXPBD@Z_N2@Z",
            "?SetPuzzleInfo@CPuzzleMaker@@UAEXABUPuzzleFilesInfo_t@@@Z",
        }
        owners["editorsave.obj"] = {
            "?SavePuzzle@CPuzzleMaker@@UAEX_N@Z",
        }
        owners["editorlevels.obj"] = {
            "?LevelInitPreEntity@CPuzzleMaker@@UAEXXZ", "?LevelShutdownPostEntity@CPuzzleMaker@@UAEXXZ",
        }
        owners["editorstartup.obj"] = {
            "?PostInit@CPuzzleMaker@@UAEXPAVCPuzzleMakerFrame@@@Z",
            "?ApplySchemeSettings@CPuzzleMaker@@UAEXPAVIScheme@vgui@@@Z",
        }
        owners["editorlight.obj"] = {
            "?GetDepthShadowState@CPuzzleMaker@@UAE_NAAUFlashlightState_t@@@Z",
        }
        owners["editoroverlay.obj"] = {
            "?UpdateSnapshot@CPuzzleMaker@@UAEXPAVITexture@@@Z",
            "?RenderPuzzleMakerUI@CPuzzleMaker@@UAEXHH@Z",
        }
        methods -= deferred
    if methods:
        owners["editorevents.obj"] = methods | metadata
    widgets = {k for k in old.public() if widget_symbol(name, k)}
    assert len(widgets) == {"puzzlemaker_internal": 5, "viewport": 52, "datamodel": 36}[name]
    statics = cursor_statics(old, Object("editorwidgets.obj")) if name == "datamodel" else set()
    cursors = {k for k in widgets if "CQP2EditorViewport@@" in k or
               ("VQCursor@@" in k and "@QWidget@@" not in k)}
    if name == "viewport":
        owners["viewportcursors.obj"] = cursors
    owners["editorwidgets.obj"] = widgets - statics - cursors
    if name == "puzzlemaker_internal":
        texture_metadata = {k for k in old.public() if k.startswith(("??_7", "??_R")) and "CPuzzleTexture@@" in k}
        assert len(texture_metadata) == 6
        owners["editortexture.obj"] |= texture_metadata
        metadata |= texture_metadata
        renderable = {k for k in old.public() if re.search(
            r"(?:CDefaultClientRenderable|IClientRenderable|IClientUnknown|IHandleEntity)@@", k)
            or (k.startswith(("??_7", "??_R")) and "CPuzzleModel@@" in k)}
        tables = {k for k in renderable if k.startswith(("??_7", "??_R"))}
        assert len(renderable) == 94 and len(tables) == 35
        owners["editormodelsetup.obj"] |= renderable
        metadata |= tables
        # The identity matrix is local to the new transform accessor. The
        # original debugger-only sequence override always starts disabled.
        model_statics = {k for k in old.public() if k.startswith((
            "?I@?1??RenderableToWorldTransform@CPuzzleModel@@",
            "??_B?1??RenderableToWorldTransform@CPuzzleModel@@",
            "?nSequenceOverride@?4??SetupBones@CPuzzleModel@@"))}
        assert len(model_statics) == 3
        for key in model_statics:
            symbol, = [s for s in old.symbols.values() if s.name == key and s.section > 0]
            section = old.sections[symbol.section]
            if key.startswith("?nSequenceOverride"):
                assert section.name == ".data" and section.data == struct.pack("<i", -1)
            else:
                assert section.name == ".bss" and section.size == (48 if key.startswith("?I@") else 4)
            assert not section.relocations
        statics |= model_statics
    startup = {k for k in old.public() if startup_symbol(name, k)}
    assert len(startup) == {"puzzlemaker_internal": 9, "viewport": 80, "datamodel": 6}[name]
    owners["viewportinit.obj"] = startup
    vectors = {k for k in old.public() if vector_symbol(k)}
    assert len(vectors) == {"puzzlemaker_internal": 5, "viewport": 30, "datamodel": 13}[name]
    if name == "viewport":
        # Inline 2D construction and assignment are emitted by the motion code.
        inline = {k for k in vectors if k.startswith(("??0QVector2D@@", "??4QVector2D@@"))}
        cameras = {k for k in old.public() if camera_symbol(k)}
        assert len(inline) == 3 and len(cameras) == 38
        owners["viewportcamera.obj"] = cameras | inline
        vectors -= inline
    owners["editorvectors.obj"] = vectors
    transforms = {k for k in old.public() if transform_symbol(k)}
    assert len(transforms) == {"puzzlemaker_internal": 1, "viewport": 13, "datamodel": 0}[name]
    if name == "viewport":
        owners["viewportstartup.obj"] = {"??0CQP2EditorViewport@@QAE@PAVQWidget@@@Z",
                                         "??1CQP2EditorViewport@@QAE@XZ"}
    owners["cameratransform.obj"] = transforms
    if name == "viewport":
        owners["viewportcamera.obj"].add(
            "?GetShadowMapParams@CQP2EditorViewport@@AAE_NAAVQMatrix4x4@@AAVQVector3D@@111AAM22AAVQColor@@@Z")
        projection = {k for k in old.public() if re.match(
            r"\?(ProjectPointToScreen|ComputePixelWidthAtPoint|GetMouseOnPlaneModelSpace|GetDraggingPosition|"
            r"GetMouseDistanceRelativeToPoint|ProjectMousePointToWorld|GetPickingInfo|GetFaceIDAtPosition|"
            r"GetFaceIDAtPositionUpdateCarat|IsSurfaceVisible|IsGeometryEnabled)@CQP2EditorViewport@@", k)}
        nudges = {k for k in old.public() if k.startswith("?NudgeCursor") and "@CQP2EditorViewport@@" in k}
        assert len(projection) == 11 and len(nudges) == 7
        owners["viewportprojection.obj"] = projection
        owners["viewportcursors.obj"].update(nudges)
        selection_methods = {
            "ClearCarat", "ClearSelection", "ClearSelectionIfFloatingItem", "SetSelectionPortalable",
            "SetSelectionPortalableToggle", "SetSelectionToSolid", "SetSelectionToVoid", "ExtrudeToSolid",
            "ExtrudeToVoid", "SelectionSolid", "SelectionVoid",
            "UpdateModifiers", "UpdateModifiers_KeyEvent", "GetMouseState", "UpdateDragSpeed", "ZeroDragSpeed",
            "BeginDragOrOrbit", "IsExtrudableDirection", "CanDragExtrude", "ShouldDrawCarat", "GetHoveringItem", "Hover",
            "GetMostFacingPlaneNormal", "GetProjectedExtrusionAxes", "GetExcludedExtrusionSide",
            "GetExtrusionSideFromProjectedAxes", "DragExtrudeHandleStart", "DragResizeHandleStart",
            "DragResizeHandle", "DragExtrudeHandle",
        }
        selection = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                     and k[1:].split("@", 1)[0] in selection_methods}
        assert len(selection) == len(selection_methods)
        owners["viewportselection.obj"] = selection
        mouse_methods = {
            "event", "enterEvent", "leaveEvent", "contextMenuEvent",
            "mousePressEvent", "mouseReleaseEvent", "mouseDoubleClickEvent", "mouseMoveEvent",
            "MousePressMMB", "MousePressRMB", "MouseReleaseMMB",
            "wheelEvent",
            "CloseMenus", "CancelPendingActions", "CancelCurrentAction", "KeyAction_OpenContextMenu", "MouseReleaseRMB",
            "ConnectSelectedTo", "CreateConnectionPickTargetEnd", "IsItemBeingCreated", "StartItemDragCreation", "CommitItemDragCreation",
            "MousePressLMB", "MouseReleaseLMB",
            "PlaceItemForHotKey", "PlaceItemAtMouseCursor", "PlaceItemLandOnSurface",
            "UpdateItemDragCreation",
            "DragCatapultHandle",
        }
        mouse = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in mouse_methods}
        assert len(mouse) == len(mouse_methods)
        owners["viewportmouse.obj"] = mouse
        keyboard_methods = {
            "keyPressEvent", "keyReleaseEvent",
            "ShouldDrawItemsDebugInfo", "ToggleFog", "ToggleItemFog", "ToggleVerticalCue", "ToggleDropShadows",
            "ToggleProfileLines", "ToggleDrawItemsDebugInfo", "ToggleVisibleSelection", "MarkVoxelDataDirty",
            "ToggleAmbientShadingFloor", "ToggleAmbientShadingWalls",
            "NudgeCarat", "NudgeCaratLeft", "NudgeCaratRight", "NudgeCaratTop", "NudgeCaratBottom",
            "KeyAction_FileSave", "KeyAction_FileSaveAs", "KeyAction_FileOpen", "KeyAction_FileNew",
            "KeyAction_FilePreview", "KeyAction_FileExport", "KeyAction_GameView", "KeyAction_Quit", "FilePublish",
            "UndoActions", "RedoActions", "SelectAllVolume", "DeleteItemsInSelection",
            "PlaceItemDuplicateSelected", "ReviseItemMoveInProgressToCopy", "ReviseItemCopyInProgressToStampCopy",
            "ExecuteKeyAction",
        }
        keyboard = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                    and k[1:].split("@", 1)[0] in keyboard_methods}
        assert len(keyboard) == len(keyboard_methods)
        owners["viewportkeyboard.obj"] = keyboard
        render_methods = {
            "EnableGeometry", "DisableGeometry", "ShouldDrawObscured", "StartRenderPass", "EndRenderPass",
            "ShadowsEnabled", "EnableShadowMap", "EnableFog",
            "ScreenCapture", "SetAutoSaving", "DrawAutoSaveText", "ShowInGameUI", "HideInGameUI", "DrawUIText", "paintGL", "DrawBackground", "DrawForeground", "DrawUI",
        }
        render = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                    and k[1:].split("@", 1)[0] in render_methods}
        assert len(render) == len(render_methods)
        owners["viewportrender.obj"] = render
        drawing_methods = {
            "Draw2DQuadFilled", "Draw2DTriangleFilled", "Draw2DTexturedQuad",
            "Draw2DLine", "Draw2DBoxOutline", "Draw2DLineThickAxisAligned",
            "Draw2DBackdropRadial",
            "DrawHandleSelectionQuad", "DrawHandleSelection4Way", "DrawHandleSelection5Way", "DrawHandleSelection6Way", "DrawHandleSelection36Way",
            "DrawBackfaceOutline", "DrawBackfaceSelection",
            "DrawSelectionResizeHandles",
        }
        drawing = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                   and k[1:].split("@", 1)[0] in drawing_methods}
        assert len(drawing) == len(drawing_methods)
        owners["viewportdrawing.obj"] = drawing
        scene_methods = {
            "DrawDisplayList", "DrawDisplayListModel",
            "DrawDisplayListModelScreenSpace",
            "RandMaterial", "RandDK", "SetSurfaceColor",
            "DrawFaceHighlight", "DrawBoundingQuadsInner",
            "DrawDropShadowsSimple", "DrawDropShadowsHard",
            "DrawDropShadowsSoft",
        }
        scene = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in scene_methods}
        assert len(scene) == len(scene_methods)
        owners["viewportscene.obj"] = scene
        overlay_methods = {
            "Reset", "ResetTestChamber",
            "DrawVoxelDecorators", "DrawFrontFaceProfile",
            "DrawCaratSelectionMesh",
            "DrawCarat", "DrawCaratSurface", "DrawCaratVolume",
            "DrawExtrusionHintTrail", "DrawExtrusionHintSide", "DrawExtrusionHint",
            "DrawExtrusionCollisionHint",
        }
        overlay = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in overlay_methods}
        assert len(overlay) == len(overlay_methods)
        owners["viewportoverlay.obj"] = overlay
        shading_methods = {
            "VertexShading",
            "DrawOutline",
        }
        shading = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in shading_methods}
        assert len(shading) == len(shading_methods)
        owners["viewportshading.obj"] = shading
        voxels_methods = {
            "DrawTexturedSquareXYShaded",
            "DrawOpaqueVoxels",
        }
        voxels = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in voxels_methods}
        assert len(voxels) == len(voxels_methods)
        owners["viewportvoxels.obj"] = voxels
        dispatch_methods = {
            "DrawHandles",
            "Draw3DScene",
        }
        dispatch = {k for k in old.public() if k.startswith("?") and "@CQP2EditorViewport@@" in k
                 and k[1:].split("@", 1)[0] in dispatch_methods}
        assert len(dispatch) == len(dispatch_methods)
        owners["viewportdispatch.obj"] = dispatch
    elif name == "datamodel":
        owners["chamberstate.obj"] = {
            "?MarkAllDirty@CVoxelTestChamber@@QAEXXZ", "?ResetDirty@CVoxelTestChamber@@AAEXXZ",
            "?MarkChamberDirty@CVoxelTestChamber@@QAEX_N@Z",
            "?MarkPreviewDirty@CVoxelTestChamber@@QAEX_N@Z",
            "?SetHasPreviewed@CVoxelTestChamber@@QAEX_N@Z", "?GetChamberDirty@CVoxelTestChamber@@QBE_NXZ",
            "?GetPreviewDirty@CVoxelTestChamber@@QBE_NXZ", "?GetHasPreviewed@CVoxelTestChamber@@QBE_NXZ",
            "?GetLastCompileTimeMS@CVoxelTestChamber@@QAEHXZ",
            "?SetLastCompileTime@CVoxelTestChamber@@QAEXM@Z", "?GetNextExportID@CVoxelTestChamber@@QAEIXZ",
            "?ResetExportID@CVoxelTestChamber@@AAEXXZ",
            "?GetExportIDForVoxelSurface@CVoxelTestChamber@@QAEIHHHW4Orientation_t@@@Z",
        }
        owners["chambervoxels.obj"] = {
            "?GetVoxel@CVoxelTestChamber@@QAEAAUVoxelData_t@@HHH@Z",
            "?GetVoxel@CVoxelTestChamber@@QAEAAUVoxelData_t@@ABVIntVector3D@@@Z",
            "?GetSurface@CVoxelTestChamber@@QAEPAUVoxelSurface_t@@ABVIntVector3D@@W4Orientation_t@@@Z",
            "?SetChamberSize@CVoxelTestChamber@@QAEXABVIntVector3D@@@Z",
            "?IsPositionInBound@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?IsBoxInBound@CVoxelTestChamber@@QAE_NABVIntVector3D@@0@Z",
            "?IsSolid@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?IsGoo@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?SetSolid@CVoxelTestChamber@@QAEXABVIntVector3D@@_N@Z",
            "?ClearAllGoo@CVoxelTestChamber@@QAEXXZ",
            "?HasSurface@CVoxelTestChamber@@QAE_NABVIntVector3D@@W4Orientation_t@@@Z",
            "?GetCachedVertexShading@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@AAH222@Z",
        }
        owners["chamberselection.obj"] = {
            "?IsInSelection@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?IsInSelectionBoundary@CVoxelTestChamber@@QAE_NABVIntVector3D@@W4Orientation_t@@@Z",
            "?IsSelectionAllSolid@CVoxelTestChamber@@QAE_NXZ",
            "?IsAtCurrentCarat@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?IsSelectingEverything@CVoxelTestChamber@@QAE_NXZ",
            "?SelectionSolidity@CVoxelTestChamber@@QAEMXZ",
        }
        owners["chamberportal.obj"] = {
            "?SetPortalable@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@_N@Z",
            "?IsPortalableSide@CVoxelTestChamber@@QAE_NABVIntVector3D@@W4Orientation_t@@@Z",
            "?GetMaterial@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@AAIAA_N@Z",
            "?PortalabilityFactor@CVoxelTestChamber@@QAEMABVIntVector3D@@0_N@Z",
            "?SelectionPortalabilityFactor@CVoxelTestChamber@@QAEM_N@Z",
        }
        owners["chambercarat.obj"] = {
            "?MoveCarat@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@01@Z",
            "?ShiftCarat@CVoxelTestChamber@@QAEXABVIntVector3D@@@Z",
            "?SetSelectionAllVolume@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberfaces.obj"] = {
            "?SetPortalableAction@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@_N@Z",
            "?SetSelectionSurfacePortalable@CVoxelTestChamber@@QAEX_N@Z",
            "?SetSelectionVolumePortalable@CVoxelTestChamber@@QAEX_N@Z",
            "?SetSelectionSurfacePortalableInvert@CVoxelTestChamber@@QAEXXZ",
            "?SetSelectionVolumePortalableInvert@CVoxelTestChamber@@QAEXXZ",
            "?PreservePortalability@CVoxelTestChamber@@QAEXABVIntVector3D@@0W4Orientation_t@@@Z",
        }
        owners["chambercopy.obj"] = {
            "?IsSideAllSolid@CVoxelTestChamber@@QAE_NW4Orientation_t@@@Z",
            "?IsValidSolid@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?ShouldCopyVoxel@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
            "?ShouldExportVoxel@CVoxelTestChamber@@QAE_NHHH@Z",
            "?SetVoxelTo@CVoxelTestChamber@@QAEXABVIntVector3D@@_N1@Z",
            "?SetSelectionTo@CVoxelTestChamber@@QAEXABVIntVector3D@@0_N11@Z",
            "?CopyVoxel@CVoxelTestChamber@@QAEXABVIntVector3D@@0@Z",
            "?CopyVolume@CVoxelTestChamber@@QAEXABVIntVector3D@@00@Z",
        }
        owners["chamberflood.obj"] = {
            "?ValidFloodPos@CVoxelTestChamber@@AAE_NABVIntVector3D@@0@Z",
            "?FloodFillGoo@CVoxelTestChamber@@QAEXABVIntVector3D@@@Z",
            "?FloodFillSurfaceSelection@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberbounds.obj"] = {
            "?GetChamberSize@CVoxelTestChamber@@QAEABVIntVector3D@@XZ",
            "?GetVolumePlanes@CVoxelTestChamber@@QAEXABVIntVector3D@@00PAV2@111@Z",
            "?GetExtrudeOffset@CVoxelTestChamber@@QAEHABVIntVector3D@@0@Z",
            "?GetCurrentMaxSizeOnAxis@CVoxelTestChamber@@QAEHABVIntVector3D@@@Z",
            "?CanExpandWorld@CVoxelTestChamber@@QAE_NABVIntVector3D@@0@Z",
            "?CanExtrudeVoid@CVoxelTestChamber@@QAE_NABVIntVector3D@@00@Z",
        }
        owners["chamberanchors.obj"] = {
            "?CanExtrudeSolid@CVoxelTestChamber@@QAE_NXZ",
            "?CanMoveAnchoredItems@CVoxelTestChamber@@QAE_NABVIntVector3D@@000@Z",
            "?CanExtrudeVolume@CVoxelTestChamber@@QAE_NABVIntVector3D@@00@Z",
            "?MoveItems@CVoxelTestChamber@@QAEXABVIntVector3D@@00_NPAV2@@Z",
        }
        owners["chambersize.obj"] = {
            "?ChangeChamberSize@CVoxelTestChamber@@QAEXABVIntVector3D@@@Z",
            "?ExpandWorldSize@CVoxelTestChamber@@QAE_NABVIntVector3D@@0@Z",
            "?FixUpWorldSize@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberextrusion.obj"] = {
            "?ExtrudeSolid@CVoxelTestChamber@@QAEXABVIntVector3D@@00@Z",
            "?ExtrudeSolid@CVoxelTestChamber@@QAE_NXZ",
            "?ExtrudeVoid@CVoxelTestChamber@@QAEXABVIntVector3D@@00_N@Z",
            "?ExtrudeVoid@CVoxelTestChamber@@QAE_NXZ",
            "?ExtrudeVolume@CVoxelTestChamber@@QAEXABVIntVector3D@@00_N@Z",
            "?ExtrudeVolume@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
        }
        owners["chamberpieces.obj"] = {
            "?AddPieceAtCarat@CVoxelTestChamber@@QAEPAVCEditorItemBase@@ABVQString@@@Z",
            "?InsertPieceType@CVoxelTestChamber@@QAEXH@Z",
            "?MovePiece@CVoxelTestChamber@@QAE_NPAVCEditorItemBase@@ABVIntVector3D@@ABVQVector3D@@1@Z",
            "?SetPieceConfigValue@CVoxelTestChamber@@QAEXPAVCEditorItemBase@@H@Z",
            "?RemovePiece@CVoxelTestChamber@@QAE_NABVIntVector3D@@@Z",
        }
        owners["chamberlinks.obj"] = {
            "?AddConnection@CVoxelTestChamber@@QAEXPAVCEditorItemBase@@0W4ConnectionType_t@@@Z",
        }
        owners["chamberqueries.obj"] = {
            "?ItemEmbedsAtVoxel@CVoxelTestChamber@@QBE_NABVIntVector3D@@PBVCEditorItemBase@@@Z",
            "?HasSmallGridItem@CVoxelTestChamber@@QAE_NABVIntVector3D@@W4Orientation_t@@@Z",
            "?PieceAcrossFrom@CVoxelTestChamber@@QAEXPBVCEditorItemBase@@ABVIntVector3D@@1PAV3@H_N@Z",
            "?PieceAcrossFrom@CVoxelTestChamber@@QAEXPBVCEditorItemBase@@PAVIntVector3D@@H_N@Z",
        }
        owners["chamberdelete.obj"] = {
            "?SelectionItemCount@CVoxelTestChamber@@QAEHXZ", "?OnDoubleClicked@CVoxelTestChamber@@QAEXXZ",
            "?DeleteSelection@CVoxelTestChamber@@QAEX_N@Z",
        }
        owners["chambercollision.obj"] = {
            "?GetVoxelExtraData@CVoxelTestChamber@@QBEABVExtraVoxelData_t@@HHH@Z",
            "?GetVoxelExtraData@CVoxelTestChamber@@QBEABVExtraVoxelData_t@@ABVIntVector3D@@@Z",
            "?AddCollisionEntry@CVoxelTestChamber@@QAEXABVIntVector3D@@ABUCollisionEntry_t@@@Z",
            "?ClearAllCollisioEntries@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberlayouts.obj"] = {
            "?InitializeAxes@CVoxelTestChamber@@QAEXXZ", "?InitializeRandom@CVoxelTestChamber@@QAEXXZ",
            "?InitializeBox@CVoxelTestChamber@@QAEXXZ", "?voxelMap@CVoxelTestChamber@@QAE?AVQString@@XZ",
        }
        owners["chambercache.obj"] = {
            "?UpdateAntLineSurfaceTopology@CVoxelTestChamber@@AAEXXZ",
            "?UpdateVoxelCachedData@CVoxelTestChamber@@QAEXXZ",
            "?AntLineNeedsUpdate@CVoxelTestChamber@@QAEXXZ",
            "?IsAntLineMapReady@CVoxelTestChamber@@QBE_NXZ", "?FrameUpdate@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberinit.obj"] = {
            "?InitializeEmpty@CVoxelTestChamber@@QAEXXZ",
            "?InitializeDefaultChamber@CVoxelTestChamber@@QAEXXZ", "?NewChamber@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chambernodes.obj"] = {
            "?GetAntLineNode@CVoxelTestChamber@@QAEPAUAntLineNode_t@@ABVIntVector3D@@W4Orientation_t@@ABVQVector3D@@@Z",
            "?IsValidAntLineNode@CVoxelTestChamber@@QAE_NPAUAntLineNode_t@@@Z",
            "?IsValidAntLinePosition@CVoxelTestChamber@@QAE_NABVIntVector3D@@W4Orientation_t@@ABVQVector3D@@@Z",
            "?HasAntLineNodes@VoxelSurface_t@@QBE_NXZ",
            "?IsCollisionAt@OccupiedVoxel@CEditorItemFactory@@QBE_NABVIntVector3D@@W4Orientation_t@@H@Z",
        }
        # The comparison fixture retains the original clock storage along with
        # adjacent private data. Only the C++ clocks enter the editor archive.
        progress = Object("chamberprogress.obj")
        for clock, initial in (("?g_antLineLastUpdateTime@@3NA", -1.0), ("?g_antLineStartUpdateTime@@3NA", 0.0)):
            assert clock in progress.public()
            assert clock_value(old, clock) == clock_value(progress, clock) == initial, clock
        owners["chamberprogress.obj"] = {
            "?CanUpdateAntLine@CVoxelTestChamber@@QAE_NXZ",
            "?ResetAntLineTempData@CVoxelTestChamber@@QAEXXZ",
            "?ResetAntLineTempData@VoxelSurface_t@@QAEXXZ",
        }
        owners["chambergenerate.obj"] = {
            "?GenerateSurfaces@CVoxelTestChamber@@AAEXXZ",
            "?Initialize@VoxelSurface_t@@QAEXW4Orientation_t@@PAUVoxelData_t@@@Z",
        }
        owners["chamberneighbors.obj"] = {
            "?NeighboringSurfaces@CVoxelTestChamber@@AAEXXZ",
        }
        owners["chambermaterials.obj"] = {
            "?GetSurfaceMaterial@CVoxelTestChamber@@QAE?AVQString@@W4Orientation_t@@_NW4MaterialGridType_t@@@Z",
            "?AddAdditionalFace@CVoxelTestChamber@@QAEIABVIntVector3D@@W4Orientation_t@@@Z",
            "?GetAllFaceIDsForSurface@CVoxelTestChamber@@QAEXABVIntVector3D@@W4Orientation_t@@AAV?$QVector@I@@@Z",
        }
        owners["chamberbrushes.obj"] = {
            "?VMFFace@CVoxelTestChamber@@AAE?AVQString@@HHHW4Orientation_t@@_N1@Z",
            "?VMFSolid@CVoxelTestChamber@@AAEXHHHAAUExportLimitData_t@@PAVQString@@@Z",
        }
        owners["chamberlights.obj"] = {
            "?VMFLight@CVoxelTestChamber@@AAEXHHHABVQColor@@HAAUExportLimitData_t@@PAVQString@@@Z",
            "?AutoLightAmbient@CVoxelTestChamber@@AAEXPAVQString@@@Z",
        }
        owners["chamberworld.obj"] = {
            "?VMFWorld@CVoxelTestChamber@@AAEXPAVQString@@@Z",
        }
        owners["chamberexport.obj"] = {
            "?VMFHeader@CVoxelTestChamber@@AAEABVQString@@XZ",
            "?VMFFooter@CVoxelTestChamber@@AAEABVQString@@XZ",
            "?GetVMFExportString@CVoxelTestChamber@@QAEXPAVQString@@@Z",
            "?UpdateCachedExportLimit@CVoxelTestChamber@@AAEXXZ",
        }
        owners["chamberfile.obj"] = {
            "?ExportVMFFile@CVoxelTestChamber@@QAE_NABVQString@@@Z",
        }
        owners["chamberlifetime.obj"] = {
            "?BroadcastModifiedStatusChanged@CVoxelTestChamber@@MAEXXZ", "??0CVoxelTestChamber@@QAE@XZ",
        }
        chamber_metadata = {k for k in old.public() if k.startswith(("??_7", "??_R")) and "CVoxelTestChamber@@" in k}
        assert len(chamber_metadata) == 6
        owners["chamberlifetime.obj"] |= chamber_metadata
        metadata |= chamber_metadata
        owners["chamberwrite.obj"] = {
            "?WriteP2CFile@CVoxelTestChamber@@QAE_NABVQString@@@Z",
        }
        owners["chamberread.obj"] = {
            "?ReadP2CFile@CVoxelTestChamber@@QAE_NABVQString@@@Z",
        }
        owners["chambergoo.obj"] = {
            "?RenderGooSurfaces@CVoxelTestChamber@@QAEXXZ",
        }
        owners["chamberantlines.obj"] = {
            "?RenderAntLineMap@CVoxelTestChamber@@QAEXXZ",
        }
        owners["editorfilebuffer.obj"] = {
            "??0QFile@@QAE@PBD@Z", "??1QFile@@QAE@XZ", "?open@QFile@@QAE_NW4OpenModeFlag@QIODevice@@@Z",
            "?close@QFile@@QAEXXZ", "??0QDataStream@@QAE@PAVQFile@@@Z",
            "?status@QDataStream@@QAE?AW4Status@1@XZ",
        }
        owners["editorkeyvalues.obj"] = {
            "?LoadFromFile@CKeyValues@@QAE_NPBD@Z", "?SaveToFile@CKeyValues@@QAE_NPBD@Z",
        }
        # Both original objects emitted the same inline methods.
        owners["viewportprojection.obj"] = {"?IsGeometryEnabled@CQP2EditorViewport@@QAE_NW4GeometryTypeFlag_t@@@Z"}
        owners["viewportkeyboard.obj"] = {"?MarkVoxelDataDirty@CQP2EditorViewport@@QAEXXZ"}
    moved = statics.copy()
    if name == "viewport":
        # The editor takes dimensions to avoid mathlib's unrelated Camera_t().
        camera = Object("editorcamera.obj")
        assert "??0Camera_t@@QAE@HH@Z" in camera.public()
        assert "??0Camera_t@@QAE@XZ" not in camera.public()
        moved.add("??0Camera_t@@QAE@XZ")
    for owner, keys in owners.items():
        obj = Object(owner)
        missing = keys - obj.public()
        assert not missing, (owner, missing)
        for key in metadata & keys:
            assert event_data(old, key) == event_data(obj, key), key
        moved.update(keys)
    assert moved <= old.public(), name
    if name == "viewport":
        return check_viewport(old, new, moved)
    if name == "puzzlemaker_internal":
        return check_service(old, new, moved)
    assert old.public() - moved == new.public(), name
    moved_refs = 0
    symbols = {new.symbols[i].name: new.symbols[i] for sec in new.sections.values()
               for i in sec.symbols}
    addresses = {}
    pairs = []
    instructions = tables = 0
    for k, section in old.sections.items():
        if not section.size:
            continue
        first, *rest = section.symbols
        key = old.source_name(first)
        if key in moved:
            assert section.name.startswith(".text") or key in metadata or key in statics, key
            # The input switches include local jump tables in the same section.
            assert all(old.symbols[i].storage != 2 for i in rest), key
            moved_refs += len(section.relocations)
            continue
        target = symbols[key]
        j = target.section
        rebuilt = new.sections[j]
        start = target.offset - old.symbols[first].offset
        assert rebuilt.name == section.name and start >= 0, key
        assert rebuilt.alignment >= section.alignment and start % section.alignment == 0, key
        if not section.name.startswith(".text"):
            # LLVM may combine several local data sections into a single section.
            stop = start + section.size
            assert stop <= rebuilt.size and section.data == rebuilt.data[start:stop], key
            for i in section.symbols:
                other = symbols[old.source_name(i)]
                assert other.section == j and other.offset == start + old.symbols[i].offset, key
            pairs.extend((k, off, j, start + off) for off in section.relocations)
            continue

        # Each original code section has one function, sometimes followed by tables.
        end = min((old.symbols[i].offset for i in rest if old.symbols[i].storage == 3),
                  default=section.size)
        before, src, _, left = decode(section, 0, end)
        after, dst, stop, right = decode(rebuilt, start, count=len(before))
        assert before == after and len(left) == len(right), key
        instructions += len(before)
        for a, b in zip(src, dst):
            addresses[k, a] = (j, b)
        pairs.extend((k, a, j, b) for a, b in zip(left, right))
        if end == section.size:
            continue
        tables += 1
        table = (stop + 3) & ~3
        contents = bytearray(rebuilt.data[table:table + section.size - end])
        for off in range(end, section.size):
            addresses[k, off] = (j, table + off - end)
            if off in section.relocations:
                pairs.append((k, off, j, table + off - end))
                contents[off - end:off - end + 4] = bytes(4)
        assert section.data[end:] == contents, key

    # Every reference must point to the same named symbol and addend, or to the
    # corresponding local instruction/table byte when assemblers use section offsets.
    assert len(pairs) + moved_refs == sum(len(s.relocations) for s in old.sections.values())
    assert len(pairs) == sum(len(s.relocations) for s in new.sections.values())
    for k, a, j, b in pairs:
        src = old.sections[k]
        dst = new.sections[j]
        i, kind = src.relocations[a]
        other, new_kind = dst.relocations[b]
        assert kind == new_kind
        add = struct.unpack_from("<i", src.data, a)[0]
        new_add = struct.unpack_from("<i", dst.data, b)[0]
        ref = old.symbols[i]
        rebuilt = new.symbols[other]
        if (ref.storage in (3, 6) and not ref.kind
                and old.sections[ref.section].name.startswith(".text")):
            assert addresses[ref.section, ref.offset + add] == (
                rebuilt.section, rebuilt.offset + new_add), ref.name
        else:
            assert (old.source_name(i), add) == (rebuilt.name, new_add), ref.name
    print(f"{name} matched {instructions} instructions, {len(pairs)} references, "
          f"{tables} embedded table regions")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) < 2:
        sys.exit("Run python compare_assembly.py <module> ... without optimization")
    for module in sys.argv[1:]:
        compare(module)
