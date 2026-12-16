# Win32 Puzzle Maker

Portal 2 links Puzzle Maker into `client.dll`. The original VPC is missing.
The build script compiles grid math, selection bounds, item connections,
the plane, solid and item exporters, both button classes, the catapult
and its target, the dropper base class, cubes, cube and gel dispensers,
gel splats, light strips, light bridges, stairs, angled and flip panels,
piston and rail platforms, glass and grating barriers, fizzlers, laser fields,
their handles, laser emitters, Excursion Funnels, goo, entrance and exit
doors, the indicator texture manager, indicator connections, the turret
placement preview, editor keyboard shortcuts, puzzle save upgrades,
the base renderable, labels, panels, push buttons, checkboxes, draggable
palette buttons, item palette, viewport borders, toolbar, main menu,
context menus, submenus, submenu items, timer control, connection preview,
budget bar, UI callbacks, editor actions, undo history, brush creation,
geometry batches, drawing helpers, brush budget estimation, 3DS selection
meshes, JPEG previews, shared editor utilities, the UI manager and the
debug library check. All 72 original code-bearing modules build locally.
The factory and main window each span two objects. The editor service spans
fifteen. Nineteen more objects implement widgets, vectors, viewport cursors,
startup, camera controls, transforms, projection, selection, mouse input,
keyboard commands, render passes, drawing, scene rendering, overlays,
voxel shading, textured surfaces and scene dispatch. Four objects implement
graphics state, render settings, texture creation and model loading. Three
more handle geometry submission, model setup and drawing. The library
contains 150 objects built entirely from C++ sources.
The C++ sources include the complete item factory and item base.

`mainwindow.cpp` constructs the game window, initializes the editor globals
and implements the puzzle metadata setters, viewport preferences, file path
handling and Win32 tool launch, polling, pipe reads and cleanup. The chamber
constructor lives in `chamberlifetime.cpp`. The viewport constructor and
destructor come from `viewportstartup.cpp`.
The chamber owns the per-cell collision lists. Headless unit tests use
`tests/chamber_fixture.h` to supply their own chamber without game services.

`editorservice.cpp` polls compiler and publishing processes, translates keys
and mouse buttons, and drains the event queue. A newly started tool can
finish in the same frame. Events that are still waiting go back into the
queue in order after the pass. The seven input callbacks handle keyboard,
mouse, wheel and cursor input. `QEvent::Process` routes close requests to the
window and ten other event types to the viewport. Enabling or disabling
input queues an enter or leave event. Shutdown queues a close event and
drains the queue immediately.

`editorstate.cpp` starts, cancels and reports preview builds. It also
provides chamber and preview status, item validation, budget checks, puzzle
metadata, tags, save upgrades, developer publishing and autosaves. A failed
autosave leaves the timer due. The screenshot completion handler clears the
pending flags before capture and only calls back after a successful JPEG.
The pending save indicator expires after two seconds or on deactivation.

`editorfiles.cpp` handles new chambers, loading and developer commands.
The account folder comes from the last component of the engine save path.
The developer save command uses the title to restore the normal file name.

`editormetadata.cpp` applies the window metadata and schedules screenshots.
The editor uses the low 32 bits of the Workshop ID and both 64-bit timestamps.
Named screenshots use the puzzle file's base name. A request without a
puzzle name uses `untitled.jpg`.

`editorsave.cpp` queues the save dialog for an untitled chamber. A new
file name uses the creation timestamp and clears the Workshop ID. A failed
write leaves the save indicator active and skips cleanup. A successful
write copies the preview map if available, attempts to copy the temporary
screenshot and removes the account's autosave.

`editorpresentation.cpp` handles activation, visibility, level readiness,
menu cancellation, quit requests, localization, text measurement and editor
sounds. The public visibility query calls `FrameUpdate(false)`. Its internal
counterpart checks the level, show flag and fade without advancing a frame.
The sound precache releases its temporary KeyValues tree after visiting the
top-level sound definitions.

`editorframe.cpp` advances the visibility fade once per engine frame. It
updates the zoom, pause state, material queue, input ownership and co-op
events at the transition boundaries. It polls tools and updates the save
timer even while hidden. Visible frames also run autosaves, dispatch pending
events, advance the window timer and resize the viewport.

`editorpasses.cpp` draws the depth, main, flashlight and glow passes. It
updates the pending screenshot before drawing the glow. The service owns the two
light textures and the depth and freeze-frame materials.

`editorstartup.cpp` creates the window, initializes the viewport, checks
for autosaves and centers the cursor. It sets up the materials and both
light textures. Scheme changes refresh the eight font slots before the UI
manager resizes to the current screen.

`editorlevels.cpp` loads models before textures. Level shutdown unpauses
the game, clears the level-ready flag and releases the loaded resources.
The handle tables survive so the next level can reuse them.

`editorlight.cpp` translates the viewport's shadow camera into the engine
flashlight state. It preserves the requested map resolution and sets the
orientation, clip planes, field of view, attenuation, depth bias, light
texture and brightness.

`editoroverlay.cpp` captures a snapshot once when the world needs drawing.
It restores the foreground matrices before drawing queued VGUI text, then
fades and zooms the snapshot during transitions. The frame counters reset
after the overlay.

`editorresources.cpp` converts model and texture paths and appends resources
to separate handle tables. The viewport caches names. The service returns
a rate of 1 and disables looping for invalid model handles.

`editormodel.cpp` uses the engine model cache for studio models and checks
for the error model. It queries sequence rates and looping flags from the
studio header. Selection models use `Reader3DS`. If opening or reading a mesh
fails, six quads form a pickable cube with coordinates from -0.2 to 0.2.
Each load attempt is cached until the model is unloaded.

`editormodelsetup.cpp` uses the engine's default client renderable. It
resolves selection meshes under `models/puzzlemaker/` and checks the prop
directory before falling back to handles. The renderable reports an identity
transform. Bone setup uses the placement matrix's origin and angles, a scale
of 1/128 and the root LOD's vertex mask. Negative sequences keep the initial
pose and out-of-range positive indices use sequence zero. Missing output,
model, studio header or hardware data causes bone setup to return false.

`editormodelrender.cpp` emits selection triangles or their three edges. It
draws props with directional and ambient lighting and handles with full
ambient light. Studio drawing saves the model and view matrices, locks the
model cache, submits the pose and restores the previous matrix mode.
An unknown display-list handle skips the draw and closes the render state.

`editorgeometry.cpp` submits lines, triangles and quads through the SDK mesh
builder. It ignores nested starts and vertices beyond the requested count.
Each batch starts with the white material and selects the requested texture
at draw time when texturing is enabled.

`editortexture.cpp` resolves relative texture names once. It looks for the
VTF in `materials/models/props_map_editor/` and falls back to the handle
directory. It creates unlit and flashlight materials. The current material
override takes precedence over both.

`editorgraphics.cpp` manages the render context and matrix stacks. Each
scope reads the viewport dimensions and shadow direction, flips culling
and pushes identity matrices for projection, model and view. Leaving the
scope pops the matrices, restores culling and releases the context.
`editorrenderstate.cpp` handles depth, color, fog, texture coordinates,
buffer clearing and selection queries. The glow pass skips depth and fog
overrides.

`editorevents.cpp` implements the event constructors, destructors, accessors
and point arithmetic. It instantiates the Win32 event queue from
`tier0/tslist.h`. The deferred list uses `CUtlVector` in `editorservice.cpp`.
Viewport input is handled in `viewportmouse.cpp` and `viewportkeyboard.cpp`.

`puzzlemaker_internal.cpp` owns the global editor service and its public
interface pointer. Construction reserves model and texture handle zero for
`models/error.mdl` and `vgui/white` before allocating the graphics state.
The destructor discards queued events without dispatching callbacks. It
then releases models, textures, the window and graphics state in that order.
The compiler supplies the container helpers and member destructors.

`editorwidgets.cpp` provides the Win32 widget, font and timer helpers.
The cursor stack keeps a base arrow under nested overrides. Standard shapes
map to VGUI cursors, and custom handles pass through to the editor frame.
Windows reads hotspots from the `.cur` files. This object uses `/arch:IA32`
so the elapsed timer can convert milliseconds to a 64-bit integer with the
VC10 runtime. The other editor objects retain their SSE2 settings.

`viewportcursors.cpp` loads 11 tool cursors and 20 directional cursors.
Extrusion projects the selection normal or movement direction onto the
camera plane and picks the nearest double-headed arrow in nine-degree steps.
The viewport constructor and destructor still own the cursor vector.
Cursor nudges follow the camera yaw, stepping on both axes at exact
diagonals. A pitch beyond 45 degrees in either direction changes in/out
movement to vertical steps. Floor movement ignores pitch. Each axis stops
at the chamber boundary, and extending a selection retains its anchor.

`viewportinit.cpp` implements viewport startup, resizing and the Win32
`QColor` helpers. Startup loads the grate, both grid sets and the logo,
pairs the item and tool meshes with their selection meshes, preloads
sounds and indicator textures, and initializes the UI and fog settings.
The viewport caches models and textures in separate maps keyed by name.
The live viewport owns the maps, grid vectors and UI manager. The render batch reads the size of the texture map.
Resizing clamps the widget height to at least one pixel. The next frame
applies the new dimensions to the UI.

`editorvectors.cpp` implements the editor's 2D, 3D and 4D vector helpers.
Normalization calls the engine's `VectorNormalize`. Converting a 4D vector
to 3D copies its first three coordinates without dividing by the fourth.

`viewportcamera.cpp` updates the UI dimensions and camera each frame.
It implements keyboard nudges, orbit, pan, zoom, pivot changes and reset.
Releasing a drag starts a flick only when the last displacement exceeds
one pixel. Pan, zoom and orbit decay at different rates. The frame code
applies the shadow and main camera matrices inside the editor's matrix
stack. The shadow camera uses the main pivot and scaled zoom and angles.
Its viewport uses the shadow map width for both dimensions.

`cameratransform.cpp` uses the engine's `VMatrix` operations for the
row-major editor matrices. The camera takes its axes from the view matrix
and its position from the inverse. The four side planes retain the
magnitude of their cross products. The fifth plane clips at the near
distance. The debug drawing helper connects the two rectangles at the
requested depths with four lines.
`editorcamera.cpp` initializes both cameras with a zero transform, a unit
distance, a 20-degree field of view on each axis and a 1024 by 1024 viewport.
The constructor takes two dimensions so its Win32 symbol is distinct from
the unrelated camera in the material controls library. The client map check
verifies the editor constructor and the viewport constructor separately.

`viewportstartup.cpp` constructs the live 640 by 480 viewport, its two
resource maps, UI manager and vectors. After resetting the chamber it clears
the shadow camera dimensions, centers the cursor, initializes timers and
display options, and indexes picking metadata by render name. The default
viewport used in test fixtures skips this live editor setup.

The destructor releases cursors, sorted items, picking details, the UI
manager, both resource maps, the grid vectors and face history in the
original Win32 order. It also deletes the two timers allocated by the
live constructor. An ownership flag occupies one former padding byte.
A copied viewport borrows the original resources and leaves them intact
on destruction. The editor service probe owns its replacement sorted list
separately. The existing game shutdown path still queues a close event.

`viewport.cpp` provides `GetViewport`, the shared UI and operation state,
shadow settings, resource paths and the 15 picking entries. The compiler
emits the container helpers and local constants from the C++ sources.

`viewportprojection.cpp` projects points with the main or active camera.
The screen center uses integer division for projection and floating-point
division for unprojection. A zero depth requests a one-pixel selection
pass. The nearest depth maps back to a world position, with (-1, -1, -1)
for a miss. Face picking prioritizes handles over ordinary geometry.
Each query bounds the variable-length hit records to 1,024 words.
The C++ code also intersects drag rays with planes and handles surface
visibility, outline fading and shadow culling. The renderer in
`viewportdispatch.cpp` coordinates the selection pass. The viewport
decodes the resulting names into a model or
surface, cell coordinates, barrier offset and optional side override. A
new selection sets both endpoints. Extending a valid selection keeps its
original anchor. Hover queries leave the selection and handle index alone.

`viewportselection.cpp` handles selection clearing, portalability, filling
and carving. Surface edits use extrusion batches. Volume edits use the
selection bounds. The hover code checks the UI and viewport borders before
picking a face, then chooses a cursor based on the hit and held modifiers.
Space enables extrusion. A surface whose normal has an absolute dot product
of 0.97 or more with the camera direction cannot be dragged.

Volume drags project three axes and ignore the shortest when it faces the
camera or lies within ten degrees of another projected axis. The first
successful step locks the direction. Dragging back toward the starting point
undoes one extrusion at a time. Resize handles use a copy of the starting
selection and clamp each corner to the chamber and the opposite corner.

`viewportmouse.cpp` routes presses according to the held buttons, giving
middle priority over right and right over left. Releases use the button
that changed. A press handled by the UI prevents a viewport drag. Middle
starts an orbit, Shift+middle and right start a pan, and releasing middle
can carry the motion into a flick. Drag selection samples the rendered
scene at intervals of at least 15 ms. Left-click selects a face or starts a drag.
Shift extends the selection, and Control copies a movable item when the
item allows it. Releasing a resize handle restores the snapshot before
committing changed bounds. Background clicks clear the selection below
seven pixels of travel. A right-click can open a menu through seven
pixels of travel unless the release starts a flick.

Click placement and palette dragging keep separate item indices. Both
check the selected face for an existing item before creating a new one.
A click sends the movement notification immediately and locks the item.
A drag keeps the preview over the background until the first placement.
Further surface hits move that item using the same pick result. Dragging
the height handle on a linked Faith Plate adjusts only its vertical position.

Wheel zoom is disabled during orbit and pan. Each event changes the
distance by at most one wheel step. Automatic mode keeps its current
zoom target until the cursor moves at least 20 pixels between events.
Control temporarily inverts the target. An empty tick skips the pan
calculation so that a zero distance change cannot produce a division
by zero.

`viewportrender.cpp` sets up the model, view and projection matrices for
five passes. Each pass restricts which geometry can be enabled. The first
four set a pass-specific bit and clear it on exit. Only pass 3 uses the
shadow camera. The foreground draws the visible UI and clears the drag
delta even when the UI is hidden. Fog uses separate settings for chamber
surfaces and items.

`viewportdrawing.cpp` converts top-left UI coordinates to bottom-left
render coordinates. Thin lines and box outlines use a half-pixel translation.
Thick axis-aligned lines use filled rectangles. The radial background uses
36 triangles and temporarily disables depth writes.

The handle selection regions carry the IDs used by the picking pass.
The five-way handle has a separate center and a dead zone. The rotation
handle uses 72 five-degree sectors, reduced to eight sectors with Shift.
Resize grips appear outside opposite corners of volume selections. The
backface outline checks adjacent cells and item embedding before drawing
dotted edges.

`viewportscene.cpp` draws the visible and selection models. Picking uses the
selection mesh and records the item ID and voxel coordinates. The cursor
preview rotates with the camera and uses the viewport pulse for opacity.
During placement, a valid surface can override the selection tint. A face
selection checks its boundary and orientation, while a volume can touch
either side of a face. Screenshot capture suppresses the selection tint.

Soft shadows use eight translucent layers. The first open voxel in each
column determines its strength. A corner receives shadow if any of the four
adjacent columns reaches that layer. Alternating the starting vertex changes
the diagonal used to interpolate opacity.

`viewportoverlay.cpp` draws profile lines, selection highlights and the
pick boxes along the four edges of a face or twelve edges of a volume.
Extrusion guides animate along the active normal. The dotted trail runs
back to the starting face. If one anchor collides, the editor highlights
all anchor cells of the item and draws each shared cell once.

Resetting the view and selection leaves the grid intact. Creating a new
chamber first assigns material and shading values in pairs for each axis
of the inner 25 by 25 by 25 cells, then clears selection and resets the view.

`viewportshading.cpp` calculates four corner values per face, each capped at
three. Floors sample the eight surrounding cells and, when there is room
below the ceiling, the nine cells in the layer above. Walls give double
weight to the cell above and clear the two upper corners on the top row.
Ceiling faces receive no ambient shading.

An outline follows an edge only when the neighboring cell and the cell
behind it are both solid. Each edge contributes two quads. The bevel
lighting uses the area of the unfaded face. The renderer shortens the ends
at open joints before fading the strip. Picking and shadow passes skip
this geometry.

`viewportvoxels.cpp` draws opaque chamber faces in grid order. The main
pass selects a grid texture according to portalability and material, or the
goo texture for submerged cells. An invalid material index skips the face.
The four cached corner values select brightness levels of 100, 95, 88 and
72 percent. The renderer rotates the corners into texture order and averages
each RGBA channel for the shared center of the four triangles. The outline
batch is submitted before the textured surfaces.

The picking pass emits the face quad with four nested names for orientation
and cell coordinates. The shadow pass emits a box 0.15 cells thick. Dragging
an item handle or extruding a selection suppresses voxel picking.

`viewportdispatch.cpp` draws item handles and coordinates the 3D scene.
Directional and position grips fade as the camera approaches their
mounting plane. Picking while dragging uses the corresponding selection
mesh. Shift selects the 45-degree rotation guide. The catapult grip
uses the connected plate's handle position and requires a valid link.

The scene refreshes dirty voxel data before starting a render pass. It
draws the chamber, sorts the items once, then reuses that order for
opaque, translucent and obscured geometry and the final icons. Selection
and resize handles also run during picking. Connections, debug overlays
and extrusion hints precede the icons. The cursor preview is omitted
during picking.

`viewportkeyboard.cpp` handles key presses and releases and dispatches
the actions shared with toolbar and menu callbacks. During an item drag,
pressing Control converts a move into a copy. A second press after release
can stamp a new copy. Holding Control through a key repeat does not create
another item. Undo cancels a pending action before replaying history.

For screen-relative arrow movement, Shift moves the current endpoint,
Alt moves the anchor and Shift+Alt moves both together only if they fit.
Diagonal movement uses a five-degree window on each side of the diagonal,
excluding its edges. With diagonals disabled, exactly 315 degrees produces
a zero horizontal step. The numbered item actions remain inactive, and
F11 retains the original unfinished export warning.

The C++ service implements the public `IPuzzleMaker` interface. Standalone
probes use `tests/service_fixture.h` and `tests/viewport_fixture.h` to fail on
unexpected virtual calls into game services. The comparison build checks the
55 service and 20 viewport slots emitted for the cube probe against the
original Win32 objects, including their order.

`mainwindow_state.cpp` implements all 58 named, non-inline main-window
methods. These cover timers, preferences, chamber creation and loading, manual
saves, autosaves and recovery, binary copying, VMF export, the VBSP, VVIS
and VRAD pipeline, preview and publishing controls, and the close event.
The game has no desktop geometry or file-picker backend. The corresponding
hooks preserve the behavior of the supplied Win32 build. The build compares
the constructor and decorated method names against the original and verifies
the linked client map.

The Win32 startup check looks for `puzzles\autosave.p2c.p2c`. The normal
autosave uses `puzzles\<user>\autosave.p2c`, and opening that relative
path restores a timestamp-based filename and marks the chamber dirty. These
are separate paths in the reference. Cleanup skips a folder that would be
truncated by the 260-byte Win32 path buffer.

Thirty-five C++ files implement 129 chamber methods and the constructor.
This includes both overloads of `GetVoxel` and `GetVoxelExtraData`.
The editor uses the C++ file and stream routines in `editorfilebuffer.cpp`
and `editorkeyvalues.cpp`. The file writer tests access with one zero byte.
Closing a writable file replaces that byte with the buffered payload.
KeyValues reads use the game filesystem and switch the binary buffer to
CRLF text before parsing. The antline frame clocks live in `chamberprogress.cpp`.
The compiler emits container operations from the SDK templates.

- `chamberlifetime.cpp` creates the initial 8 by 6 by 4 chamber and reserves
  face IDs. The Win32 modification callback is empty. `MarkAllDirty` calls
  the window directly. The checker compares the virtual table and runtime
  type information with the original object.
- `chamberwrite.cpp` writes version 14 puzzles with escaped metadata, the
  solid layer, three portalability layers and item data. Planes start at
  Z0 and rows run from the highest Y down to Y0. Each row begins with
  `f` so KeyValues preserves leading zeroes.
- `chamberread.cpp` runs the existing upgrade steps for older puzzles.
  It checks the application ID, version, dimensions and any supplied grid
  before resetting the current chamber. Dimensions must be integers from
  1 through 25. Each layer includes the boundary cells on all three axes.
  Missing timestamps fall back to the file modification time.
- `chambergoo.cpp` batches visible goo faces. When a selected item can
  anchor on goo, the picking pass also includes hidden top cells.
- `chamberantlines.cpp` draws the routing map once generation and neighbor
  linking finish. Triangles show direction and cost. Yellow squares mark
  crossings.
- `chamberstate.cpp` tracks edits, preview status, compile time and export IDs.
  Opposite sides of a shared face export under the same ID.
- `chambervoxels.cpp` clamps each chamber dimension to 1 through 25.
  The grid has 26 cells per axis to hold the outer faces. Queries treat
  positions outside the chamber as solid and free of goo. Each cell has
  a six-bit surface mask and four two-bit shading values per face.
- `chamberselection.cpp` checks the inclusive bounds computed by the carat,
  distinguishes surface and volume selections and measures solidity.
- `chamberportal.cpp` reads and writes shared face properties. A negative
  face uses the next cell's slot along its axis. A volume counts both
  sides of interior faces. A surface counts only the current direction.
- `chambercarat.cpp` records the old and new endpoints for undo. Selecting
  the whole volume moves the carat before selecting items in the chamber.
- `chamberfaces.cpp` changes the selected faces through the action manager.
  Volume inversion visits a shared interior face twice, preserving its
  original value. Moving a wall also updates the perpendicular faces.
- `chambercopy.cpp` checks exposed solids, removes eligible items and
  copies voxels. Overlapping moves copy the leading slice first along
  the direction of travel so each source retains its original solidity.
- `chamberflood.cpp` selects the bounding rectangle of connected exposed
  cells on a plane. Goo can spread through connected empty cells up to
  the starting height, submerging lower layers of surface goo.
- `chamberbounds.cpp` finds the leading and trailing planes of a volume
  and checks how far the chamber can expand along the selected axis.
- `chamberanchors.cpp` checks whether an extrusion would push an anchor
  into solid geometry. It moves attached items and accounts for items
  anchored to the outside of a volume.
- `chambersize.cpp` inserts and trims outer layers. Moving the origin
  shifts the selection, items and camera. Trimming stops at one cell per
  axis so an entirely solid chamber cannot cause an endless resize loop.
- `chamberextrusion.cpp` groups solid, void and volume edits into undo
  batches and requests an item update after each successful extrusion.
- `chamberpieces.cpp` places items at the start of the selection and handles
  numbered shortcuts, removal, movement and configuration. When the voxel
  and orientation are unchanged, movement ignores local offsets of at most
  0.01 on each axis. The return value stays false even after a move.
- `chamberlinks.cpp` resolves the sender and receiver before connecting
  items. Tractor beams open the connection menu. Other links enter the
  undo history through a placement action.
- `chamberqueries.cpp` checks embedded items and small grid surfaces.
  It finds the last open cell before a wall, with optional stops for
  barriers, light bridges and goo.
- `chamberdelete.cpp` counts anchored items and handles double-click
  selection and deletion. It collects the IDs of items mounted on the
  outside of a volume before removal can change the item list.
- `chambercollision.cpp` stores collision lists at coordinates from -35
  through 59 on each axis. Clearing the grid visits only recorded entries.
  A cell touched repeatedly releases its list once.
- `chamberlayouts.cpp` creates the axes, box and random test layouts.
  The text map shows the bottom layer with one row per X coordinate.
  It uses `+=` because this tree's `CUtlString::Append` changes a temporary
  copy and previously left the map with only its initial newline.
- `chambercache.cpp` rebuilds the visible face mask and corner shading.
  Each frame advances surface generation or connects neighboring surfaces,
  then refreshes the export limit.
- `chamberinit.cpp` clears the editable grid, preserves the outer layer of
  shared faces and sets up the default 8 by 6 by 4 chamber. A new chamber
  gets two doors, an observation room and a 15-second compile estimate.
- `chambernodes.cpp` projects indicator line (antline) positions onto the
  8 by 8 grid of a voxel face. Each collision patch covers two by two
  nodes. Invalid grid indices return a null node.
- `chamberprogress.cpp` shares a per-frame time budget between surface
  generation, linking and path searches. Clearing search costs preserves
  the connections and occupancy flags. `chambercache.cpp` advances one
  surface pass per frame before updating the export limit.
- `chambergenerate.cpp` visits cells in X, Y, Z order and keeps a cursor
  for the next frame. Exposed faces reuse their node grids. Faces in goo
  retain their surface record with no routing nodes.
- `chamberneighbors.cpp` links the four edges of each face. Flat joins
  wrap the node indices. At corners a half-step on each face identifies
  the adjoining node.
- `chambermaterials.cpp` selects white and black materials for the six
  grid types. Overlay queries append the shared face ID followed by IDs
  of matching brush fragments in creation order.
- `chamberbrushes.cpp` writes 128-unit solids in the original plane order.
  Faces beside open space use the shared grid ID. Hidden faces get a new
  ID. Goo takes priority over the no-draw and grid materials.
- `chamberlights.cpp` implements the optional ambient lighting pass.
  The standalone probe calls it directly. The standard world export
  leaves lighting to the item exporter.
- `chamberworld.cpp` exports the outer shell and exposed solids, skipping
  cells occupied by embedded items. Goo columns extend to the solid below.
  Pools at different heights use the cheaper material.
- `chamberexport.cpp` resets IDs and counters for each export, writes the
  world before item entities and appends the camera and cordon settings.
  A null output collects limits for the budget display.
- `chamberfile.cpp` writes the VMF text through the editor file buffer
  without a trailing null byte.

The comparison fixture `recovered/datamodel.s` stays outside the library.
It retains the original inline helpers, constants and static initializers.
The assembly uses AT&T syntax and MSVC linkage names from the supplied
Win32 library. Each function uses instruction mnemonics and symbolic branch
targets. Data directives define constants, tables and initializers.
The source targets the existing x86 ABI. Local symbol names and labels
include indices from the original object for comparison. The reference
build verifies that the omitted `keyvalues_qt.obj`
contains only metadata. The script leaves the supplied library and installed
game unchanged.

## Build and compare

The normal client build and editor probes require no assembler for Puzzle
Maker. Only `-CheckAssembly` uses Zig 0.13.0, Python and iced-x86. Pass
`-Zig` with the path to `zig.exe` or put it on PATH. The script first
checks the local Python installation shown below.

```powershell
$env:PYTHONPATH = "$env:TEMP\pm-compiler"
python -m pip install --target $env:PYTHONPATH ziglang==0.13.0 iced-x86==1.21.0
```

Use `-BuildOnly` to produce `puzzlemaker_lib.lib` without any reference
library, probe binaries or game runtime. The default comparison build
links the probe programs against the supplied archive and again against the
new one. Add `-CheckAssembly` to compare the original and rebuilt objects
with `tests/compare_assembly.py`. The checker compares public names, data,
instructions, control flow and relocations. It allows equivalent branch
widths, x87 register spellings and section offsets.
The fixture has 6,134 original instructions, 510 references and no embedded
table regions. The checker verifies the C++ file and stream symbols and
compares both antline clock defaults with the original object.
For the C++ viewport, the checker verifies
ownership of all 221 named methods, the constructor and destructor, the
global accessor and 28 public variables. It compares 23 static defaults
with the supplied object. The startup probe checks the four paths and
the picking table at runtime. The checker verifies that `mainwindow.obj`
defines all 21 methods moved from these objects, including six metadata
setters previously emitted by both the editor service and the chamber.
It requires 15 service methods and `QEvent::Process` in `editorservice.obj`,
19 methods in `editorstate.obj`, 20 in `editorpresentation.obj`, two in
`editorframe.obj`, five in `editorpasses.obj` and five in `editorresources.obj`.
The checker also requires seven methods in `editorfiles.obj`, two in
`editormetadata.obj` and one in `editorsave.obj`. The client map checks
the eight public file methods and 42 of the 51 methods in the state,
presentation, frame, passes and resources objects.
The other nine are available in the archive and can be inlined or omitted
by the linker. The checker and client map also verify all seven methods
in `editorlevels.obj`, `editorstartup.obj`, `editorlight.obj` and
`editoroverlay.obj`.
The checker verifies 15 graphics functions, 24 render state functions,
six texture functions and six model functions. It also compares the texture
virtual table and runtime type information, including the resolved deleting
destructor. The client map checks 26 symbols across those four objects.
The model checks compare both virtual tables against the Win32 renderable,
including the inherited slots and deleting destructor. They verify the
32 SDK mesh builder methods, the inline line helper, the model and geometry
functions and the original defaults for the transform and sequence override.
The client map checks 11 geometry and model symbols.
It verifies the event and container symbols and compares all seven event
virtual tables and their runtime type information, including the resolved
destructor targets. For the 93 widget and cursor definitions it checks
the C++ symbols and verifies that the private cursor stack, guard and
cleanup function have no remaining direct users in assembly.
The checker also verifies the 95 definitions moved into `viewportinit.obj`,
including repeated color methods and container operations. The client map
must resolve both model loader overloads, the texture loader, initialization,
resizing and `QColor::lighter` to this object.
The checker verifies 39 viewport camera methods, 48 vector definitions
and 14 matrix, transform and frustum definitions across the three original
objects. The camera object provides the inline 2D
constructors and assignment operator used by the motion code.
It checks the eleven projection, picking and visibility methods and seven
cursor movement methods.
It also checks that `viewportselection.obj` provides the 30 selection, hover,
input and drag methods and `viewportmouse.obj` provides 29 mouse, menu,
connection and item placement methods. It verifies all 35 keyboard methods
in `viewportkeyboard.obj`, including the voxel invalidation method previously
emitted by both the viewport and the chamber. It also checks both copies
of the geometry query against `viewportprojection.obj` and verifies the 18
methods in `viewportrender.obj`.
It verifies the 15 drawing methods in `viewportdrawing.obj`. The client
link map must resolve the public drawing calls and the private backdrop,
handle, backface and resize routines to this object.
The checker verifies 11 scene methods in `viewportscene.obj`. The client
link map checks the model, cursor preview, surface color, face highlight
and soft shadow entry points. The simple and hard shadow routines are
present in the archive and exercised separately in the scene probe.
The checker verifies all 12 overlay methods in `viewportoverlay.obj`. The client map must resolve chamber reset,
voxel decorators, the selection mesh, surface and volume highlights and
both extrusion and collision hints to that object.
The archive and client map must both resolve `VertexShading` and
`DrawOutline` to `viewportshading.obj`. They also check that
`DrawTexturedSquareXYShaded` and `DrawOpaqueVoxels` come from
`viewportvoxels.obj`. Constant tables replace the two local wall color
helpers and their cached palettes. Both `DrawHandles` and `Draw3DScene`
must resolve to `viewportdispatch.obj`.
For the C++ editor service, the checker verifies ownership of all 85 named
methods, both virtual tables and their runtime type information. It checks
the 176-byte service allocation, interface pointer, startup registration
and exit cleanup. It requires the startup model to use `models/error.mdl`
and preserves the original `error.mdl` basename check in `CPuzzleModel::IsValid`.
The client map must resolve the constructor, destructor, virtual table and
both globals to `puzzlemaker_internal.obj`.

Run from the repository root with Visual Studio 2022 x86 tools installed.
The script uses the VC10 and Windows SDK 7.1 headers and libraries under
`$env:TEMP\portal2-win7-sdk-71\tools` and runtime DLLs from `C:\Portal2\bin`.
Override those paths with `-SdkRoot` and `-GameBin` if needed.
The JPEG probe uses the client's SafeSEH-compatible bitmap library under
`$env:TEMP\portal2-extra-build\bitmap-safeseh\bin\bitmap.lib`. Pass
`-BitmapLibrary` to select another compatible build.

```powershell
powershell -NoProfile -File .\puzzlemaker\build_editor.ps1
```

To test a client produced by `build_all.bat`, pass its linker response file
and the matching bitmap library. The relink writes the DLL and symbol map
to a fresh directory. Keep the referenced client objects available. The
script checks 147 editor objects in the link map. It excludes the common
debug library check and two objects tested directly by the probes. It
also confirms that the assembly fixture stays out of the client and checks
that the C++ window constructor, globals, viewport preferences, file and
process helpers and window methods are linked.
It does not launch the game.

```powershell
$build = Join-Path .\out\win32 (Get-Content .\out\win32\latest.txt -Raw).Trim()
powershell -NoProfile -File .\puzzlemaker\build_editor.ps1 -SdkRoot "$PWD\.build-tools\sdk" -BitmapLibrary "$PWD\$build\lib\bitmap.lib" -ClientLinkResponse "$PWD\$build\client\link.rsp"
```

The script prints the temporary output directory and compares 4,721 lines
from probes linked against each library. These include all 36 pairs of
selection faces with 125 drag offsets per pair. The probe supplies three
small geometry helpers to avoid pulling in the entire editor.

The export probe compares another 9,720 lines. It covers ten texture
alignment modes, six face directions, beveled and straight sides, boxes
at texture boundaries and seven texture justification modes on a
sloped face. The probe supplies a deterministic ID allocator and brush
side counter. The in-game check uses the real chamber services.

The brush creation and rendering probe compares 9,701 lines. It exports
pedestals and centered triggers in 24 orientations, checks all six face
directions for flip panels, barriers, fizzlers and laser fields, and
compares full and partial face IDs. Two adjacent embedded voxels should
produce ten exposed brushes. The test also covers small grids, portalable
surfaces, goo materials and fractional trigger heights.

The same probe records the drawing calls for triangles, quads and textured
surfaces. It checks colors, vertices, texture coordinates, binding order,
list resizing and cleanup with zero, one, seven and 257 texture slots.
A textured surface uses four triangles sharing a center vertex. A plain
quad submits four corners and reserves six vertices for triangulation.
These comparisons cover the commands sent to the renderer. They do not
compare screenshots.

The drawing probe compares 834 lines from the editor's rendering helpers.
It records the draw calls for box faces, quads, axes, dotted arcs and
connection lines. It also checks selection opacity, color interpolation,
plane clipping, projected dash lengths and widths of one to three pixels.
The test supplies a camera and deterministic screen projection.

The brush budget probe compares 895 lines. It checks polygon clipping,
normal snapping, edge lengths near 16 units, bevel generation and 24
rectangular solids. The supplied estimator clips each face against its
own inverse plane when processing other non-bevel sides. The rebuilt
estimator preserves this behavior because it affects the side counts.
The probe reads nested instances from an in-memory filesystem and checks
hidden groups, missing files and the handling of leaf values. The separate
`-guards` run checks malformed planes and a self-referencing instance.
The rebuilt reader skips malformed planes, limits traversal depth to 64
and stops recursive file references along the active path.

The 3DS probe compares 828 lines for four selection meshes with three to
256 vertices. It checks positions, optional UVs, face indices, skipped
chunks, unloading and reuse. The reader retains the last mesh arrays,
as in the supplied editor. The candidate also rejects seven malformed
or unsupported inputs, including invalid chunk lengths and face indices.

The JPEG probe compares 16 lines covering eight input resolutions. It
supplies deterministic screen pixels and a nearest-neighbor resize
function, then uses the bitmap library and libjpeg. Both clients scale
to cover 555 by 312 pixels, crop the center and encode at quality 100.
The probe compares resize dimensions, JPEG lengths and hashes. The
candidate also checks for zero dimensions, failed resizing, file open
errors and short writes, and releases the render context after reading.

For the live menu capture, check both images for visible menu text.
A successful JPEG write and correct dimensions can still yield a
uniform frame. The animated background can differ between launches.
Use the deterministic JPEG probe above for exact byte comparisons.

The utilities probe compares 1,827 lines. It covers item names, collision
flags, missing values, vector parsing, Hammer connection bytes, camera
angles, face axes, surface bounds, adjacent cell searches, mouse input
and connection direction. The supplied editor reads `HANDLE_8_POSITIONS`
as type 3 and writes this type as `HANDLE_NONE`. The conversion test checks
both directions. The original debug print uses `CUtlString::Append`, which
changes a temporary copy in this tier1 build. The test checks the resulting
prefix-only message.

The candidate limits adjacent searches to the chamber grid size. Its
`-guards` run checks a zero step along the search axis, an unbounded
test grid and an invalid surface orientation.

The keyboard probe compares 689 lines. It checks all 64 default bindings,
all 16 modifier combinations, case-insensitive action names, shortcut labels
and 128 special-key codes. The editor uses a plain key as a fallback when
no modifier combination matches. A second initialization appends another
set of bindings and repeats the text in the new labels. The probe checks
this behavior in a separate process and leaves the game's bindings alone.

The actions probe compares 234 lines across 17 action classes. It runs
each library's action constructors, virtual methods and history manager
with test implementations of the chamber, item manager, camera and other
editor services. It checks grouped edits in both directions, separate
selection history, branching after undo, cancelling a drag, undoing an
extrusion and aborting pending edits. The item and UI probes use
`tests/action_stubs.h` to record requests at the constructor boundary.

The replacement ignores extrusion undo when no batch exists and trims
only populated history entries when the limit changes. It clamps the
limit to 1 through 65,534 for the 16-bit list. The candidate-only
`-limits` check exercises empty history, eviction and shrinking.
Removing an action updates the indices of the remaining entries. The
factory releases discarded batches and clears its singleton pointer on
destruction.

The UI probe compares 12,636 lines for the editor controls.
It records text lookup, Unicode concatenation, sizing
with all eight fonts (including one unavailable handle), visibility and
border drawing. It also checks the three checkbox textures, tint selection,
fixed size, menu notification order and mouse press and release. The panel
and button checks cover the edges of the hit area, concurrent buttons,
focus transfer, dragging outside and back in, hiding or disabling a pressed
control, text alignment and callback order. The probe uses test services
for localization, font metrics, focus, sound and drawing.

`tests/viewport_controls_probe.cpp` also records palette clipping, hover
texture coordinates, click placement and drag creation with the palette
stationary and sliding. It checks border geometry, view and operation
colors, zoom fade timing and hit regions at 640×480, 1280×721, 1920×1080
and 3840×2160. The palette, main menu and toolbar supply the dimensions
for the border tests. The probe supplies item metadata, the clock,
viewport, rectangle hit test and UI manager services.

The palette lays out 32 buttons in four columns and eight rows. Later
entries in its button vector refer back to the populated slots. The UI
manager owns the controls. The probe checks the first and last slots,
empty subtypes, sidebar and tab hit tests, the sliding grid, item labels,
instant opening and closing, and animated opening and closing. The rebuilt
palette skips invalid slot and subtype indices.

The palette tab now fits the translated label with eight pixels of padding
on each side, up to the width of the grid. Drawing and mouse input use the
same bounds. Before comparing the UI traces, `tests/expected_palette.ps1`
adjusts exactly 112 lines of the reference trace for the changed label
position, outline, fill and hit tests. The separate `-palette` check uses
the Dutch label `Voorwerpen`, resizes the open palette across four screen
sizes and checks clicks on both sides of the tab's right edge.

`tests/callback_probe.cpp` records key actions, help commands, publishing
and undo entries without executing those requests. It exercises item
settings, timer changes, co-op door toggles, connection visibility,
highlighting and removal. Standard and polarity links each occupy one
menu row. Other link types are skipped. The rebuilt co-op helper also
checks for a missing door before accessing the last matching item.

The probe measures three menu labels of different lengths and checks menu
switching while a popup is open. It records all seven button callbacks,
hover and click sounds, highlight rectangles, tooltip placement and fading.
The buttons and toolbar tooltip belong to the UI manager. The main menu
releases its three privately allocated labels when destroyed.

`tests/menu_budget_probe.cpp` uses submenus with different column widths
to check placement near each edge, centering when neither side fits,
flyout draw order, mouse forwarding and deferred closure. It compares
animated and immediate opening, separators, shortcut labels, checkboxes,
buttons, default selection and the hover delay for both left and right
flyouts. A click inside a flyout must close the parent menu. The budget
tests vary entity, brush, brush-side and overlay counts, icon hover,
label visibility and bar height. They compare localized warning keys,
numeric text, gradient colors and overflow drawing. The probe supplies
the export counters, settings, pulse and color interpolation.
The Win32 `QColor` constructor preserves the hidden return buffer used
by both versions of `QColorLerp`.

The timer test compares texture names, digit placement for values 0 through
30, arrow hit areas, sound, focus and callbacks. The controls step directly
between zero (no reset) and three seconds. Clicking at either limit still
fires a callback. The rebuilt control displays the no-reset graphic for
negative values or values above 99 to avoid indexing outside the digit
textures. It preserves the underlying value. The submenu destroys timer
rows through their concrete type to release both buttons while preserving
the original virtual method layout.

The save probe captures 3,483 lines through an in-memory filesystem. It
starts with versions 9 through 14 and compares the serialized backups
and final puzzle for each supported upgrade. It covers legacy item names,
renamed metadata, voxel layers and co-op door pairing. The replacement
also rejects unsupported versions, a failed backup open, out-of-range grid
coordinates or dimensions, and overflowing door indices. The build runs
these six cases only against the replacement.

The item probe compares 167,085 lines covering instance placement, property
substitution, input and output connections, overlays, export limits and
39 puzzle tag rules. It uses test implementations of the chamber, item
factory and connection formatter. The Win32 declarations in
`itemVMFExport.h` describe the fields the exporter reads from those
objects. The rebuilt client uses the C++ factory and chamber methods.

`tests/connection_view_probe.cpp` uses that same item probe to check the
preview while dragging a connection. It records projected points for all
six mounting faces, movement, line endpoints, thickness, colors and cursor
markers. The test supplies projection and connection eligibility functions
and exercises missing, invalid and valid targets in all four directions.

The button tests cover the three floor button types on both surface
materials in six directions. They also check 24 pedestal orientations
with eight combinations of indicator panels, and both buttons with
empty instance lists. The test executable supplies its own base class
methods and pedestal brush builder.

The linked item tests exercise 288 combinations of orientation, position,
opposite surfaces and pre-existing placement errors. They also cover
copying a target, changing its alignment, undo actions, 36 export cases
and deletion and collision updates for enabled and disabled dispensers.
The cube dispenser tests cover 128 export combinations, movement, partner
creation, property propagation and animation callbacks.

The cube tests check all five types with and without a dispenser, the
landing guide at four collision heights, clear drops, rotation handles
and animation transitions. The gel tests compare 240 placement cases
and 200 exports across four wall orientations and the ceiling, four gel
types, five flow modes and both streak settings. They also check
movement, input changes and removal of the temporary placement helper.
The tests supply collision entries and log drawing calls. The game uses
the original chamber grid and renderer.

The splat tests check 1,152 combinations of landing surface, dispenser
orientation, distance, height, lateral offset and enabled state. They
also exercise dragging, copying, deletion, undo and independent splat
exports. The light strip tests compare the occupied cells and their
surface normals at 45 offsets in each of 24 orientations, including
positions where the strip overlaps two rows.

The bridge tests compare 24,192 surface queries across 24 orientations
and seven offsets. They cover collision slices, end caps, translucent
drawing, picking from both sides, dragging items over a bridge and
changes to the chamber. The stairs tests check the model and collision
mask in both deployment states. Both classes are tested with zero, one
and two inputs. The probe logs slice requests and drawing calls. The
game supplies the actual collision and rendering services.

The panel tests cover four angles, 24 orientations, both surface
materials, deployment, animation names, picking, collision flags and
all three goo states. They compare 144 exports across angled, clear
and flip panels, plus empty instance lists. The probe records brush
parameters and uses rectangular test solids. The in-game comparison
uses each library's brush builders and checks the resulting VMF.

The piston tests cover 20 start and end height combinations, 108 drag
attempts with different obstructions, save and load of the end marker,
copying a descending platform and moving the platform in six mounting
orientations. The probe checks picking geometry, telescoping sections,
handle selection, collision masks, undo callbacks and export properties.
It supplies the chamber and rendering services and passes the old mounting
normal directly through the test angle conversion.

The rail tests compare 16 floor layouts, a track with enclosed ends and
a lift mounted on the wall, ceiling and floor. They check drag limits,
rotation, copying, undo actions, selection, picking, collision masks,
connection points at walls and ledges, and exported travel properties
with and without a handle marked for deletion.
The test factory rotates the four handles in quarter turns on the floor.
The game supplies the actual rotations in the in-game check.

The barrier tests cover the three handles, glass and grating in six
orientations, collision masks, surface picking, placement limits, undo
callbacks and frame exports. They compare overlapping panels, adjoining
panels and two right-angle joints. The probe records vertices and colors
at the batch submission boundary and supplies a rectangular brush builder.
The separate brush test exercises the batch renderer and barrier builder
from each library.

The field tests compare one and three rows, spans of one through five cells,
blocked drags, picking at whole and half-cell positions, selection, enabled
state, collision slices and exports. The test chamber has flat walls and uses
rectangular solids. The angle helper distinguishes forward from up so that
swapping the two changes the test output. The in-game check uses the real
angle conversion and brush builders.

The beam tests cover centered and offset laser emitters and Excursion Funnels
in all six mounting directions. They compare preview segments, colors and
widths at three camera distances, with selection and power changes, reversed
polarity, and the preview layer hidden. The input tests distinguish power
from polarity and cover the loading path. The export tests check the
polarity count and frame selection on portalable and nonportalable faces.

The goo tests record the chamber's clear and fill requests for two sources,
including invalid items, movement, deletion, restoration and suppressed
updates. They also compare both model passes. The chamber supplies the
actual flood fill in the game.

The door tests cover single-player and co-op entrances and exits, instance
selection, save data, mode changes, transferred connections, frame and
elevator exports, preview settings and sign placement. The probe checks
that a pending connection delays signage and that both exit signs fit
the same group of wall positions.

The indicator tests load all 19 textures twice, query their material names
where applicable and check that reloading preserves the shape sequence.
The button and door probes use each library's connection class. The sign
test checks matching shapes at both ends, cycling through all ten shapes,
and verifies that hidden and colliding connections consume no shape.

The routing probe compares the helpers in `antline_routing.h` with the
supplied connection code on 36 neighbor lookups, 3,456 occupancy checks
and 72 five-by-five graphs. The graphs include all six face orientations, flat surfaces,
both directions of a fold and blocked paths. Each step compares the cost
queue, predecessor links, directions, processing flags and completion state.
The test supplies the surface axes and seeds the queue directly.

The candidate client uses `editoritemconnectionantline.cpp` for the whole
connection. A second test runs 13 scenarios through the connection's frame
updates with a budget of four queue entries per frame. It compares connection
points, priority retries, path segments, corners, highlight colors, drawing
commands before and after a world move, overlay exports and panel creation.
Cases include a blocked first choice, hidden lines, a missing endpoint,
timers, checkboxes and signs wrapping around both kinds of corner.

The turret probe checks 222 pairs of preview coordinates across six rotations.
It compares the drawing commands, colors, line widths and depth state for
four selection states with no selected item, the item itself, a matching
item or another item type. Each case runs with preview geometry disabled
and enabled. The base item class handles the VMF export.

The base renderable tests cover the three facing modes, all six parent
orientations, visibility, model handles, animation queues, copies, looping
and completion callbacks. They record drawing calls and animation cycles
for all 18 sequence mappings. The probe supplies the camera, frame time,
animation rates and drawing functions.

The plate and its target run together in each version. The tests cover
252 combinations of orientation, elevation, alignment and height, 81 grid
offsets for rotation, straight launches at the 56-unit helper threshold,
trajectory previews and a height save/load round trip. The probe supplies
the viewport, animation service, drawing functions, action factory and
trigger brush builder. The test client links the rebuilt action factory
and trigger brush builder.
The build checks virtual method order and signatures for all
32 derived item classes, the 52 slots of the item base, the five virtual slots of the indicator connection,
the virtual destructor of the base renderable, 17 slots each for panels,
border controls, menus, submenus, budget bars, connection views, main menus,
toolbars and palettes, 18 each for push buttons, draggable buttons and
checkboxes, 20 each for submenu items and timer items, and nine each for
the 17 action classes. It also checks the submission slot in all three
geometry batch classes.
The barrier anchor has 53 slots including `GetBarrierType`.
The six door classes have 56 or 58 slots. The build compares both base
classes with `itemexitdoor.obj` and the four concrete classes with the
tables in the supplied `editoritemfactory.obj`. The other item classes have 52 slots.

### Item factory build

`editoritemfactory.cpp` supplies the factory lifetime, subtype defaults,
voxel marking, indicator point validation and depth comparison.
`editoritemfactory_create.cpp` and the inline update helper implement all
106 named methods declared directly on `CEditorItemFactory`. This count
excludes constructors, destructors, generated helpers and nested classes.
The C++ code registers 30 creators, sets up 44 properties, nine connection
names and 22 sound events, and handles creation by index, type and palette.
It also handles lookup, selection actions, queued changes and frame updates.
The save writer indexes active items in vector order. The loader maps saved
indices to the created items before reconnecting them, then checks each
group for completeness. Unknown item types and connections with missing
endpoints are skipped.

VMF export combines contiguous surface goo along Y into pairs of triggers.
It creates lights on the four-cell grid and temporary toggles and panels
for indicator connections. After the item and frame passes it removes the
temporary connections before exporting the chamber's real connections.
The same passes calculate export limits when the output pointer is null.

The C++ loader reads `editoritems.txt` through the game filesystem. It maps
each class to a creator and loads subtype models, palette metadata, sounds,
properties, collision surfaces, connections and instance export limits.
A subtype without an animation block uses sequence numbers in order.
Missing entries inside an animation block use the end marker for subtypes
and zero for renderables. Embedded volumes expand in X, Y, Z order with
a one-cell downward offset. The loader keeps connection points grouped
by priority and preserves their order within each group.

Copies use their own IDs and run the item's virtual copy routine to rebuild
child items. Incomplete copies return null after removing the new objects
and their pending actions. Four viewport call sites check for that
result before moving or selecting a copy. The left-button check is in
`viewportmouse.cpp`. The duplicate, move-to-copy and stamp checks are
in `viewportkeyboard.cpp`. Validation discards incomplete
groups before checking the remaining items for placement errors. An item
being placed prevents validation from completing.

The collision query skips the item itself and uses the chamber's bounded
collision grid. Anchor searches preserve existing entries and append unique
hits in grid order. The selection box respects the chosen face, locked
items and the two drag states. Back-to-front sorting rounds the
second squared distance to a float before subtracting the first, as the
Win32 comparator does for nearly equal depths.

The factory keeps separate vectors for deleted items and connections.
A deletion action calls the item's virtual method before checking whether
it actually changed state. For example, an enabled dispenser can disable
itself and stay in the active list. Undo appends restored objects to the
active lists, preserving their IDs. Removing a connection detaches both
endpoints. Restoring one adds the output first and then adds the input
without requesting a new user action. Standard and polarity connections
use indicator lines. A chamber move records their offsets in the undo batch.

The Win32 base destructors are non-virtual. Permanent cleanup invokes the
derived destructors for cubes and indicator lines so their owned vectors
are released. Other item types use the original base cleanup path. Extend
`DestroyItem` if another derived type acquires resources. Permanent removal
also clears the selection if it still points at the removed item.

The comparison build checks the 106 named methods and 11 support symbols
across the two C++ objects. The four concrete door tables emitted by
`editoritemfactory_create.cpp` are compared with the supplied library.
The client link map checks both factory objects, including construction, destruction, voxel marking, indicator
position checks and sorting. The offline item, action, utility and UI
tests use `tests/factory_fixture.cpp` to construct their mock factories.
The in-game checks exercise the actual constructors from each archive.

The C++ implementation rejects missing creation callbacks and out-of-range
item or connection indices. Unknown item data falls back to the first
entry when available. An empty table returns an empty descriptor.
For an isolated game comparison, include `tests/item_factory_probe.h`
and `tests/factory_history_probe.h` in the test client and run `ItemFactoryProbe::Check()` immediately after
`TestButtonPlacement()`. Compare all 163 `LINKED_FACTORY` lines, including
the mapping of 42 loaded item types to their registered creators.
Include `tests/factory_model_probe.h` and call `FactoryModelProbe::Check()`
immediately after the factory check. Compile the reference test client
with `/DPUZZLEMAKER_TEST_REFERENCE_FACTORY` so it uses the original library's
ItemData constructor. The probe compares field digests, temporarily assigns
each model handle and restores it, and creates and releases renderables.
Run
`ItemFactoryProbe::CheckPalette()` after the chamber export and before
deactivating the editor. It adds a floor button to the temporary chamber.
Then call `FactoryHistoryProbe::Check()` before deactivation, in the same
temporary chamber. Its 15 checks cover batched delete, undo, redo, duplicate
requests, canceling a chamber move, cleanup of expired actions, dispenser
state, removing an active connection and deleting by cell.

Finally, include `tests/factory_placement_probe.h` and call
`FactoryPlacementProbe::Check()` after the history checks. Compile the
test client source again with `/DPUZZLEMAKER_TEST_REJECT_COPY` only for
the candidate. This exercises the failure path with an orphaned barrier
handle and the viewport stamp command. The original implementation can
return a pointer to a deleted item in this case.
Include `tests/factory_file_probe.h` and call
`FactoryFileProbe::Save( "chamber" )->deleteThis()` after the model probe.
Run `FactoryFileProbe::Check()` after the placement probe, immediately
before deactivating the test editor. This test swaps out the current items,
compares saves before and after a reload with sparse indices, and verifies
a missing endpoint is skipped. It checks the budget and VMF for three
separate runs of goo. Use a disposable chamber because the test resets
the export limits and advances the chamber export IDs.

Include `tests/factory_support_probe.h` and run `FactorySupportProbe::Check()`
after the model probe. It checks factory and subtype defaults, voxel faces
and slices for six normals, and all 100 ordered item pairs from five camera
positions. Run `FactorySupportProbe::CheckInstance()` after the file probe.
It passes deliberately incorrect counts to the VMF verifier. The expected
warnings for `LINKED_INSTANCE` report 48 entities, 388 brushes and 3,136
brush sides from the exported chamber.

Include `tests/mainwindow_probe.h` and run `MainWindowProbe::Check()` after
`FactorySupportProbe::Check()` with the editor active. The probe uses a local
window and unstarted process wrappers to check metadata, file naming, timers,
preferences, the five compile states and failure reporting. It does not launch
any compiler or publish a chamber.

Include `tests/window_services_probe.h` and call `WindowServicesProbe::Check()`
with the editor active. Compare all four `LINKED_SERVICE` lines. The probe
simulates a running tool, separate and merged output streams, completion
during a poll and cancellation. It also checks metadata, viewport preferences
and file names with multiple dots or no extension.

Include `tests/editorservice_probe.h` and call `EditorServiceProbe::Check()`
after `WindowServicesProbe::Check()` on the editor thread with an empty
event queue. This tests same-frame compiler transitions, a simulated VRAD
failure, publisher cleanup, event ordering, key releases and mouse payloads.
Run `tests/compare_editorservice.ps1 -Results $results` on the two logs
named `reference.log` and `candidate.log`. It checks 43 service and event
results against the expected values, including the 94 mapped keys.
The cursor probe checks the 31 loaded slots, nested overrides, widget
dimensions, font copying and elapsed times beyond 32 bits. It substitutes
a private cursor list to test 40 directions over a full turn, all six
surface normals and the extrusion fallback. It restores the selection
and frame cursor after the test.
The startup probe checks both grid sets, 12 tool handles and 91 item model
pairs in the standard chamber. It repeats resource lookups to verify cache
reuse, resizes a viewport copy and checks color conversion, alpha and
brightness rounding.
The vector and camera probes check normalization, products, reset, zoom
limits, drag transitions and opposing nudges. The transform probe checks
matrix inversion and singular matrices, all five clip planes, a rotated
view with different horizontal and vertical fields of view, and the shadow
matrix, axes, position, color and clipping distances. The standalone
`frustum_probe.cpp` checks all 12 edges, line width, color and depth state
without a graphics context. A copied viewport runs
18 frames at 50 ms per frame inside a graphics scope. The expected angles,
distance, pivot and pan limits come from the previous Win32 client on the
standard new chamber. The test restores the frame delta, operation states
and cursor before dispatching further input.
The projection probe checks odd viewport dimensions, both cameras, drag
planes and the live selection pass for a hit and a miss. It compares
visibility across all six orientations in three rendering modes. The
cursor probe checks 1,800 combinations of cell, yaw, pitch, direction and
selection extension, with history recording disabled and restored afterward.
The standalone `picking_probe.cpp` supplies overlapping hits and an invalid
record, checks selection matrix state and exercises both shadow cameras.
The standalone `drawing_probe.cpp` records seven command traces for the
2D primitives, backdrop, handle wedges, rotation, resize grips, backface
picking and outlines. Expected hashes come from the same probe linked
against the previous Win32 assembly routines. The probe quantizes floats
to 1/4096 and checks matrix, selection name and draw batch balance.
It covers all 512 occupancy patterns in a 3x3 neighbourhood on each of
six faces, with eight camera positions for the chamber outline.

The standalone `scene_probe.cpp` uses the same command recorder and compares
eight additional traces against the previous assembly. It checks display
lists and cursor previews, face loops and bounding boxes, seeded material
choices, and selection, screenshot and lighting decisions. The color fixture
records the input color and brightness factor at each step. The three
shadow traces cover solid, open and uneven floors at four chamber heights.
They include the sampled cell coordinates, layer colors and vertex order.

The standalone `overlay_probe.cpp` compares 24 traces against the previous
Win32 routines. A fixed seed checks material and shading bytes across the
whole grid, including the untouched border and the next random number.
The drawing cases cover profiles, selection boxes at three zoom levels,
select-all suppression, hover and drag colors, solid boundary faces and
both signs of extrusion. Collision cases use overlapping item anchors and
check the queried bounds, marker order, opacity and timer.

The standalone `shading_probe.cpp` checks two command traces for each of
the six face orientations against the original Win32 routines. It covers
all four ambient settings at three heights, including every combination of
the 17 potential floor neighbors. Each outline trace checks 8,192 solid
cell patterns at three fade values in three geometry passes. The probe
records the brightness factor, the exact floating-point representation of
each vertex, all five colors per quad and the order of the quads.

The standalone `voxels_probe.cpp` compares five traces with the Win32
routines. It exercises all four material indices, both palettes, portalable
and nonportalable faces, goo, all 256 corner shading combinations, picking
and shadow geometry. A sparse chamber checks all 128 geometry masks and
19 operation states, including hidden faces and batch submission order.

The standalone `editormodel_probe.cpp` uses the real model constructor,
renderable interfaces, selection drawing and bone setup. It substitutes
the file lookup, loader, triangle data, pose functions and draw calls. It
checks model paths, local and world bounds, identity transforms, triangle
and edge order, invalid handles, four LOD values and four sequence indices.

The standalone `editorbackend_probe.cpp` simulates missing, unreadable and
successful selection meshes. It verifies all 24 fallback vertices, UVs,
12 triangles, repeat loads and unloads, animation defaults, material
precedence and graphics state. The missing mesh diagnostics are expected.

The standalone `editorfilebuffer_probe.cpp` checks the file operations
against the Win32 payloads. It tests failed opens, embedded zeros, cursor
rewinds, buffer errors, repeated closes and a destructor flush. The text
test reads escaped KeyValues from a CRLF buffer.

The standalone `chamber_file_probe.cpp` uses the real KeyValues writer and
parser with an in-memory filesystem and test item callbacks. It round-trips
two grids, checks each boundary bit, exercises timestamp fallback and
rejects nine failed or malformed loads without clearing unsaved edits.
The separate versioning probe covers upgrades.

The standalone `chamber_render_probe.cpp` compares drawing commands with
traces from the supplied Win32 routines. It covers goo visibility, picking
with and without an eligible item, a pending map and processed nodes on
all six face orientations. It uses a test viewport and batch submitters.

The standalone `chamber_vmf_probe.cpp` checks material selection, face IDs,
brush planes, ambient lights, export limits and repeated exports. It compares
the text with fingerprints from the original Win32 routines for a one-cell
chamber, an embedded item and goo at one or two heights. The probe supplies
the item callbacks and a memory-backed file to check failed opens and the
exact byte count of a successful write.

The standalone `chamber_surface_probe.cpp` exercises all 256 arrangements
of solid cells around a shared corner. It checks node positions, reciprocal
links, wall and floor turns, goo, collision patches and route costs. The
probe expires the frame budget before both passes and checks that the next
frame completes each pass. Moving a block tests reuse and removal of faces.

The standalone `chamber_init_probe.cpp` checks collision list ownership,
boundary cells, default item placement, portalable faces and test layouts.
It verifies the cached face masks and packed corner values before and after
a solid cell moves. It also checks the order of the frame callbacks and the
indicator reset. The random layout check uses a broad density range.

The standalone `chamber_edit_probe.cpp` runs the real editor actions with
a test history that can undo them in reverse order. It checks all six
copy directions, shared faces, item deletion and disconnection, surface
selection across gaps and goo levels on either side of a wall.
The same probe runs `chamber_extrusion.h` to check extrusion and undo in
six directions, anchor collisions, the 25-cell limit, camera shifts and
the minimum-size stop for a fully solid chamber.
The `chamber_pieces.h` tests cover the placement shortcuts, local movement
tolerance, configuration undo, connection direction and menu choice,
embedded items, searches across a chamber and deletion with and without
geometry changes. They also check safe handling of an empty catalog,
missing connection endpoints and a zero search direction.

The standalone `chamber_probe.cpp` checks dirty notifications, export IDs,
grid limits, goo removal, all 256 packed shading values on each face,
material indices, shared faces, selection bounds and portalable fractions.
It uses the test chamber and records window and viewport updates.

The standalone `editor_lifetime_probe.cpp` links the real service constructor
and destructor to test resources. It checks the global instance, fallback
paths, handle counts and graphics defaults. Destroying a second instance
with pending events verifies that the queue drains before resources are
released and the global service remains usable.

The standalone `editorresources_probe.cpp` records calls to mock model and
texture constructors. It checks case-insensitive path conversion, empty
texture names, duplicate handles, material lookup, sequence dispatch and
out-of-range indices, including unsigned values with the high bit set.
Two consecutive level changes check the load and unload order, continued
loading after a failed model and retention of the handle tables.

The standalone `editoroverlay_probe.cpp` records snapshot copies, render
context calls, text attributes and screen rectangles. It checks foreground
scope cleanup, the missing UI manager case, zoom and fade values, and
frame counter resets.

The standalone `editorfiles_probe.cpp` records engine commands, window
calls and filesystem requests in memory. It checks account paths, new
and loaded chambers, developer file names, metadata widths, screenshot
requests, manual saves, generated names and failed writes. It also checks
that a failed preview copy still permits screenshot and autosave handling.

The standalone `editorstate_probe.cpp` uses mock compiler, save, capture
and UI callbacks. It checks duplicate compile requests, error reporting,
autosave retries, timeout boundaries, screenshot success and failure,
visibility during fades, menu cancellation and quit prompts. The probe
intercepts quit requests and does not issue game commands.

The standalone `startup_probe.cpp` checks the viewport constructor with
zeroed and prefilled storage. It substitutes the chamber reset, UI manager,
motion and cursor callbacks to check initialization order before rendering.
It checks both cameras, timer values, case-insensitive resource lookups
and picking tables with reversed, missing and duplicate entries. It also
destroys a borrowed snapshot and a default viewport before the owner and
checks that the UI manager is destroyed exactly once.

The standalone `dispatch_probe.cpp` compares 13 command traces with the
original Win32 viewport. The eight handle cases cover the six handle types,
no handle and an unknown type. They vary camera angle, local position,
configuration, operation, Shift and the catapult link. The other five
traces exercise the render passes with 256 combinations of scene state.
Each case runs twice to cover the transition from dirty to cached voxels.
The checks include item order, deleted connections, matrix balance and
the geometry flags left after each pass.

The live editor service probe uses a local copy of the active viewport
with its own sorted item list. This lets picking rebuild the depth order
without releasing the live viewport's list. The probe records the
callbacks without editing the live chamber. It checks disabled input, cursor
deduplication, wheel direction and scale, right-click menu ordering, ignored
events and the window close route. The test drives the input and shutdown
hooks and verifies the event constructors, point subtraction, modifier
changes and combined mouse button flags.

Include `tests/window_file_probe.h` and call `WindowFileProbe::Check(scratch)`
after the non-destructive viewport checks.
Give each client a different absolute directory that does not yet exist.
The probe redirects the game folders, saves and reloads a chamber, exercises
recovery through a temporary search path and exports a VMF. It clears test
autosaves and leaves the manual save and export for comparison. The chamber
and undo history change during this test.

Call `EditorServiceProbe::CheckSelection()` after the file probe.
It checks modifier and button state, pan and orbit startup, hover and
extrusion eligibility, projected axes, and both resize handles. It also
extrudes a floor cell and reverses the drag, toggles portalability and
clears the selection. These checks change the disposable chamber and its
history after the save and VMF have been captured.

Call `EditorServiceProbe::CheckMouse()`, `EditorServiceProbe::CheckWheel()`,
`EditorServiceProbe::CheckClicks()`, `EditorServiceProbe::CheckKeyboard()`,
`EditorServiceProbe::CheckRenderPasses()` and `EditorServiceProbe::CheckPlacement()`
in order before deactivating the session. The mouse probe checks all
seven combinations of held mouse buttons, entering
and leaving the viewport, orbit distance and flick velocity, both pan
shortcuts, selection timing and double-click suppression. The standalone
picking probe covers the surface side override, offset, anchor and handle
index with synthetic selection records.

The wheel probe compares fractional steps, limits, Control inversion
and automatic targeting around the 20-pixel boundary. The click probe
uses a private face history and tests selection, Shift extension, both
buttons at six through eight pixels, context menu eligibility, flick
suppression, resize commits, extrusion release and preview cleanup.

The keyboard probe compares both selection endpoints across 36,000
combinations of cursor action, camera orientation, modifiers, movement
settings and chamber position. It checks display toggles, Space release,
camera keys, portalability and selection shortcuts. It creates a disposable
pedestal to test copying, stamp mode, duplication, deletion, undo and redo.
It does not invoke file operations, publishing or quit.

The render probe checks camera selection and masks for all five passes,
preservation of an unrelated geometry bit, shadow size, obscured surfaces,
overlay state and drag reset. The placement probe checks the pedestal preview, a locked
click, an occupied face, undo and redo. It then drags from outside the
viewport into the chamber, moves the new item and commits the drag.
Finally it selects a Faith Plate target and verifies that moving the height
handle changes the linked plate by the expected amount.

The file probe also calls `WindowCompileProbe::Check` in the same disposable
directory. Its process recorder captures the tool command lines and working
directories without launching a compiler or publisher. The test drives stage
transitions, a VRAD failure, cancellation, recovery cleanup and the close
event. It captures the publisher arguments and a JPEG. Setting cancellation
before completion prevents a level change or a Workshop request. The normal
client omits the unused legacy publish tool entry point during linking. The
test client references it directly.

To compare both logs, run the following command from the repo root with
the test output directory in `$results`.

```powershell
powershell -NoProfile -File .\puzzlemaker\tests\compare_item_factory.ps1 -Results $results
```

### Compile the exported preview in isolation

`tests/compile_preview.ps1` copies the VMF, map instances and local build
tools into a fresh temporary directory. It runs VBSP, VVIS and VRAD and
returns the compiled `preview.bsp`. It never installs the BSP or invokes
the publisher. Pass an absolute path to the preview exported by the file
probe. The default is the physics DLL in the standalone game at `C:\Portal2`.
The example builds a candidate and compiles the same preview twice, first
with that DLL and then with Steam physics for comparison.

```powershell
$preview = Join-Path $scratch 'sdk_content\maps\preview.vmf'
$candidateDll = .\vphysics\build_legacy_wrapper.ps1 -PortalPrediction |
    Where-Object { $_ -like 'Legacy test DLL: *' } |
    ForEach-Object { $_ -replace '^Legacy test DLL: ', '' }
if (!$candidateDll) { throw 'The wrapper build did not return a DLL path.' }
.\puzzlemaker\tests\compile_preview.ps1 -Preview $preview -PhysicsDll $candidateDll
.\puzzlemaker\tests\compile_preview.ps1 -Preview $preview -UseSteamPhysics
```

The Win32 wrapper uses the Portal 2 definition of `convertconvexparams_t`.
The older layout read the drag sampling tolerance at byte 4 instead of
byte 8. This made VBSP stall at `Building Physics collision data`. The
wrapper checks the offsets at compile time. The collision probe also
checks projected areas for two separated boxes through the retail interface.
With the corrected DLL, VBSP, VVIS and VRAD completed both the chamber
preview and the separate item export. The preview contained 74 physics
models and 77 solids with either DLL. The BSP files differ in size.

The dynamics build also uses the Portal 2 save and restore headers. The
older wrapper supplied field descriptions with a different size and offsets,
which crashed the server during autosave. The build now checks the Win32
field layout. In a separate game test, the player moved and jumped in the
preview, then loaded its autosave in a fresh session and moved and jumped
again.

Use `-SteamGameRoot` for another Steam library location. `-TimeoutSeconds`
limits each stage separately. The default is 180 seconds. The script prints
the temporary output folder containing the compiler logs.

### Check the in-game preview

Use a private game copy with the matching client, server, physics DLL,
map compilers and `sdk_content\maps\instances`. Start a new chamber from
My Chambers. For a console test that bypasses this menu, first create
`portal2\maps\puzzlemaker` under the game root. The menu normally creates
the map directory. If it is missing, VRAD can finish successfully while
the copy to `preview.bsp` fails. The installed client crashed on that error
in a direct console test.

1. Run `map puzzlemaker/newchamber` and wait for the level to load.
2. Run `puzzlemaker_new_chamber; puzzlemaker_show 1` and wait for the editor.
3. Run `puzzlemaker_compile_and_preview`. Check the console for VBSP, VVIS,
   VRAD and the final `Compilation time (complete)` message.
4. Run `status` and verify the current map is `puzzlemaker/preview`.
   Movement alone can also succeed in the starting chamber. Check walking,
   jumping and landing in the preview.
5. Run `puzzlemaker_show 1` to return to the editor and repeat the last
   two checks to test replacing an existing preview.

### Check a saved chamber and Dutch dialog labels

Keep the test copy's `bin\localize.dll` and Dutch resources in sync with
the game. The older parser misreads negated platform tags such as
`[!$PS3]`. It can display `#L4D360UI_Cancel` even when the translation is
present in `basemodui_dutch.txt`.

1. Drag a floor button from the palette to a free floor tile. Run
   `puzzlemaker_save_chamber`, type a unique name and choose **Opslaan**.
   The developer shortcut `puzzlemaker_save_dev` skips the title dialog
   and can fail for an untitled chamber.
2. Check for the title and an `ITEM_BUTTON_FLOOR` entry in the new
   `portal2\puzzles\<user>\<timestamp>.p2c`. Note the button's `VoxelPos`.
3. Restart the game, enter the editor and run `puzzlemaker_open_chamber`.
   Select the named chamber. Check the button position, open the Save dialog
   again and cancel it. Both Open and Save should show **Annuleren**.
4. Compile the reopened chamber and check the preview as above. The exported
   VMF should contain a floor button instance and the BSP entity lump should
   contain a `prop_floor_button`.

### Check a button connection through undo, redo and play

Use the single-player chamber above with one button and no other connections
to the exit. In a default chamber the button is item 5 and the exit is item 2.
Read the item indices from the saved file if you use a different chamber.

1. Select the floor button, press **K** and click the exit door. Press
   **Ctrl+Z** once, then **Ctrl+Y** once. After each of the three operations,
   run `puzzlemaker_autosave_dev` and copy `puzzles\<user>\autosave.p2c`
   to a separate file before continuing.
2. Check for one `CONNECTION_STANDARD` from the button to the exit after
   connecting and redoing. The exit's connection count should be 1 and
   its start-open flag 0. Undo should restore the original chamber, with
   count 0 and start-open flag 1. Ignore the modification timestamp when
   comparing snapshots. The paired door connections should stay intact.
3. Use the Save dialog before quitting. Autosaving leaves the unsaved-changes
   prompt active on quit. Reopen the connected chamber, compile it and
   verify `status` reports `puzzlemaker/preview`.
4. Run `developer 2` and walk onto the button. The indicator should turn
   yellow and the exit should stay open while you stand on it. Back away
   and check that the indicator turns blue and the door closes. Walk all
   the way across the button to check a second press and release.
5. In the console log, check for one counter `Add(1)` and `@exit_door.Open()`
   per press, then one `Subtract(1)` and `@exit_door.Close()` per release.
   Count the input lines only. Restore the previous developer setting.

### Check a weighted cube, two buttons and an expanded chamber

1. In a new 8 × 6 × 4 chamber, place a weighted cube at (2, 2, 0) and
   floor buttons at (4, 2, 0) and (6, 2, 0). Leave automatic drop and
   respawn enabled. Connect each button to the exit separately with **K**.
2. Select the bottom tile of the back wall behind the cube. Press **-** to
   recess it one tile. Save snapshots before and after the edit, after
   **Ctrl+Z** and after **Ctrl+Y**. The chamber depth should be 6, 7, 6
   and 7 respectively. Compare each restored snapshot from `ChamberSize`
   onward to include voxel data, items and connections.
3. Save the chamber and compile it. Expect two distinct `CONNECTION_STANDARD`
   senders targeting the same exit and one `CONNECTION_BOX_DROPPER` from
   the cube to the dispenser at (2, 2, 3). The exit counter maximum in
   the compiled map should be 2. Use the exported entity names for log
   checks because their numeric suffixes can differ from the item indices.
4. Walk through the entrance to fire `@relay_spawn_on_entrance`. Skipping
   this trigger leaves the first cube inside the dispenser. Carry the
   dropped cube onto one button and step onto the other. The door should
   open only while both buttons are pressed. Test releasing each input first
   in separate runs. Check that the dispenser replaces a dissolved cube.
5. Walk into the new recess. For this layout the original back wall is at
   Y = 768. The player should be able to cross that plane inside the recess.

### Check laser redirection, bridge support and funnel transport

Use an 8 × 6 × 4 room. In the **Light Lab** test the emitter was on the
back wall at (3, 5, 0), the catcher on the right wall at (7, 2, 0) and
the reflection cube at (2, 2, 0). The bridge and funnel were on the back
wall at (4, 5, 1) and (0, 5, 1). Save and compile the chamber. Cross the
entrance trigger before looking for the cube.

1. Enable `developer 2`. Pick up the cube and face the catcher. Raise the
   cube into the laser near world coordinates (448, 320, 64). Lower it,
   raise it again and release. Look for two alternating pairs of
   `CatcherPowerOn` and `CatcherPowerOff` inputs. Count only the input
   lines. The catcher does not need a connection to another item.
2. Land on the bridge near (576, 360, 192). Walk toward the back wall.
   Compare `getpos_exact` before and after walking at least one tile. The
   player should remain at the bridge height.
3. Enter the funnel near (64, 624, 176), release movement controls and
   sample the position twice. The player should travel toward decreasing
   Y while remaining above the floor.

### Check the fizzler and moving platform

In the **Transit Lab** test a weighted cube at (2, 2, 0) faced a fizzler
spanning the room from (4, 5, 0). Place the rail platform at (6, 1, 0)
and extend the left handle to (5, 1, 0). Leave oscillation enabled. Check
that the saved travel distance changes from 0 to 128 and that the compiled
`func_movelinear` has speed 100.

1. Carry the cube across the barrier at X = 576. Verify that the player
   passes through, the cube dissolves and the dispenser drops a replacement.
   Check for the respawn relay input between pickup and the next drop.
2. Stand on the moving surface. For this orientation the top edge is near
   Y = 252 and Z = 128. The entity origin is over the sloping support.
   Release movement controls and sample `getpos_exact` for several cycles.
   The player's X should reverse with the platform between roughly 704 and
   832 while Z stays near 128. Restore the previous developer setting.

### Check laser catcher effects and optional music

The client used to request the catcher attachment in
`C_TEEffectDispatch::PostDataUpdate` before bone access was allowed.
`CParticleProperty::UpdateControlPoint` now defers that initial lookup
for follow effects until the next particle update before simulation.
One-shot attachments still use their initial pose.

The editor's `laser_catcher_center.vmf` has no music entities. The
[`musical_laser_catcher.nut` patch](musical_laser_catcher.patch) checks
for the optional targets before sending sound commands, including during
playlist changes. To apply it to a fresh local build, copy the patch to
the game root containing the `portal2` folder and run
`git apply --ignore-space-change musical_laser_catcher.patch` there. Standard catcher
sounds are handled separately in `game/server/portal2/point_laser_target.cpp`.

1. Repeat the two Light Lab cycles with `developer 2`. Check for alternating
   power inputs without `Bone access not allowed`, unknown attachments or
   missing `_music_` targets.
2. In a separate test copy add an `ambient_generic` with the catcher's
   compiled target name followed by `_music_1`. Invoke `CatcherPowerOn`
   and `CatcherPowerOff` twice on the catcher. Check the named entity
   receives two alternating pairs of `PlaySound` and `StopSound` inputs.

### Check instance connections and cube replacements

Recompile the chamber before testing. VBSP removes unused `ProxyRelay`
links to the instance's own proxy after assigning numbered relays.
The [dropper patch](item_dropper.patch) routes spawn, release and
replacement setup through three `logic_case` entities. They reuse three
slots in the original 35-entity template. To update a fresh local build,
run `git apply --ignore-space-change item_dropper.patch` from the game
root with the patch there. The target is
`sdk_content/maps/instances/p2editor/item_dropper.vmf`.

1. In Light Lab, leave the catcher unconnected. Activate and deactivate
   it twice with the reflector cube. Check that the power callbacks run
   without an unhandled `ProxyRelay` input.
2. Connect the catcher to the exit and rebuild. Verify the door starts
   closed and requires one connection. Each cycle should send `Add(1)`
   and `Subtract(1)` to the exit counter. Verify `@exit_door.Open()` and
   `@exit_door.Close()` in the log. Check the visibility portal as
   described below.
3. Check exported `$cube_type` values 0, 1, 2, 3 and 6. The first four
   use the weighted cube. The editor exports the Franken Cube as 6.
   Only weighted cubes should receive `EnablePortalFunnel`.
4. With `developer 2` enabled, trigger the dispenser twice after its
   initial drop. Allow time for the next cube to load. Verify that the
   previous cube dissolves and a replacement of the same class drops.
   Check for missing targets on `FireUser1`, `AddOutput` and `ForceSpawn`.

### Check the editor fallback model

The editor constructs its first model without the usual item directory
prefix. The game archive stores it at `models/error.mdl`, while the studio
header identifies it as `error.mdl`. The two strings have different uses.

1. Start a fresh session with `developer 2` and load
   `map puzzlemaker/newchamber`. Run `puzzlemaker_new_chamber` and
   `puzzlemaker_show 1`. Verify that the chamber and item palette render.
2. Between the editor's start and end asset messages, check that the first
   model request uses `models/error.mdl` and that the switch and button
   models follow it. Check for failures loading either form of the path.
3. In a separate session, load a compiled preview and restart it. Verify
   that the asset pass completes on both loads. Cached models need only
   be read from disk once.

### Build and check the editor axis marker

The `@glados` script actor in the chamber and several campaign maps requests
`models/editor/axis_helper_thick.mdl`. The PC installation includes the
`editor/axis_helper` material. The [marker builder](build_axis_helper.py)
generates three arrows using that material and supplies a looping `ACT_IDLE`
sequence. It uses the SDK compiler and writes to a new staging directory.

```powershell
python puzzlemaker\build_axis_helper.py "C:\Program Files (x86)\Steam\steamapps\common\Dino D-Day\bin\studiomdl.exe" "$env:TEMP\portal2-marker"
```

Install the five `axis_helper_thick.*` files from the staged `models\editor`
directory under `portal2\models\editor`. Keep the staging gameinfo file
out of the installation. With `developer 2` enabled, check that the actor
loads without a model failure or an unavailable idle activity.

The [engine loader](../engine/modelloader.cpp) checks for each optional PC
world model separately. Test the following in fresh sessions and compare
the loading messages with the contents of each map's embedded pack.

| Map | Expected simple world models |
|---|---|
| `puzzlemaker/newchamber` and a locally compiled preview | Neither |
| `sp_a1_intro2` | World only |
| `mp_coop_catapult_1` | World and water |

### Check Windows menu and editor fonts

The [scheme loader](../vgui2/src/scheme.cpp) skips the Linux font directory
on Windows. When the scheme omits the height for `DefaultFixedDropShadow`,
it uses the matching `DefaultFixed` glyph set before proportional scaling.

1. Start a windowed game with `developer 2` and `-condebug`. Run
   `vgui_spew_fonts` in a campaign map at 640×480 and in a new Puzzle
   Maker chamber at 1280×720.
2. Compare the Lucida Console aliases ending in `Tracker-p`. At these
   resolutions the standard font should measure 10 and 15 pixels,
   respectively. The shadow adds one pixel. The `Tracker-no` aliases
   stay at 10 and 11 pixels at both resolutions.
3. Check that the menu still loads Univers and Consolas. Restart a
   preview and check the log for font registration, parsing and height
   errors on both loads.

### Check HDR exposure in a chamber

Install the matching client and server DLLs together. The server saves
`SetTonemapPercentBrightPixels` on each `env_tonemap_controller` and sends
the percentage to the client. The renderer uses the active controller's
value for the exposure calculation and the histogram. Positive values
are capped at 100. Zero and negative inputs restore the client setting.

1. Load `sp_a4_stop_the_box` with `developer 2`. Look for an accepted
   `@tonemapper.SetTonemapPercentBrightPixels(5)` input.
2. With HDR and dynamic tonemapping enabled, run `mat_show_histogram 1`.
   The histogram should report 5%. Enable `sv_cheats 1` in the local test
   and run `ent_fire @tonemapper SetTonemapPercentBrightPixels 1`.
   The histogram should now report 1%.
3. Send the same input with 0. Check that the histogram matches
   `mat_tonemap_percent_bright_pixels` (2% by default) and that the
   console variable itself stayed unchanged.
4. Load a compiled preview and run `cmd restart_level`. The chamber
   should apply 5% on both loads. Turn off `mat_show_histogram` afterward.

### Check funnel and light bridge music

The [projector](../game/server/portal2/baseprojector.cpp) looks up optional
music entries before precaching. The default funnel layer uses
`common/null.wav`. The in-funnel music layer is controlled separately.

Steam can sync settings even when using a separate test installation.
In the test copy, temporarily mark both `portal2\cfg\config.cfg` and
`update\cfg\config.cfg` read-only. Check for the read-only message at exit
and restore the original file attributes.

Use a local test game with `developer 2` and `sv_cheats 1`. Set
`snd_sos_show_server_xmit 1`, disable the projector with
`ent_fire prop_tractor_beam Disable`, then enable it again with
`ent_fire prop_tractor_beam Enable`. Use `prop_wall_projector` for a bridge.
Check the server's emitted sound entries, then set
`snd_sos_show_server_xmit 0`.

| Test | Expected sound entry |
|---|---|
| Puzzle Maker preview with a funnel | `music.sp_all_maps_tbout` |
| Puzzle Maker preview with a bridge | `music.ctc_lbout` |
| `sp_a4_tb_intro` | `music.sp_a4_tb_intro_tbout` |
| `sp_a2_bridge_intro` | `music.sp_a2_bridge_intro_lbout` |
| `sp_a4_stop_the_box` | `music.sp_all_maps_lbout` |

Restart the preview with `cmd restart_level` and repeat both checks.
Watch for failed sound precaches during initial load and restart.

### Check cube models during template precaching

The server can precache a `point_template` before spawning its contents.
The [weighted cube](../game/server/portal2/prop_weightedcube.cpp) and
[Franken Cube](../game/server/portal2/prop_monster_box.cpp) supply a model
name at this stage. Existing BSPs can use the updated server DLL directly.

1. Load a reflector dispenser with `developer 2`. Check the first drop,
   two replacements and a preview restart. Repeat the drops with a
   Franken Cube. Neither class should report `has no model name!`, even
   while the dispenser precaches the unused template.
2. Inspect `GetModelName()` on each live cube before and after release.
   The reflector should keep `reflection_cube.mdl`. The Franken Cube
   should change from `monster_A_box.mdl` to `monster_a.mdl`. Verify
   that a new cube waits in the dispenser after each drop.
3. For a direct server check, spawn templated `prop_weighted_cube`
   entities with `NewSkins 1`, no explicit model and `CubeType` values
   0 through 5. Expect `metal_box.mdl` for 0 and 1, `reflection_cube.mdl`
   for 2 and 5, `mp_ball.mdl` for 3 and `underground_weighted_cube.mdl`
   for 4. The editor's dispenser value 6 selects `prop_monster_box`.

### Check default model loading on campaign maps

The [Portal 2 entity](../game/server/portal/npc_portal_turret_floor.cpp)
supplies its default model name before shared precaching when the map
leaves the name empty. Use a fresh game session with `developer 2` for
each map so cached models cannot hide an extra load.

1. Load `sp_a4_stop_the_box`. Run `report_entities` and `listmodels`.
   Expect four `npc_portal_turret_floor` entities and a loaded
   `models/npcs/turret/turret.mdl`. The console log should contain no
   request for `models/combine_turrets/floor_turret.mdl`.
2. Repeat on `sp_a2_core` and `sp_a4_finale2`. Check the model list for
   the boxed and skeleton variants on the first map and the backwards
   and skeleton variants on the second.

### Check single-player transition teleports

The [transition patch](transition_teleports.patch) changes
`update/scripts/vscripts/transitions/sp_transition_list.nut`. The update
directory takes priority over the base script in this build. On a fresh
local installation, put the patch in the game root and run
`git apply --ignore-space-change transition_teleports.patch` there.
Reload the map to pick up the script. Existing BSPs can use it directly.

1. Enable `developer 2` and load a Puzzle Maker preview. Check for one
   `@arrival_teleport.Teleport()` from `@transition_script` and one
   `portal_stats_controller.OnLevelStart(5)` per load. The preview
   should have no missing `@elevator_entry_teleport` warning.
2. Walk through the entrance, restart the preview and verify the spawn
   again. The later `@player_start_teleport` belongs to the entrance
   template and should still fire.
3. Check a default campaign arrival in `sp_a1_intro2`. For maps with
   both optional targets, the elevator teleport should fire first.
   If neither exists, the level-start event should still run.
4. Check a named transition such as `@incinerator_entry_teleport` in
   `sp_a2_intro`. Named transitions use their existing map-specific route.

### Check single-player entrance spawning

The [entrance patch](entrance_teleport.patch) fixes the teleport reference
in `door_entrance_1.vmf` through `door_entrance_7.vmf`. For a fresh local
build, put the patch in the game root alongside `sdk_content` and run
`git apply --ignore-space-change entrance_teleport.patch` there. Recompile
existing chambers to replace the reference stored in each BSP.

1. In the compiled entity list, check that `@player_start_template` uses
   `@player_start_teleport` for `Template01`. The leading `@` preserves
   the global name during instance expansion. `Template02` should still
   use the instance prefix. The elevator has its own local template.
2. Enable `developer 2` before loading the preview. Check that the entrance
   relay sends `ForceSpawn` to the template, the template enables
   `@preview_restart_trigger`, and the relay sends `Teleport` to the
   player teleport half a second after spawning it. Check for missing
   targets on both initial load and restart.
3. Use `getpos_exact` to record the starting position. Walk forward
   through the entrance, finish the chamber and wait for the preview
   to restart. Verify the same starting position and walk through again.

### Check exit door visibility

The [exit door patch](exit_areaportals.patch) updates two shared VMF
templates under `sdk_content/maps/instances/p2editor`. On a fresh local
build, put the patch in the game root and run
`git apply --ignore-space-change exit_areaportals.patch` there. Recompile
the chamber in Puzzle Maker. Existing BSPs contain the old door outputs.

1. In Light Lab, connect the laser catcher to the exit. Check that the
   closed door blocks movement. Enable `developer 2` and cycle the catcher
   twice, letting the door close fully each time.
2. Check that the same instance of `exit_door_areaportal` receives
   `Open` as the door starts opening and `Close` when it finishes closing.
   Check for missing targets. Reopen the door, look down the hallway and
   walk through to the preview completion trigger.
   Wait for the preview to reload before quitting. Verify the player
   returns to the start after one reload and that the console has no
   `Unknown command: restart_level` warning.
3. Disconnect the catcher and recompile. Verify that the exit opens
   automatically and the hallway is visible and accessible.
4. For the co-op template, check the same outputs on `door_areaportal`.
   Sending `Open` and `Close` directly to `@exit_door` in a local test map
   exercises the template. Verify two-player exit logic separately in co-op.

To check the server's co-op restart handler separately, load
`ss_map mp_coop_doors` in local split-screen. Run `cmd mp_restart_level`
once both players have spawned. Check that the same map reloads once,
both players return and the console has no `Unknown command: mp_restart_level`
warning. A deliberately unrecognized command sent with `cmd` should
still generate a warning.

### Check local playtest recording

The server project includes [playtest_manager.cpp](../game/server/portal2/playtest_manager.cpp).
Existing chambers with `@playtest` can use it without recompiling. It
handles map inputs locally, keeps the client network tables unchanged
and does not upload demos to Steam. Recording is off by default.

1. Load a preview with `developer 2`. Look for `@playtest.StartRecording()`
   at spawn. Check that the console has no unknown entity warning and
   that no demo file appears. Finish the chamber and check again after
   the automatic restart.
2. To record a run, set `sv_record_playtest 1` in the main menu before
   loading the preview. The flag resets when recording starts. The host
   should see one timestamped `playtest_*.dem` in the game’s `portal2`
   directory. Triggering `StartRecording` again should leave that run
   intact. Finish the preview and verify that the demo ends before the
   restart, has a positive duration and does not continue in a second file.
3. In another recorded run, use `ent_fire @playtest StopRecordingAbrupt`
   with cheats enabled. It should finish the local demo. Start a manual
   demo and check that both stop inputs leave it alone while the manager
   is idle. Use `stop` to finish the manual demo.

### Check gels, the faith plate and an angled panel

Use separate 8 × 6 × 4 chambers. Save each chamber and compile the preview.
Walk through the entrance before positioning the player for each test.
Positions from `getpos_exact` are in world units. Item positions are grid
coordinates.

1. In **Gel Lab**, place repulsion, propulsion, conversion and cleansing
   splats at (2, 2, 0), (4, 2, 0), (1, 1, 0) and (6, 2, 0). Check for four
   matching ceiling dispensers at Z = 3. Drop from (320, 320, 235) onto
   blue gel. The player's vertical velocity reversed from about −460 to
   +550 units per second in the test. Walk along positive Y from (576, 320)
   and repeat from (704, 320) with the same forward input. Orange gel
   reached about 317 units per second compared with 175 on dry ground.
   Check for white coverage on the dark floor and visible water spray.
   These visual checks do not establish portal placement or paint removal.
2. In **Flight Lab**, place the faith plate at (2, 2, 0) and target the
   wall at (5, 5, 2). Place a deployed 45-degree panel at (4, 2, 0).
   Drop onto the plate near (320, 320, 35) without movement input. The
   player should rise above Z = 300 and reach the wall near (704, 752).
   Drop onto the panel from (576, 320, 216). Check for contact above the
   floor and sliding toward decreasing X.

### Check stairs, glass and grating

In **Partition Lab**, place deployed stairs at (3, 4, 0) rising toward
positive X. Add single-tile barriers on the rear wall at (1, 5, 0) and
(5, 5, 0). Change the second barrier to grating in the context menu.
Check for `ITEM_PROPERTY_BARRIER_TYPE` values 0 and 1 in the save and
`glasswindow007a_less_shiny` and `metalgrate018` in the exported map.

1. At Y = 704, walk left from X = 340 into the glass and right from
   X = 432 into the grate. Hold forward and sample twice at each barrier.
   The test player stopped near X = 148 and X = 624 respectively.
2. Walk toward positive X from (300, 576) without jumping. Sample the
   position throughout the climb. Z increased from floor level to about
   131 near X = 629.

The first Partition Lab preview crashed after unpausing. The two faulting
threads showed static mesh creation during shader restoration
(`CMatRenderContext::CreateStaticMesh`) and an asynchronous static prop
color mesh callback (`CModelRender::StaticPropColorMeshCallback`). Loading
the compiled map directly passed both checks. Reopening the save in the
editor, rebuilding and repeating the checks also passed. The cause of
the intermittent crash remains unconfirmed.

### Check rendering during preview and shutdown

The Win32 engine now finishes static prop color reads on the restoring
thread during a graphics reset. The callback writes into graphics meshes.
Normal rendering still uses asynchronous reads. Game shutdown drains queued
lightmap work before releasing the world. Exiting or restarting the engine
also skips reopening the main menu during the final disconnect.

1. Reopen Partition Lab, compile the preview and repeat the stair test.
   With `developer 1`, alternate `mat_setvideomode 800 600 1` and
   `mat_setvideomode 640 480 1`. Wait for each change to finish. Check
   for lightmap downloads and a return to queued rendering. Walk again.
2. Quit directly from the preview. Repeat from Light Lab after activating
   the catcher. With queued rendering enabled, look for
   `Queued Material System: DISABLED!` before the server shutdown message.
   Check for process exit code 0. An earlier build reached the main menu
   footer layout code during exit and crashed in `vgui::Label::ComputeAlignment`.
3. In a separate run, use `disconnect` during gameplay. The main menu
   should still appear. Quit from that menu and check the exit code.

### Item base build

`editoritembase.cpp` implements item transforms, validity and selection,
properties, connection point generation and assignment, placement, barrier
anchoring, collision generation and queries, icon updates and extra save
fields. The rebuilt constructor and destructor manage the embedded icons,
properties and vectors. Initialization loads the default properties,
selects the handle configuration and computes collision and connection
data. The base class also handles subtype and configuration changes,
item copying, animation queues, overlay export and world solid export.
The renderer handles pass selection, model draws, embedded voxel outlines,
item colors, back-facing placement hints, collision highlights and
debug geometry. The item base also defines the five invalid-state
entries used to distinguish placement errors from warnings.

The build checks all 139 original decorated method names and the 52
virtual table slots. This includes the constructor, destructor and 16
inline virtual methods. The local helper `ValidateVoxelPlacement` has
no corresponding original symbol and is excluded from the comparison.
The build extracts the supplied item base object for these checks and
the isolated reference test. The candidate library contains only the
rebuilt copy of this member.

## In-game export check

Use isolated clients with the same test command in each. Set
`RandomSeed(2112)` immediately before `g_pPuzzleMaker->NewPuzzle(true)`,
then call `g_pPuzzleMaker->SetActive(true)`. The seed controls which
entrance and exit variants the editor selects. To check the item classes
with the game's factory and brush builder, include `itempistonplatform.h`
and `itemrailplatform.h` in the test command. Add these calls immediately
after activating the editor.

```cpp
g_ItemManager.CreateItem( QString( "ITEM_BUTTON_FLOOR" ), IntVector3D( 2, 2, 0 ), IntVector3D() );
g_ItemManager.CreateItem( QString( "ITEM_BUTTON_PEDESTAL" ), IntVector3D( 4, 2, 0 ), IntVector3D() );
auto *plate = g_ItemManager.CreateItem( QString( "ITEM_CATAPULT" ), IntVector3D( 1, 4, 0 ), IntVector3D() );
if ( plate && !plate->GetPartner() )
{
    auto *target = g_ItemManager.CreateItem( QString( "ITEM_CATAPULT_TARGET" ), IntVector3D( 5, 4, 0 ), IntVector3D() );
    if ( target ) g_ItemManager.CreateConnection( plate, target, CONNECTION_CATAPULT_TARGET, false, true );
}
if ( plate && plate->GetPartner() ) plate->GetPartner()->Validate();
auto *vertical = g_ItemManager.CreateItem( QString( "ITEM_CATAPULT" ), IntVector3D( 6, 2, 0 ), IntVector3D() );
if ( vertical && !vertical->GetPartner() )
{
    auto *ceiling = g_ItemManager.CreateItem( QString( "ITEM_CATAPULT_TARGET" ), IntVector3D( 6, 2, 3 ), IntVector3D( 0, 180, 180 ) );
    if ( ceiling ) g_ItemManager.CreateConnection( vertical, ceiling, CONNECTION_CATAPULT_TARGET, false, true );
}
if ( vertical && vertical->GetPartner() )
{
    vertical->SetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( "1" ), false );
    vertical->GetPartner()->SetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( "1" ), false );
}
auto *cube = g_ItemManager.CreateItem( QString( "ITEM_CUBE" ), IntVector3D( 3, 3, 0 ), IntVector3D() );
if ( cube && !cube->GetPartner() )
{
    auto *drop = g_ItemManager.CreateItem( QString( "ITEM_DROPPER_CUBE" ), IntVector3D( 3, 3, 3 ), IntVector3D( 0, 180, 180 ) );
    if ( drop ) g_ItemManager.CreateConnection( cube, drop, CONNECTION_BOX_DROPPER, false, true );
}
if ( cube && cube->GetPartner() )
{
    cube->GetPartner()->Validate();
    cube->Validate();
}
void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );
for ( int i = 0; i < 3; ++i )
{
    IntVector3D angles( 0, 180, 180 );
    if ( i == 1 ) VectorAngles( IntVector3D( 0, 0, -1 ), IntVector3D( 1, 0, 0 ), angles );
    const int x[] = { 5, 0, 4 }, y[] = { 1, 1, 4 };
    auto *paint = g_ItemManager.CreateItem( QString( "ITEM_DROPPER_PAINT" ), IntVector3D( x[i], y[i], 3 ), angles );
    if ( !paint ) continue;
    auto *splat = paint->GetPartner();
    if ( !splat )
    {
        splat = g_ItemManager.CreateItem( QString( "ITEM_PAINT_SPLAT" ), IntVector3D( i == 1 ? 3 : x[i], y[i], 0 ), IntVector3D() );
        if ( splat ) g_ItemManager.CreateConnection( splat, paint, CONNECTION_PAINT_DROPPER, false, true );
    }
    if ( !splat ) continue;
    paint->SetPropertyValue( ITEM_PROPERTY_PAINT_FLOW_TYPE, QString( i ? "4" : "1" ), false );
    splat->SetPropertyValue( ITEM_PROPERTY_PAINT_FLOW_TYPE, QString( i ? "4" : "1" ), false );
    if ( i == 2 ) splat->SetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED, QString( "0" ), true );
    paint->Validate();
    splat->Validate();
}
auto *light = g_ItemManager.CreateItem( QString( "ITEM_LIGHT_PANEL" ), IntVector3D( 2, 4, 3 ), IntVector3D( 0, 180, 180 ) );
if ( light ) light->Validate();
IntVector3D bridgeAngles;
VectorAngles( IntVector3D( 0, 0, 1 ), IntVector3D( 1, 0, 0 ), bridgeAngles );
auto *bridge = g_ItemManager.CreateItem( QString( "ITEM_LIGHT_BRIDGE" ), IntVector3D( 0, 3, 2 ), bridgeAngles );
if ( bridge )
{
    bridge->OnWorldChanged();
    bridge->Validate();
    bridge->GetTransformedCollisionVoxels();
    float offset = 0;
    bridge->ItemSurfaceBetweenVoxels( IntVector3D( 1, 3, 2 ), IntVector3D( 1, 3, 1 ), offset, 16 );
}
auto *stairs = g_ItemManager.CreateItem( QString( "ITEM_PANEL_STAIRS" ), IntVector3D( 5, 3, 0 ), IntVector3D() );
if ( stairs )
{
    for ( int i = 0; i < 2; ++i )
    {
        stairs->SetPropertyValue( ITEM_PROPERTY_START_DEPLOYED, QString( i ? "1" : "0" ), true );
        stairs->InvalidateTransforms();
        stairs->Validate();
        stairs->GetTransformedCollisionVoxels();
    }
}
const char *panelTypes[] = { "ITEM_PANEL_ANGLED", "ITEM_PANEL_CLEAR", "ITEM_PANEL_FLIP" };
IntVector3D wall;
VectorAngles( IntVector3D( 0, 0, -1 ), IntVector3D( 0, -1, 0 ), wall );
for ( int i = 0; i < 3; ++i )
{
    auto pos = i == 2 ? IntVector3D( 6, 4, 0 ) : IntVector3D( 2 + i * 2, 5, 1 );
    auto *panel = g_ItemManager.CreateItem( QString( panelTypes[i] ), pos, i == 2 ? IntVector3D() : wall );
    if ( !panel ) continue;
    if ( i < 2 )
    {
        panel->OnPortalabilityChanged();
        panel->SetPropertyValue( ITEM_PROPERTY_ANGLED_PANEL_TYPE, QString( i ? "3" : "0" ), true );
        panel->SetPropertyValue( ITEM_PROPERTY_START_DEPLOYED, QString( i ? "0" : "1" ), true );
    }
    panel->Validate();
    panel->GetTransformedCollisionVoxels();
    float offset = 0;
    panel->ItemSurfaceBetweenVoxels( pos + IntVector3D( 0, 0, 1 ), pos, offset, 1 );
}
for ( int i = 0; i < 2; ++i )
{
    IntVector3D base( i ? 6 : 1, 1, 0 );
    auto *lift = static_cast<CItemPistonPlatform *>( g_ItemManager.CreateItem(
        QString( "ITEM_PISTON_PLATFORM" ), base, IntVector3D() ) );
    if ( !lift ) continue;
    if ( !lift->IsFullyFormed() ) lift->CreateSubItems();
    const auto &outputs = lift->GetOutputs();
    for ( int j = 0; j < outputs.Count(); ++j )
    {
        if ( outputs[j]->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) continue;
        auto *handle = static_cast<CItemPistonPlatformExtent *>( outputs[j]->GetReceiver() );
        if ( !handle || !handle->IsFullyFormed() ) continue;
        int height = handle->IsEnd() ? ( i ? 0 : 1 ) : ( i ? 2 : 0 );
        handle->SetValidPos( base + IntVector3D( 0, 0, height ), lift->GetUp() );
    }
    if ( !lift->IsFullyFormed() ) continue;
    lift->InvalidateTransforms();
    lift->Validate();
    lift->OnPreExport();
}
IntVector3D railBase( 3, 2, 3 );
auto *rail = static_cast<CItemRailPlatform *>( g_ItemManager.CreateItem(
    QString( "ITEM_RAIL_PLATFORM" ), railBase, IntVector3D( 0, 180, 180 ) ) );
if ( rail )
{
    if ( !rail->IsFullyFormed() ) rail->CreateSubItems();
    const auto &outputs = rail->GetOutputs();
    for ( int i = 0; i < outputs.Count(); ++i )
    {
        if ( outputs[i]->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) continue;
        auto *handle = static_cast<CItemRailPlatformExtent *>( outputs[i]->GetReceiver() );
        if ( !handle || !handle->IsFullyFormed() ) continue;
        if ( handle->GetForward().x() )
            handle->SetValidPos( railBase + handle->GetForward(), rail->GetUp() );
    }
    rail->InvalidateTransforms();
    rail->Validate();
    rail->OnPreExport();
}
```

Check that each linked item reports `IsFullyFormed()`. Each piston should
have two connected handles and six collision cells. Check for levels 0
and 2 with opposite start states in the two exported lift instances.
The ceiling rail should have four linked handles, nine collision cells,
a starting fraction of 0.5 and 256 units of travel.
Ensure `sdk_content\maps` exists under the test game root.
Show the editor, run
`puzzlemaker_export pm_verify_2112`, and compare the two VMFs before
discarding the test clients. Keep the seed and activation commands out of
the playable DLL.

### Barrier export

Use a second fresh chamber with the same seed. Include `itembarrier.h`
and run the following block by itself after editor activation. Each
floor anchor should link three handles and report seven collision cells.
Compare the VMFs from `puzzlemaker_export` as above. In this test the
chamber export contains twelve panel instances and two lighting entities.
It omits the individual brush materials in both clients.

```cpp
CItemBarrierAnchor *walls[2] = {};
for ( int i = 0; i < 2; ++i )
{
    IntVector3D pos( i ? 4 : 2, 3, 0 );
    auto *barrier = static_cast<CItemBarrierAnchor *>( g_ItemManager.CreateItem(
        QString( "ITEM_BARRIER" ), pos, IntVector3D() ) );
    if ( !barrier ) continue;
    walls[i] = barrier;
    barrier->SetPropertyValue( ITEM_PROPERTY_BARRIER_TYPE, QString( i ? "1" : "0" ), true );
    if ( !barrier->IsFullyFormed() ) barrier->CreateSubItems();
    const auto &outputs = barrier->GetOutputs();
    for ( int j = 0; j < outputs.Count(); ++j )
    {
        if ( outputs[j]->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) continue;
        auto *handle = static_cast<CItemBarrierExtent *>( outputs[j]->GetReceiver() );
        if ( handle && handle->IsFullyFormed() )
            handle->SetValidPos( pos + handle->GetForward(), barrier->GetUp() );
    }
    barrier->InvalidateTransforms();
    barrier->Validate();
    barrier->GetTransformedCollisionVoxels();
    float offset = 0;
    barrier->ItemSurfaceBetweenVoxels( pos, pos - barrier->GetForward(), offset, i ? 64 : 32 );
}
```

In a separate run, append the following code to the same test command
to capture brushes and frame instances while the handles are active.
Compare the contents of `text` and the export counts in the two clients.
Run this separately because it advances the export ID counter.

```cpp
if ( walls[0] && walls[1] )
{
    QString text;
    ExportLimitData_t limit = {};
    g_ExportLimitDetailedData.Reset();
    for ( auto *wall : walls ) wall->Export( limit, &text );
    CItemBarrierAnchor::ExportAllFrames( &text );
}
```

### Fizzler and laser field export

Start a fresh chamber with the same seed and include `itembarrierhazard.h`.
Use the barrier test above with the following substitutions.

| Barrier test | Field test |
| --- | --- |
| `CItemBarrierAnchor` | `CItemBarrierHazard` |
| `CItemBarrierExtent` | `CItemBarrierHazardExtent` |
| `ITEM_BARRIER` | `ITEM_BARRIER_HAZARD` |
| `ITEM_PROPERTY_BARRIER_TYPE` | `ITEM_PROPERTY_BARRIER_HAZARD_TYPE` |

Keep the connection type and positions. Omit the surface query and
`ExportAllFrames`. Check that each field is valid with two linked handles
and 18 collision cells. Compare both the direct export and the chamber VMF
byte for byte between the clients, using the same export order in each.
For these floor placements each far-end model should have angles `0 0 180`.

### Laser emitter and Excursion Funnel export

Use another fresh chamber with seed 2112. Create these items in order with
zero angles. Set the listed properties through `SetPropertyValue` with
notifications enabled.

| Item | Voxel | Settings |
| --- | --- | --- |
| `ITEM_BUTTON_PEDESTAL` | (2, 2, 0) | Defaults |
| `ITEM_LASER_EMITTER_CENTER` | (2, 4, 0) | Start enabled |
| `ITEM_LASER_EMITTER_OFFSET` | (4, 4, 0) | Start disabled |
| `ITEM_TBEAM` | (4, 2, 0) | Start enabled and reversed |

Call `g_ItemManager.CreateConnection( button, funnel, CONNECTION_TBEAM_POLARITY, false, true )`.
Invalidate transforms, validate and call `OnPreExport()` for each emitter and
the Funnel. Reset the detailed export counters and export those three items
into one string before exporting the chamber in both clients. Compare both
outputs byte for byte. The Funnel should have one polarity input, zero power
inputs and a white frame. Check the chamber for the button's two outputs
to the polarity counter.

To check the indicator manager in the same chamber, query
`GetAntLineTextureManager()` after activating the editor. Compare the
texture handles for three dot styles, ten shapes, two panels and four
door signs. Compare the material names for the dots, shapes and door
signs too. The hollow dot and both co-op signs have empty material names.
Check the full chamber export for the exit sign and arrow.

### Timed indicator connections

Repeat the emitter and Funnel test in a fresh chamber. Set the pedestal's
timer delay to six seconds. As each emitter is created, connect the
pedestal to it with `CONNECTION_STANDARD`, using the same two boolean
arguments as the polarity connection. Keep the Funnel polarity input.

The console test can export before the editor has built the routing map.
In the test command, save `g_flCurTime`, call `g_TestChamber.AntLineNeedsUpdate()`
and advance editor time by 0.016 seconds per iteration. Call
`g_TestChamber.FrameUpdate()` followed by `g_ItemManager.FrameUpdate()`
until both map generation flags are set and all three button outputs
return false from `ShouldFrameUpdate()`. Fail after 256 iterations.
Restore the clock before exporting. Compare the direct export and the
chamber VMF byte for byte. The seed 2112 reference chamber contains 11
straight overlays, 12 corner overlays and three timer panels. All 23
overlays share the target name `@button5_indicator`.

### Keyboard bindings and turret preview

Use the timed chamber above. After creating the Funnel, check that the
editor has already registered 64 bindings. Look up S, Ctrl+S and
Ctrl+Shift+S through `KeyBindings_GetKeyActionForKey`. They should resolve
to view down, save and save as. Look up `FILE_SAVE_AS` by name and check
that its first shortcut reads `Ctrl+Shift+S`. These calls test the editor's
action lookup directly. Physical keyboard input is outside this check.

Before advancing the editor clock, create `ITEM_TURRET` at (3, 3, 0) with
angles (0, 90, 0). Invalidate transforms, validate and call `OnPreExport()`.
Compare the nine preview coordinate pairs from `SweepLine` at 15-degree
intervals from -60 through 60 with radius 7. Append the item to the
direct export after the Funnel. Compare both exports between clients and
check for one `instances/p2editor/turret.vmf` instance at `448 448 64`.

### Labels, panels and buttons

The test command activates the editor without opening its frame. Call
`g_pPuzzleMaker->ApplySchemeSettings` with the VGUI scheme named
`basemodui_scheme`, as the normal editor frame does. Without this step
the font handles are zero and the label size stays at (0, 0).

Use `editoruicheckbox.h` to create a label and
measure `#L4D360UI_Back` with localization enabled. Append the literal
string `" abc"` and measure it again before and after selecting
`UI_LARGE_FONT`. Compare the three width and height pairs across clients.
Register a `UI_CHECKBOX_CHANGE` callback on a checkbox. Start in
`CHECKBOX_PARTIAL` and call the protected `ButtonClicked()` three times
through a test subclass. The callback should observe unchecked, checked,
then unchecked.

Create a push button with the same localized label in `UI_MEDIUM_FONT`.
Make it visible and position it at (23, 37). Register callbacks for press,
click and release. Feed `UpdateMouse` a left click, a left drag ending on
the excluded right edge, a left drag returning inside and a right click.
Compare focus, color, label position and event counts after every step.
The label should start at (28, 42). Expect four presses, two clicks and
three releases. Restore the previous focus panel before the button goes
out of scope.

### Main menu and toolbar

After exporting, call `UpdateSize` on the editor's main menu and toolbar
with the four viewport sizes above. Compare the menu edges, popup origins,
hit tests on either side of the right edge, toolbar dimensions and first
and last button positions. Check the gap between Help and Rebuild. Restore
the current viewport dimensions before sending mouse input.

Both Dutch clients placed the first toolbar button at x = 237 in a
640×480 viewport. Help occupies x = 237 through 319, so the two controls
overlap at this size. The 1280×721 layout check left 233 pixels between
Help and the first toolbar button. Use the 1280×720 windowed launcher
for normal play.

With the editor graphics state active, press and release the left mouse
button inside File, Edit and Help in order. Only the corresponding popup
should be visible after each click. Call `HideTopMenus`, check that all
three are hidden and restore focus. The standalone probe records the four
toolbar actions without triggering an actual rebuild, undo, redo or play.

### Menus and the budget bar

After exporting, add two submenus titled `#L4D360UI_Back` and
`#L4D360UI_Cancel` to a new menu. At 640 by 480, enable it at (20, 20),
(639, 479), (639, 10) and (10, 479). Compare parent and child positions,
then verify that `MarkForClose` followed by `FrameUpdate` hides the menu.

For the nested selection check, save the focus panel, clock, frame time
and menu animation setting. Enable animations and open a menu with a Save
shortcut on the first row, a separator and a flyout on the second row.
Move the pointer over that row. The flyout should still be hidden after
0.20 seconds and visible after 0.35 seconds. At 0.55 seconds, press and
release the left mouse button on its first item. Check for one click and
a hidden parent on the next frame. Restore the saved state.

For the timer, position a 182 by 54 row at (30, 50). Click the up button
at (35, 55) with starting values 0, 3, 9, 29 and 30. Expect 3, 4, 10, 30
and 30. Click down at (35, 82) from 30, 10, 3 and 0. Expect 29, 9, 0
and 0. Clicking the display at (92, 82) should leave the value unchanged
and the total callback count at nine. Restore focus before deleting the row.

For each chamber item with ID 5 through 9, call `SetStartItem` and
`FrameUpdate` on a connection view while the editor graphics state is
active. Compare the stored start coordinates before and after the frame
with the viewport projection of the center of the item's mounting face.

Load the budget bar resources and size it to the same viewport. Save
`g_TestChamber.m_exportLimit` and `puzzlemaker_enable_budget_bar` and
restore both before leaving the test. With the bar enabled, call
`FrameUpdate` and check `IsOverLimits` for zero counts, the exact limits
(1750, 8192, 65536, 512) and one excess unit in each category separately.
Only the four excess cases should return true. Disable the bar and check
that it returns false even with all four categories over their limits.

### Palette and callbacks

After exporting, inspect the first 32 buttons in the live palette. For
each one, compare its item index, subtype, icon name and position between
clients. Confirm its slot matches `x + 4*y + z` from the subtype metadata.
The test chamber has 32 populated slots and 64 button references.

Save the clock and animation setting. Open the palette immediately, enable
animation, call `HidePalette(true)` and sample its width and visibility
every 40 milliseconds for 200 milliseconds. Reopen it without animation
before restoring the settings. With the pedestal button selected, connect
the timer row to `TimerMenuItemCallback`. Call
`CActionFactory::Get()->MarkUndoPointNow()` before the first click and
after each click. Click up once and down once. The timer and the selected
item's delay should both go from six seconds to seven and back to six.
Call `UndoActions()` and check that `ITEM_PROPERTY_TIMER_DELAY` returns
to seven. Call `RedoActions()` and check that it returns to six.
Restore the previous focus and selection.

### Live texture count and brush export

After the timer test, construct a textured batch inside the test helper
`BatchGeometryProbe`. Record the number of texture lists and the vertex
count per surface. Export a pedestal, centered trigger, glass barrier and
fizzler at (64, 192, 128) with a positive Y normal and the corresponding
embedding axis. Use size (32, 96, 7) except for the barrier, which uses
(128, 256, 0.5). Append a goo surface and trigger spanning (1, 2, 1)
through (3, 4, 1) with a trigger inset of 0.23. Compare the brush and side
counts, byte length and 32-bit FNV-1a hash of the combined VMF text.

### Drawing and brush budget

Clip a line from (1, 3, -1) to (4, 5, 2) against the positive Z plane at
zero. Check that the first point moves to X = 2 and Z = 0. Interpolate
`0x88332211` and `0xaa11ee33` at 0.5 and expect `0x99228822`.
Build four 128 by 96 solids at (-32, 64, 512) facing positive Z with
positive X as the up axis. Use depths 0, 4, 8 and 12 and enable bevels
for nonzero depths. Record the side counts in both clients. Check a
KeyValues tree containing one visible solid with an axial face and a
diagonal face, plus a hidden solid. Only the two visible keys should
contribute to the side count.

### Draggable buttons and viewport borders

After exporting the chamber, load the border resources and call `UpdateSize`
for each of the four sizes above. At the rightmost pixel check the top,
one third down and the bottom for pan, zoom and orbit respectively. The
center and the point just beyond the bottom right corner should return
`BORD_NONE`. The control should decline focus.

The button ignores presses while `IsSliding()` is true. In an isolated test
without the normal UI loop, advance `g_flCurTime` in 1/60 second steps and
call the palette's virtual `FrameUpdate()` until stationary. Limit the loop
to 90 steps and restore the clock. Use the factory's `ITEM_CUBE` index with
subtype zero. Wrap the simulated mouse events in the supplied
`CGLStateScope` as `QEvent::Process` does. Viewport picking needs the
render context it acquires. Calling the drag handler directly from a
console command without this scope crashes the reference in `glRenderMode`.

Through a draggable button test subclass, press left at
the viewport center and call `OnMouseHover` with the button held. At offset
(8, 0) the button stays pressed. At (8, 1) it clears the press and the
viewport enters drag creation (operation 6). End the isolated editor
session without committing the drag.

### Item base

Include `tests/editoritembase_probe.h` in the same test command for both
clients. Run `ItemBaseProbe::Check()` before the viewport drag check,
while the editor is active. The probe creates local items and connections.
Compare the 49 `LINKED_BASE` lines in order. The expected validity mask
is `00010001` across 32 combinations. Only the no-connections warning
can be present on an otherwise valid item.

Check all eight surface masks, 24 quarter turns, voxel and anchor queries,
an embedded voxel, and three connection priority groups. With two points,
the original capacity check rejects counts of exactly two and eight.
Passing the ignore-limit flag still allows both connection directions.

```powershell
$reference = @(Get-Content reference.log | Where-Object { $_ -match 'LINKED_BASE' })
$candidate = @(Get-Content candidate.log | Where-Object { $_ -match 'LINKED_BASE' })
if ($reference.Count -ne 49 -or ($reference -join "`n") -cne ($candidate -join "`n")) {
    throw 'Item base comparison failed'
}
```

### Item initialization and connection points

Include `tests/connection_points_probe.h` in the test client. It also
includes the placement probe. Call `ConnectionPointProbe::Check()`
after the UI manager check and before `PlacementProbe::Check()`.
Use the same seeded chamber in each client.

The seven initialization cases cover all handle types, including an
empty subtype list, a subtype without models and a populated model.
The expected configurations in handle order are 4, 0, 0, 4, 4, 11 and 4.
Each item inherits the timer property and color. The test compares
creation time with the editor clock in each run.

The next 72 cases each transform 16 points for one of 24 orientations
on a flat surface, by a wall or over a ledge. Each hash includes the
start, signage and offset positions rounded to 1/4096 of a voxel,
directions, supporting faces, voxels, groups and attachment state.
An empty middle priority must remain present. The last 12 cases attach
one item at a time and compare the order of the points after promotion.

```powershell
$reference = @(Get-Content reference.log | Where-Object { $_ -match 'LINKED_POINTS' })
$candidate = @(Get-Content candidate.log | Where-Object { $_ -match 'LINKED_POINTS' })
if ($reference.Count -ne 91 -or ($reference -join "`n") -cne ($candidate -join "`n")) {
    throw 'Item initialization or connection point comparison failed'
}
```

### Item animation and configuration

Include `tests/item_animation_probe.h` in both clients. Run
`ItemAnimationProbe::Check()` after `ConnectionPointProbe::Check()` and
before `PlacementProbe::Check()` with the editor models loaded.

The first 21 lines summarize 966 configuration attempts across seven
handle types, three orientations and values from -9 through 36. Items
without a handle must ignore all 46 values in each orientation. The
next three lines check alignment changes for emitters, catchers and
relays. The playback cases check queue order, replacement and clearing,
then compare completion callbacks and sequence changes at seven points
in the cycle with looping and queuing independently enabled or disabled.
The probe restores the frame time after these checks.

The final five lines check model selection for three subtypes, including
one with no model, and copy an item. The copy keeps its own ID, timer
value and queued animation after the source item changes.

```powershell
$reference = @(Get-Content reference.log | Where-Object { $_ -match 'LINKED_ANIM' })
$candidate = @(Get-Content candidate.log | Where-Object { $_ -match 'LINKED_ANIM' })
if ($reference.Count -ne 61 -or ($reference -join "`n") -cne ($candidate -join "`n")) {
    throw 'Item animation or configuration comparison failed'
}
```

### Item overlays and world solids

Include `tests/item_export_probe.h` in both clients. Run
`ItemExportProbe::Check()` after the animation check and before placement
in the seeded chamber. Exporting assigns face and entity IDs, so run
this probe after saving the chamber VMF and discard the chamber on exit.

The first two cases produce no geometry. The third produces the six
faces of an embedded voxel. Each of the 24 orientations then exports
eight brushes and two overlays, including an off-center partial panel
and a rotated decal. The last case temporarily sets the adjacent voxel
to goo and restores it afterwards. Each line compares budget estimates
with actual counts and records byte lengths and hashes of both outputs.

```powershell
$reference = @(Get-Content reference.log | Where-Object { $_ -match 'LINKED_ITEM_EXPORT' })
$candidate = @(Get-Content candidate.log | Where-Object { $_ -match 'LINKED_ITEM_EXPORT' })
if ($reference.Count -ne 28 -or ($reference -join "`n") -cne ($candidate -join "`n") -or
    ($candidate -match 'estimate=0')) {
    throw 'Item overlay or world solid comparison failed'
}
```

### Item colors and placement hints

Include `tests/item_render_probe.h` in the isolated test command. Compile
`tests/item_hint_draw_probe.cpp` separately and pass its object directly
to the linker before the editor library in both test clients. It supplies
the same drawing utilities to both clients and records the outline and
quad calls during the hint check. Keep that object out of the game build.
Run `ItemRenderProbe::Check()` inside the GL state scope after the export
check and before placement.

The 192 color cases cover four selection states, both hover states,
ordinary and glow passes, both portalability values and each invalid flag
in isolation plus a clean item. Expect 18 distinct packed colors.
For each of six orientations, the first four hint cases suppress drawing.
The next two enable hints during normal and locked drags. The last three
exclude the floor, ceiling or walls. Each hash includes the colors, line
settings and ordered corners of every outline and fill. The test samples
before and after the fade, leaving the timing of intermediate frames
untested.

```powershell
foreach ($tag in 'LINKED_COLOR','LINKED_HINT') {
    $reference = @(Get-Content reference.log | Where-Object { $_ -match $tag })
    $candidate = @(Get-Content candidate.log | Where-Object { $_ -match $tag })
    $expected = if ($tag -eq 'LINKED_COLOR') { 192 } else { 54 }
    if ($reference.Count -ne $expected -or ($reference -join "`n") -cne ($candidate -join "`n")) {
        throw "$tag comparison failed"
    }
}
```

### Model draws, embedded voxels and render passes

In the two isolated test clients, define `PUZZLEMAKER_TEST_ITEM_DRAW`
when compiling the test command. Include `tests/item_draw_probe.h` and
call `ItemDrawProbe::Check()` after the placement hints and before the
placement check. Run `tests/prepare_item_draw.ps1` with `-BuildDirectory`
set to the temporary editor build directory and `-Variant` set to
`reference` or `candidate`. Link the corresponding `draw-reference.obj`
or `draw-candidate.obj` before the library. Keep the hint capture object
from the previous check in both test clients.

The script changes two undefined viewport method names in a separate
copy of each item base object. This lets the test command record the
draw arguments for the local item and forward other calls to the viewport.
Keep the test objects out of the normal client. The normal link checks
all three methods against `puzzlemaker_lib:editoritembase.obj`.

The six model draws cover missing models, subtype selection, position,
rounded facing offsets, virtual color, sequence and cycle. The 60 voxel
cases cover six orientations, ordinary and locked drags, empty and
mixed sets of embedded cells, and four points in the invalid item pulse.
Each embedded voxel contributes six outlines. The 14 render pass hashes
cover every combination of six geometry flags in seven operations and
two selection states, for a total of 896 calls.

```powershell
$expected = @{ LINKED_MODEL = 6; LINKED_EMBED = 60; LINKED_PASS = 14 }
foreach ($tag in $expected.Keys) {
    $reference = @(Get-Content reference.log | Where-Object { $_ -match $tag })
    $candidate = @(Get-Content candidate.log | Where-Object { $_ -match $tag })
    if ($reference.Count -ne $expected[$tag] -or ($reference -join "`n") -cne ($candidate -join "`n")) {
        throw "$tag comparison failed"
    }
}
```

### Collision and debug drawing

Link `tests/item_debug_draw_probe.cpp` alongside the hint capture object
in both isolated clients. It provides the batch drawing calls the probe
uses to record colors, vertices and draw order. Include
`tests/item_debug_probe.h` and call `ItemDebugProbe::Check()` after the
render pass tests and before the placement test. The probe restores the
editor clock, geometry flags and temporary collision entries.

The first three checks cover the disabled pass, three whole voxels and
six double-sided partial faces. For each of six orientations, compare a
single available connection and then a group of 16 with one attached
item. Each valid connection draws three double-sided triangles. The
last 24 checks exercise collision masks, ordinary and ghost opacity,
two pulse times and suppression of valid and warning-only states.

```powershell
$expected = @{ LINKED_DEBUG = 39; LINKED_BOX = 21; LINKED_VERTEX = 66 }
foreach ($tag in $expected.Keys) {
    $reference = @(Get-Content reference.log | Where-Object { $_ -match $tag })
    $candidate = @(Get-Content candidate.log | Where-Object { $_ -match $tag })
    if ($reference.Count -ne $expected[$tag] -or ($reference -join "`n") -cne ($candidate -join "`n")) {
        throw "$tag comparison failed"
    }
}
```

### Placement and collision checks

Include `tests/placement_probe.h` in both isolated clients. In the seeded
test chamber, call `PlacementProbe::Check()` immediately after the collision and
debug drawing check, before deactivating the editor. Run this last because
the test adds a glass barrier to the temporary puzzle after export.
Discard the puzzle on exit.

Compare all 43 `LINKED_PLACE` lines in order. The first 24 cover six
supporting faces and four orientation preferences. Each exercises all
24 starting orientations. The hashes include angles, position, forward
and up vectors, the local offset rounded to 1/4096 of a voxel, and the
collision cache flag. Eight more lines check which supporting face is
chosen at a corner under each surface exclusion mask.

Each of the five height cases transforms 144 occupied sub-surfaces.
Offsets up to and including one third of a voxel give the same result.
The next two cases shift the sub-surfaces one step along the up vector.
The conflict test temporarily substitutes one chamber cell and restores
it before logging. Two distinct conflicts report that cell twice.
The five barrier cases should report hits in the order 0, 1, 1, 0, 0.

```powershell
$reference = @(Get-Content reference.log | Where-Object { $_ -match 'LINKED_PLACE' })
$candidate = @(Get-Content candidate.log | Where-Object { $_ -match 'LINKED_PLACE' })
if ($reference.Count -ne 43 -or ($reference -join "`n") -cne ($candidate -join "`n")) {
    throw 'Placement comparison failed'
}
```

### UI manager

Include `tests/editoruimanager_probe.h` in the isolated client test command.
After the viewport checks, call `UIManagerProbe::Check()` inside a
`CGLStateScope` before deactivating the editor. The standalone UI and
connection tests supply their own manager implementations.

Compare all 12 `LINKED_MANAGER` lines between clients using the same
language and puzzle directory. This chamber has four menus, 19 property
callbacks and 25 choices. The probe walks the File, Edit and Help menus,
the background and surface menus, and the item menus for IDs 5 through 9.
It hashes the localized text, disabled states, property IDs and presence
of icons, including nested rows. It does not invoke the menu commands.

The last line should contain `focus=0110`. A hover leaves the panel
unfocused, a press captures it, dragging outside keeps the capture and
releasing clears it.

### Shared editor utilities

Before deactivating the editor, look up the first standard connection on
button 5 with `GetConnectionTypeItems`. This chamber connects it to item 6.
Pass the two endpoints in reverse order to `UTIL_GetSenderReceiver` and
check that button 5 is still the sender. `UTIL_CanConnectItems` should
reject a duplicate. Create a connection string from `OnPressed`, `test`
and `Enable`. Its length should be 31 bytes with separator 27.

Check the positive Z face from (1, 2, 3) to (3, 5, 3) for six voxels
behind the surface. Parse the angles `0 90 0` and verify that the forward
vector points along positive Y.

### Selection mesh and JPEG capture

Use separate temporary paths for each run. Load a triangle with indices
0, 1, 2 and a third vertex with X = 3.125 and V = 0.75. Verify those
values through `FaceAt` and `VertexCoordsAt`, then unload the mesh.
Call `ScreenCapture_JPEG` with an absolute output path before deactivating
the editor. Decode the output and check the dimensions. The last rendered
frame in this command sequence showed the main menu, with different
highlighted entries across runs. Use the fixed-input probe for JPEG hash
comparisons. A rendered chamber thumbnail still needs a separate visual check.

### Save upgrades and animated icons

After activating the editor, construct a version 9 puzzle in memory with
the entrance, exit, companion cube and glass items. Use chamber size
(4, 2, 1) and set Solid and Portal1 on the voxel at (4, 2, 1). Include
TimeStamp and UGCHandle. Call `UpdateSaveFileVersionInternal` with a
fresh absolute filename under the test build directory for each client.
Compare the five files suffixed `_9` through `_13` and the final version 14
file. Both Solid and Portal1 should have `f00001` at Z1/Y2.

Use the item factory's `GetRenderableData` for `ErrorState` and
`ConnectionHeartSolid`. Initialize a camera-facing renderable for each
with no parent. Set the show animation and queue idle followed by hide.
Track `GetAnimation()` before each of 180 updates at a fixed 1/60 second
step, then restore the editor delta time. Compare the transition frames
and animation IDs. In this fixture, both sequences change at frames
61 and 122. The heart maps its idle sequence to animation ID 0.

### Door and goo export

Start a fresh chamber with seed 2112. Find the four doors through
`g_ItemManager.GetItemAtIndex` and reset the detailed export counters.
Export the single-player entrance, co-op entrance, single-player exit
and co-op exit into one string, in that order. Invoke `OnPropertyChanged`
for `ITEM_PROPERTY_DOOR_IS_COOP` on each single-player door with the
values `"0"` and `"1"`. Repeat the export in the same order, appending to
the string. Switch back through the two co-op doors with the values reversed.
Only the enabled pair should write data on each pass.

Create `ITEM_GOO` at (3, 3, 0) with zero angles. Call `Validate()` and
`OnWorldChanged()`, then count voxels whose goo state differs from
`GOO_NONE`. Compare that count, the door string and the full chamber VMF
between the two clients. The reference chamber has 48 goo cells.
