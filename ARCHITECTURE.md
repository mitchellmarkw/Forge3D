# Forge3D architecture

This file is the hand-off note between work sessions. Keep it current when the
structure changes.

## Layers

```
src/app    Qt Widgets application: MainWindow, Viewport (OpenGL 3.3 core), logging, crash dumps
   │  uses
src/view   Viewport maths that need Qt GUI types but no window (OrbitCamera)
   │
src/core   Geometry and (soon) the document model. OpenCASCADE only, no Qt.
```

Rules:

- `core` must never include Qt headers. It is the part that will grow largest and must
  stay testable and reusable (command-line tools, Python bindings later).
- The UI never edits geometry directly. Starting in slice 2, every change goes through a
  command on the document so undo and recompute work everywhere.
- Code stays portable C++20 even though only Windows is shipped: the core and tests are
  compiled and run on Linux before each hand-off. Windows-only code lives in
  `src/app` behind `#ifdef _WIN32` (today: `CrashHandler.cpp`).

## Key decisions

| Decision | Choice | Why |
| --- | --- | --- |
| B-rep kernel | OpenCASCADE | Only mature free kernel; FreeCAD's engine |
| UI | Qt 6 Widgets | One UI technology, all C++ |
| Rendering | OpenGL 3.3 core via `QOpenGLWidget` | Simple, runs on nearly every Windows GPU from the last 12 years |
| Dependencies | vcpkg manifest (`vcpkg.json`), pinned baseline | One command fetches everything; same versions locally and in CI |
| Tests | Catch2 v3, `ctest` | Header-light, readable test names |
| Units | Millimetres, Z up, build plate at Z = 0 | Matches 3D printing |
| License | GPL-3.0-or-later | Allows reuse of GPL code (SolveSpace, Blender) |

## Document and undo (slice 2)

```
UI action ──> Command ──> CommandStack::execute() ──> Command::redo(Document)
                                │                            │
                       undo / redo history          Document notifies listeners
                                                             │
                            MainWindow::refreshScene() <─────┘ (queued, once per burst)
                                     │
             Document::mesh(id) (cached) + placement ──> Viewport::setItems()
```

- **`Document`** (`core/Document.h`) owns the bodies. Each `Body` holds an id, a name,
  a `PrimitiveSpec` (box or cylinder parameters) and a `Placement`. Geometry is never
  stored as the source of truth: it is rebuilt from the parameters.
- **Mutators validate first, then change.** A call that throws leaves the document as
  it was. Commands rely on this.
- **Geometry cache:** `Document::mesh(id)` tessellates on first use and caches the result
  until that body's spec changes. Moving a body does not re-tessellate; the viewer applies
  the placement as a model matrix. A new `shared_ptr` means new geometry, which is how the
  viewport knows to re-upload.
- **Commands** (`core/Commands.h`) capture their "before" state on the first `redo()`.
  `SetPlacementCommand` merges with the next move of the same body, so a whole drag is
  one undo step. `MacroCommand` groups steps (e.g. Clear Plate).
- **`CommandStack`** is the only undo history, shared by all modes. It tracks the saved
  ("clean") index for the `*` in the title, and refuses to merge into the saved step so
  that state stays reachable.
- **The UI never calls Document mutators directly**, except File → New and File → Open,
  which replace everything and clear the history.

## Selection, panels and files (slice 3a)

- **Selection lives in `MainWindow`**, not in the document, and is not undoable. A left click
  in the viewport emits the ray under the cursor; `forge::pick()` (core) finds the nearest
  body by testing triangles in each body's own coordinates.
- **`PropertiesPanel` never edits the document.** It emits requests; `MainWindow` turns each
  into a command (typed moves use `SetPlacementCommand(..., mergeable=false)` so each edit is
  one undo step) and then refreshes the panel from the document.
- **`.f3d` format** (`core/FileFormat.h`): a zip (miniz) holding `document.json`
  (nlohmann-json) with `format`, `formatVersion` (now 1), `createdBy`, `units` and `bodies`.
  The zip is built in memory and written with C++ streams so Windows paths with any
  characters work; it is written to `<name>.saving` and then renamed over the target.
  Readers reject newer `formatVersion`s and unknown shape types with a clear message.
  When the format changes, bump `kFormatVersion` and keep reading older versions.
- **Placement → transform:** `placementTransform()` (`core/Transform.h`) is the single
  definition of where a body is: translate to (x, y, z), then rotate about the body's centre
  (`pivotOf(spec)`), X first, then Y, then Z, about fixed axes (R = Rz·Ry·Rx). The viewport's
  model matrix, `Document::worldBounds()` and `pick()` all use it.
- **Format history:** v1 (0.3.0) stored only rotationZ; v2 (0.3.1) adds rotationX and
  rotationY; v3 (0.4.1) stores cylinder radiusX / radiusY instead of radius. `fromJson`
  reads all three.
- Opening replaces all bodies with `Document::replaceAll()` (checks everything first) and
  clears the undo history.

Linux development builds need miniz from outside the system packages: install it to a
prefix and configure with `FORGE3D_EXTRA_PREFIX=<prefix> cmake --preset linux-dev`.

## Gizmo and dragging (slice 3b)

```
Viewport (mouse)  --leftPressed(ray, handle)-->  MainWindow drag controller
                  --leftDragged(ray, pixel, mods)-->   computes the new Body from the
                  --leftReleased(wasDrag)-->           state at drag start, previews it
                                                       on the Document, then records ONE
                                                       EditBodyCommand(before, after)
```

- **`view::Gizmo`** is rebuilt from the camera each frame, so it is a constant size on
  screen. It produces camera-facing triangles (no wide-line support needed in OpenGL core)
  and does hit testing in pixels. Arrows and rings use the **plate** axes; face handles use
  the **body's** axes (they follow a tilted body).
- **Drags always start from the body as it was at mouse-down** (`Drag::before`), never
  from the previous preview, so snapping is exact and nothing accumulates rounding.
- **Preview edits the Document directly** (not undoable); on release one
  `EditBodyCommand(before, after)` goes on the stack, and Esc restores `before`.
  `EditBodyCommand` carries both states, so recording it after the preview is a no-op redo.
- **Rotation drags** sum on-screen angle changes around the projected centre (so turns past
  180° keep going) and flip the sign when the axis points away from the viewer, so the
  grabbed part of the ring follows the mouse. The result goes through
  `rotatedAboutPlateAxis()`, which composes the turn with the current rotation and
  converts back to X/Y/Z angles (`eulerXYZ()`; at exactly ±90° about Y, Z is reported as 0).
- **Resizing** keeps an anchor fixed in the plate (`resizedFace()` solves for the new
  placement), so it works on tilted bodies too. Anchors: the opposite end for top/bottom
  handles; the opposite side at base level for box side handles; the centre line at the base
  for cylinder side handles. `ResizeOptions` adds `uniform` (scale everything by one factor,
  never below `minValue`) and `keepRound` (cylinder side handles change both radii).
- **Cylinders** have `radiusX` / `radiusY`. `CylinderSpec{r, h}` is round and
  `CylinderSpec{rx, ry, h}` elliptical (constructors, so old two-value call sites keep their
  meaning). Unequal radii are built as an elliptic face extruded with `BRepPrimAPI_MakePrism`.
- **"Round" is UI state**, not stored: when a cylinder is selected it starts ticked if the
  radii are equal. "Uniform" is a window-wide setting shared by the toolbar and Properties.

## Combined shapes (slice 3c)

- A **result** is a `Body` with `boolean` set (`BooleanSpec`: op, operand ids, pivot).
  Its parts stay in `Document::bodies()`; **which body is inside which is derived** from
  the results' operand lists (`parentOf()`), so it can never disagree with them. A part
  belongs to at most one result; results can be parts of other results.
- **Coordinates:** a part's placement is relative to its result. `localTransform(id)` maps
  a body into its parent; `worldTransform(id)` chains up to the plate. Drawing, picking and
  bounds use `worldTransform`. Only top-level bodies are drawn and picked; a selected part
  is drawn as a see-through "ghost" on top.
- **Geometry:** `Document::shape(id)` is the exact `TopoDS_Shape` in body coordinates,
  cached. A result's shape = its parts' shapes, each moved by its `localTransform`, then
  Fuse / Cut / Common (BRepAlgoAPI), then `ShapeUpgrade_UnifySameDomain`. Changing a part's
  spec or placement clears the caches of every result above it (`invalidate()`).
- **Pivot (stored):** the placement of a result is defined about the pivot stored when it
  was made, so editing a part never makes a tilted result jump.
- **Turning centre (slice 3c2):** rotation (gizmo rings, typed angles) turns a result
  about `Document::visibleCentre(id)`, the centre of the exact bounding box of its solid,
  so cut-away parts don't count. `rotatedAboutPlateAxis(body, axis, deg, centre)` and
  `withRotation(body, angles, centre)` build the new transform with that point fixed and
  convert back with `placementFromTransform(t, pivotOf(body))`, so the stored pivot never
  has to change. New results store their visible centre as the pivot. The gizmo is drawn
  at the visible centre.
- **Bounds:** `worldBounds(id)` is exact (`BRepBndLib::AddOptimal` on the moved solid,
  not the mesh), so a tilted cylinder's box hugs it. `shapeBounds()` does the same for any
  shape.
- **Align Shapes** (`Align.h`): `alignedPlacement(doc, fixed, moving, mode)` moves only the
  position of `moving`, using both world bounding boxes. The facing axis is the one with
  the largest centre gap relative to the combined half sizes (ties: Z, then Y). Meet At
  Face slides along it until the boxes touch; Face Center modes put the moving centre on
  the fixed box's face on the side it is already on (halfway in); Center modes line up
  centres. The app applies all moves in one macro (one Undo).
- **Commands:** `CombineCommand` inserts the result (its parts leave the plate);
  undo removes it (they come back). `SeparateCommand` removes a top-level result and gives
  each part the placement that keeps it where it was (`placementFromTransform()`).
  Delete removes a result first, then its parts (`withDescendants()`), in one macro.
- **Selection** is an ordered list in `MainWindow` (the first picked is what Subtract keeps).

## Shape library (slice 3d)

- `PrimitiveSpec` is a variant of seven specs (Box, Cylinder, Sphere, Cone, Torus, Tube,
  Wedge). All sit centred on X/Y with their lowest point at Z = 0.
- `Body.cpp` holds one `Traits<T>` table per spec: display name, file type name and the
  length fields (member pointer, file key, label, tooltip, whether 0 is allowed). The
  Properties panel (three generic rows), the file format, validation and uniform scaling
  all go through `specFields()` / `specValue()` / `setSpecValue()` / `scaled()`, so a new
  primitive needs: its struct, a `Traits` entry, `makeX()` in Primitives, and cases in
  `halfExtents()` and `resizeOne()` (both `static_assert` on unhandled types).
- **Round groups (0.6.1):** a field's `roundGroup` links the X / Y (/ Z) radii of one
  round part (e.g. a cone's bottom radii are group 1, its top radii group 2). "Round"
  in the panel and `ResizeOptions::keepRound` change a group together; `isRound()` and
  `madeRound()` work on groups. Ovals: ellipses all start at +X so lofts don't twist;
  oval cone = ruled `BRepOffsetAPI_ThruSections`; ellipsoid = sphere stretched with
  `BRepBuilderAPI_GTransform`; torus with an oval tube is revolved, with an oval ring it
  is swept (`BRepOffsetAPI_MakePipe`). The pyramid is sewn from planar faces (repeated
  top corners dropped, so points and ridges work). Torus validity: tube radius < (small
  ring radius)^2 / (large ring radius), so the hole never closes.
- `halfExtents(spec)` gives the bounding box; `pivotOf()` and the gizmo handles use it.
  `dimension()` is the full height for Z, and for X/Y the full width (box, wedge) or the
  radius (round shapes).
- OpenCASCADE: sphere / cone / torus from `BRepPrimAPI`; equal cone radii build a
  cylinder (OCCT refuses that cone); the tube is a ring face extruded; the wedge is a
  right-triangle face extruded along Y.

## Split (slice 4a)

- A **Split result** is a combine result with `op = Split`, one operand and a plane
  (`planePoint`, `planeNormal`, in the result's coordinates; the kept side is the one
  the normal points to). Geometry: the part, placed, `BRepAlgoAPI_Common` with a huge
  box on the kept side, then UnifySameDomain.
- `splitBody()` (Split.h) previews both halves first and refuses, changing nothing, if
  either is empty; then, in one macro, it either wraps the shape in one result or, for
  both halves, adds a `duplicateTree()` copy and wraps each in a result.
- Moving a cut later is `withSplitPlane()` + `EditBodyCommand`; the plane is given on
  the plate and converted into the result's coordinates. `Document::setBoolean()`
  changes a result's pivot / plane but never its parts.
- The UI keeps the plane as tilts around X and Y plus an offset from the shape's
  visible centre (`planeFromTilts()` / `tiltsOfPlane()`). The plane and arrow are extra
  display items; `DisplayItem::alpha < 1` draws see-through items after the solids,
  depth-tested but not depth-writing.

## Handles on parts and combined shapes (slice 4b)

- A part's handles work in plate directions; the drag converts to the part's own
  placement inside its parent: `movedOnPlate(body, delta, parentWorld)` and
  `rotatedAboutPlateAxis(..., parentWorld)`. Resize uses `resizedFace()` unchanged: it
  keeps the anchor fixed in the parent's coordinates, so also on the plate.
- Resizing a combined shape is `scaledTree(doc, id, factors, anchor)`: the shape's own
  placement stays; each part gets new sizes and position, `p' = S (p + c - A) + A - c'`
  (c, c' the part's pivot before / after). A nested shape keeps its placement and
  scales its contents about the anchor seen from inside it; a Split plane's point
  scales and its normal scales inversely. Uneven factors need each part's axes to lie
  within directions that stretch alike (any turn about Z is fine when only Z
  stretches); otherwise `NotScalable`, and the app falls back to even scaling.
- The drag computes from a snapshot `Document` taken at the start (the live one holds
  the preview), previews every changed body, and records one `EditBodiesCommand`.

## Arrange: Duplicate, clipboard, Mirror, Group (slice 4c)

- The clipboard holds `BodyTree`s (a shape and its parts, parts first) captured by value,
  so pasting works after the originals are deleted. `cloneTree()` gives new ids and
  names ("Box 1 copy") and remaps operands; `addCopies()` inserts trees as one step.
- **Mirror** is a result with one operand and a plane through the shape's visible
  centre: geometry = the placed part transformed by `gp_Trsf::SetMirror`. Scaling keeps
  it exact when the stretch is along or across the mirror (always true for the plate-
  axis planes the UI makes).
- **Group** is a result whose shape is a `TopoDS_Compound` of the placed parts (no
  boolean), so they move, turn, scale, combine and save as one.
- Several selected shapes share a gizmo at their combined bounds' centre (plate axes,
  no resize); the drag previews every shape and records one `EditBodiesCommand`.

## Export (slice 5a)

- `exportMeshes()` tessellates a copy of each shape (`BRepBuilderAPI_Copy` without its
  mesh, so display triangles stay as they are) at export quality (0.01 mm, 0.15 rad),
  moves the points onto the plate and welds them on a 1e-5 mm grid; triangles that
  collapse are dropped and edges not used exactly twice are counted (`openEdges`).
- Writers: binary STL (one solid), OBJ (one `o` per shape, 1-based global indices) and
  3MF (zip of `[Content_Types].xml`, `_rels/.rels`, `3D/3dmodel.model`, one object and
  build item per shape, `unit="millimeter"`). All write to `<file>.saving` and rename.
- Send to Slicer writes a 3MF under the temp folder and starts the chosen program
  (`QProcess::startDetached`) or the .3mf file association (`QDesktopServices`).
  The choice is kept in QSettings (`slicer/path`; empty = file association).

## Import (slice 5b)

- An imported shape is a primitive like any other: `MeshSpec` holds a shared, never-
  changed `MeshData` (welded triangles, centred like a primitive, natural size) plus
  width / depth / height, so sizing, handles, Uniform and scaling all work unchanged.
- Drawing, bounds, picking and export use the triangles directly (`displayMesh()`); a
  B-rep (`makeMeshSolid()`: one plane face per triangle, vertices and edges shared, no
  sewing) is only built when a boolean needs it. Open meshes give a shell and are kept
  out of booleans and Split.
- `repairMesh()`: weld on a grid of 1e-6 of the size, drop empty / repeated triangles,
  orient each piece consistently through two-triangle edges, fill each simple boundary
  loop with a fan around its centroid, turn pieces with negative volume, count what's
  left open or non-manifold, then centre.
- Readers: STL (binary if the size matches the triangle count, else text), OBJ (points
  shared across objects are copied per object), 3MF (a small tag scanner; components
  and build-item transforms composed; `unit` converted to mm).
- .f3d (version 9): each mesh body's triangles are stored as `meshes/<id>.bin`
  (`F3DMESH1`, counts, size, closed flag, floats, indices); the JSON names the entry.

## Mesh engine (slice 5c)

- Two geometry kernels. OCCT B-reps stay the kernel for primitives and their results.
  Anything with an imported mesh in it uses **Manifold** (`MeshKernel.h`, wrapping
  `manifold::Manifold` as a shared, immutable `MeshSolid`), because a B-rep boolean on a
  million plane faces takes minutes and Manifold takes about a second.
- `Document::usesMeshEngine(id)`: true for a `MeshSpec`, and for a result with any mesh-
  engine part. `meshSolid(id)` builds (and caches, invalidated like the shape cache) the
  solid: a `MeshSpec` from its welded triangles scaled to its size; a primitive taking
  part from its export-quality triangles in its own coordinates; a result by combining
  its parts' solids moved by their placements (`combineMeshes`: Merge = batch union,
  Subtract, Intersect, Split = trim by plane, Mirror, Group = triangles side by side).
- `previewResult(spec)` answers "empty?" and bounds before a result is made, for either
  kernel. The last mesh-engine preview is kept (with copies of its parts) so making the
  result straight after reuses it instead of working it out again.
- Display, bounds, centre and export of mesh-engine results read the solid's triangles
  (`meshkernel::displayMesh` / `triangles`); `shape(id)` still builds a B-rep from them
  if something asks, but nothing on the normal paths does.
- Repair (`repairMesh`) welds by sorting grid cells and matches edges with a sorted edge
  table, not maps: 1.3M triangles in under 2 s. Export skips welding for meshes that
  already share corners and counts open edges by sorting.
- Manifold refuses meshes that aren't closed (`MeshEngineError`); open imports are
  already kept out of combining and Split.

## Text and Emboss (slice 5d)

- Letters come from the fonts installed on the PC through OCCT (`Font_FontMgr`,
  `StdPrs_BRepFont`, `StdPrs_BRepTextBuilder`, FreeType). `Text.h` hides it; one mutex
  guards the font code (not thread-safe). The first font scan takes a second or two, so
  the app starts it on a background thread after the first frame (`text::warmUp`).
- `TextSpec` is a primitive like a box: the laid-out words (font size 10, cached) are
  stretched to width x depth and pushed up `height`. Changing the words or font goes
  through `text::withText`, which keeps the letter size and stretch, so the block grows
  with the words. Stacked (vertical) text puts a line break after every letter
  (`text::stacked`, UTF-8 aware) and centres the lines. Saved as type "text" with text / font / bold / italic (format 10).
- Emboss is a combine op (`BooleanOp::Emboss`, one part, `EmbossText` in the spec,
  planePoint / planeNormal = the spot and the way the surface faces there, in the
  result's coordinates). It always uses the mesh engine.
- `emboss::letters` makes the letters' solid on the part's triangles:
  1. `text::flatLetters`: the letter faces triangulated flat, centred, turned, and every
     edge split until none is longer than letterHeight / 25, so letters can bend.
  2. Wrapping, like smoothing on a sticker: a plane through the spot cuts the surface
     along a baseline running "across"; from each step along it a second cut, square to
     the baseline, runs "up". A letter point (u, v) goes u along the baseline, then v up
     its column, both measured along the surface. Cuts are followed triangle to
     neighbouring triangle (edge table of the triangles near the words), so each costs
     only what it crosses. Running off the surface, or words longer than the way round
     a closed shape, is an error.
  Big shapes (over 150,000 triangles) preview the words alone (`previewWords`), drawn
  over the shape; the cut happens on Apply.
  3. Each point stands out along the surface's facing there (corner normals averaged over
     faces bent less than 35°, so box faces stay square). Raised: depth out, a little in;
     engraved: depth in, a little out. Tops, bottoms and outline walls make a closed
     piece per letter piece; pieces are united, then merged into or cut from the part.
- `Document::previewMesh` draws the result before it is made (the Emboss tool's live
  preview); the last preview is kept, so applying doesn't work it out again.

## Edges: rounding, fillets, chamfers, bevels (slice 5e)

- A combine op (`BooleanOp::Edges`, one solid part, `EdgeFinish` in the spec: kind,
  size, angle, picked edges). Worked out by OCCT: `BRepFilletAPI_MakeFillet` for
  Rounding / inside Fillets, `BRepFilletAPI_MakeChamfer` (`Add` for Chamfer, `AddDA` for Bevel:
  width on the picked face, angle to it). A Fillet on an outside edge is a cove:
  `cutCoves` subtracts everything within the radius of the edges (a cylinder along a
  straight edge, a torus segment along an arc, a swept circle otherwise, and a ball at
  each end so corners join). Not for mesh-engine shapes.
- `edges::analyse` lists the edges two faces meet at (no seams), with a polyline each
  and how they bend: Convex (rounding), Concave (fillet), Smooth (nothing to do).
  Concave = walking off the edge across one face heads the way the other face points.
- Picks are stored by place (`EdgeRef`: a point on the edge, a point on the face it was
  picked from), in the result's coordinates, plus (`edges::locate`) where the edge sits
  within the part's box (0..1 per axis) and which way its face points. `edges::match`
  finds each pick again: same place; else same spot in the (resized) box with a face
  facing the same way; else the nearest suitable edge within a fifth of the shape's
  size. Bevels pick their face by its facing. The Edges tool re-opens with
  `pickedEdges`, matched the same way.
- The tool: `Viewport::hovered` gives the ray under the mouse; the window finds the
  suitable edge drawn within 9 px that the shape doesn't hide (`edges::FaceFinder`),
  draws picks and hover as thin tubes, and previews the result via
  `Document::previewMesh` (now for OCCT combines too).

## History: steps, switching off, the rollback bar (slice 6)

- An object's history is read from its result tree: the main line follows each step's
  first part down to the starting shape (`history::steps`, oldest first). Other parts
  are the step's tools and appear under it in the Objects tree.
- Steps can be switched off: `Body::suppressed` (by hand) or `Body::rolledBack` (below
  the bar). Off, a step passes its shape through (`Document::passThrough`: the first
  part for one-part steps and Subtract, all parts side by side for Merge / Intersect /
  Group). Saved in the file (format 12).
- The bar sits below the oldest rolled-back step on the main line (`history::barAt`);
  moving it is one EditBodiesCommand (`history::rolledTo`). While rolled back, Edges
  and Emboss work on the last shown step (`history::tip`) and the new step is put in
  between it and the next one (`Document::insertStep`, InsertStepCommand). Its picks
  are converted into the coordinates of the step that will hold it. Combining,
  mirroring and splitting a rolled-back object are blocked until it's rolled forward.
- A step that can't be built (an earlier change left it nothing to work on) is passed
  through like a switched-off one, and `Document::problemWith` says why; the tree marks
  it. Deleting a step (`RemoveStepCommand`) puts its first part back in its place and
  its tools back on the plate.
- Merge / Subtract / Intersect can be switched into each other in place
  (`Document::setBoolean` allows it).
- Subtract `throughAll`: each straight tool (box, cylinder, tube, text) is rebuilt with
  its height stretched to reach past the first part's box along the tool's own Z
  (`Document::throughTool`), in both engines.
- Emboss centring (`emboss::centeredOnFace`): spread from the triangle at the spot
  across edges bending less than 35° to get the face, take its extent along the words'
  across / up directions, and drop onto the face above the middle.

## Sketches, Pad and Pocket (slice 7)

- `sketch::Sketch` (core, no OpenCASCADE): points (point 0 is the fixed origin), radii,
  geometry (lines, circles, arcs by point index) and constraints (rules and
  dimensions). `sketch::solve` is a damped least-squares (Levenberg–Marquardt) solver
  with a numeric Jacobian; residuals are in millimetres (angles scaled by the sketch's
  size). It reports `freedom` (variables minus the Jacobian's rank) and the rules it
  couldn't meet. While dragging, `pull` adds weak residuals towards the mouse.
  Tangency at a shared end point is written as "square to the radius" (or "centres in
  line"), since the distance form has no slope there.
- `makeRule` makes ready-to-add rules (dimensions take the current measure; Tangent
  picks its side), and the editing helpers keep indices consistent when points are
  joined or geometry removed.
- `sketch::faces` (SketchShape) builds the closed outlines into faces: wires found from
  the edges, nested by containment (even depth solid, odd depth a hole).
  `PadSpec{sketch, length, reversed, midplane}` is a primitive; its solid is the
  prism of those faces. It turns about the sketch origin (`pivotOf` = 0); handles and
  rotation use its box like a combined shape's.
- Sketching on a face: `sketch::planeOfFace` gives the face's frame (origin at its
  centre of area, Z out of the solid, X along the plate's X on up / down faces, else
  level) and its outline. The pad's placement is that frame
  (`placementFromTransform`). On a face, Finish adds the pad and a Merge (Pad) or
  Subtract (Pocket: the pad reversed into the solid, Through all optional) in one
  macro. Changing a sketch later is one EditBodyCommand on the pad (plus the step for
  Through all); `outlinesOnPlane` finds the face under it again to show.
- App: `SketchView` (a QWidget swapped in for the 3D view by a QStackedWidget) draws
  and edits the sketch with its own undo; `SketchPanel` holds the finish options.
  While sketching every other window command is switched off (`lockForSketch`), so
  the sketch keys (L, R, C, A, S, H, V, D, Delete, Ctrl+Z) don't clash.
- File format 13: `"pad"` bodies carry the sketch as JSON.

## Revolve, Hole, Shell (slice 8)

- `RevolveSpec{sketch, axis, angle, reversed, midplane}`: the sketch's faces spun round
  one of its lines (`sketch::revolveShape`, BRepPrimAPI_MakeRevol), refused when the
  outline crosses the axis. Made like a pad (Revolve adds, Groove subtracts on a face).
  On the plate its frame stands the sketch up (sketch Y = plate Z) and lifts it onto
  the plate.
- `HoleSpec{sketch, kind, size, tapped, diameters, depth}`: a tool body whose solid
  (`sketch::holeShape`) is one cutter per loose point of the sketch (points used by no
  curve: `sketch::loosePoints`), each a profile spun round Z, going down from a little
  above the face. A Hole step is a Subtract of it (Through all: `throughTool` makes the
  holes as deep as the part reaches below the face). `holeSizes` holds the ISO metric
  table (clearance medium fit, tap drill, counterbore, countersink).
- `BooleanOp::Shell` + `ShellFinish{thickness, outward, open faces}`: one-part step
  like Edges. Open faces are `FaceRef`s (a point on the face, its normal, and where the
  point sits in the part's box), matched like edge picks: exactly, then by box spot and
  facing, then nearest (`shell::match`). Open faces → BRepOffsetAPI_MakeThickSolid;
  none → the solid minus its inward offset (or the outward offset minus the solid).
- App: `HolePanel` and `ShellPanel` like the Edges panel; the Hole tool previews by
  cutting its cutters from the shape directly. **Place exactly...** opens the hole spots
  in the sketch view (positions only) and returns to the Hole panel.
- `removeGeos` now keeps points that stood on their own; `removePoints` removes points.
- File format 14: `"revolve"` and `"hole"` bodies (with their sketches), `"shell"` steps.

## Middle planes and the ribbon (slice 9)

- `sketch::middlePlane(which, centre)` gives the front (X right, Z up, facing -Y), side
  (Y right, Z up, facing +X) or top frame through a point (the shape's box centre);
  `sketch::sectionOutlines` cuts the shape with that plane (BRepAlgoAPI_Section) for the
  sketch view's reference lines. Finishing works as on a face (Merge / Subtract step);
  when a sketch is changed later and no face lies in its plane, the section is shown.
- The ribbon is a fixed toolbar holding a QTabWidget; each tab is rows of groups of
  QToolButtons that run the window's existing actions (so enabling, menus and
  shortcuts are unchanged). The Sketch button is a split button whose menu holds the
  plane choices.

## Follow (slice 10)

- `BooleanOp::Follow` + `FollowFinish{path sketch, origin / xAxis / normal, relative,
  ridge, profile, width, depth, custom sketch}`: a one-part step like Shell.
- Laying the path (`follow::laidPath`): the sketch's lines and arcs are joined into runs
  and sampled; a walker starts at the origin (on the surface; after resizing, moved to
  the same spot in the part's box and onto the surface) and takes small steps
  (about 1/400 of the part's size) along its own across / ahead directions, each step
  snapped to the nearest point on the part's faces (the face it was on first, else
  BRepExtrema on the faces), its directions carried over to the new tangent plane.
  On a flat face this reproduces the drawing exactly; on a cylinder it wraps without
  stretching.
- Sweeping (`follow::swept`): each run becomes a wire of B-spline edges (one per drawn
  curve); a second wire 1 mm out along the surface normals guides
  BRepOffsetAPI_MakePipeShell, so the cross-section stays upright to the surface.
  Corners use round transitions. The swept solid is cut from (groove) or fused to
  (ridge) the part. Cross-sections reach a little past the surface so the result is
  clean.
- App: `FollowPanel`; the path and the cross-section are drawn in the sketch view
  (opened from the panel, like the Hole tool's **Place exactly**). The preview shows
  the result and the laid path as orange tubes.
- File format 15: `"follow"` steps.

## View cube (slice 20)

- `ViewCube` (src/app): pure geometry and drawing. Six faces (Front = -Y, Z up), each
  split 3 × 3 into pieces whose look-from direction is the face normal plus the
  piece's offset (so edges and corners give 45° and three-quarter views); only faces
  turned towards the viewer are drawn and hit-tested, in an orthographic projection of
  the view matrix's rotation. Labels are drawn with a QTransform mapping the face's
  square onto its outline.
- `Viewport` paints it with QPainter after the GL scene, takes left clicks on it (and
  on the three buttons under it) before anything else, and turns the camera with a
  QVariantAnimation over `OrbitCamera::setAngles` (the short way round in yaw).

## Sculpting (slices 17–23)

- `sculpt::welded` (shared corners), `sculpt::refined` (edges split at their middles
  until short enough; conforming, so a closed mesh stays closed) and `sculpt::Sculptor`
  (core, `Sculpt.h`): point neighbours and point→triangle lists in compressed rows;
  `hit` (brute-force Möller–Trumbore over all triangles: ~20 ms at 500k, the first
  thing to speed up with a BVH); `apply(Dab)` walks out from the triangle under the
  brush through neighbours inside the ball, moves those points (Draw: along the
  falloff-weighted average normal, 0.08 × radius × strength at the middle; Smooth: 4
  rounds of Laplacian), then recomputes normals for them and their neighbours.
- Brushes (slice 18): Inflate (each point along its own normal), Flatten (towards the
  falloff-weighted plane), Pinch (towards the centre, along the surface), Clay (points
  under a plane just above the area rise to it), Grab (`beginGrab` takes the points and
  weights, `moveGrab(offset)` sets each to its start + offset × weight; the app moves
  the offset across a plane through the grab point facing the view). `Symmetry` mirrors
  dabs and grabs across planes through the shape's middle; images start from
  `nearestPoint` (brute force).
- Detail and picking (slice 19): the Sculptor keeps per-point triangle lists (vectors,
  so triangles can be added) and a hashed grid of triangles (cells about twice the mean
  edge; each triangle in every cell its box reaches) walked with Amanatides–Woo for
  `hit`. Moved points move their triangles between cells. `setDetail(finest)`: before
  a dab, `splitAround` splits edges longer than max(finest, radius × 0.08) round the
  touched points (red-green, as `refined`, conforming across the region's edge), the
  first piece keeping the triangle's slot. `topologyVersion()` tells the app to
  re-upload the whole mesh (`Viewport::meshGrew`) instead of a point range; Undo stroke
  keeps whole meshes.
- Mask, Crease, Snake hook (slice 22): the mask is `Mesh::shade` (one float per point,
  0..1, empty when none; split points take the average of their edge's ends). Brush
  moves are scaled by 1 − mask (Smooth per round, Grab and Snake per point). The
  viewport always uploads a shade buffer (attribute 2, zeros when none) and darkens by
  it; point-range updates write it too. Crease: Draw inwards with falloff² plus a pinch
  towards the centre. Snake hook (`beginSnake`/`moveSnake`): per image a tip and the
  points pulled last time; each move splits stretched edges round the tip, then moves
  the points by (to − tip) × falloff × (0.5 + 0.5 × strength) and the tip follows by
  the same factor. Kept as strokes: Mask dabs; MaskClear / MaskInvert with no dabs;
  Snake hook dabs are the tips in turn (the app takes each from a plane through the
  last one, facing the view). File format 19.
- Remesh and Simplify (slice 23, `Remesh.h`): both work on a `Work` mesh (triangles and
  points that can die or be added, per-point triangle lists, open-edge points found
  once and never touched). `remeshed` (Botsch–Kobbelt): split edges > 4/3 L, collapse
  < 4/5 L to the middle (link condition, no fold-over, no edge > 4/3 L), flip towards
  valence 6, slide points to their neighbours' middle along the surface, then put each
  on the nearest point of the original (a grid of its triangles; the mask is
  interpolated from there); 4 rounds. `simplified` (Garland–Heckbert): welds, then
  collapses edges by least quadric error (optimal point, else the better end or the
  middle) from a heap with per-point stamps until the count is reached. Sculpt brush
  `Remesh` is a stroke with the size as radius (`Sculptor::remesh`). `BooleanOp::Simplify`
  (`SimplifyFinish{keep}`) is a mesh-engine one-part step; the app refuses shapes under
  2,000 triangles. File format 20 (and `kLastSculptBrush`, checked against the enum).
- Pattern brush (slice 24, `Patterns.cpp`): built-in patterns are 256-wide grey pictures
  made in code (two repeats of the feature across, seamless, stretched to full range,
  made once); a user's is a `PictureData`. `SculptFinish::patterns` holds those a step
  uses; a stroke has `pattern` (its number) and `tile` (mm per repeat). Between
  `beginPattern`/`endPattern` the Sculptor keeps, per point, where it was, its normal
  and the most weight it has had: a dab sets it to start + normal × depth × height × w
  only where w (falloff × (1 − mask)) beats that, so overlaps don't deepen. The
  picture lies flat across the first dab's facing (u = n × Z, or × X near vertical),
  sampled bilinearly with wrap at start·u / tile; mirror images sample their point
  mirrored back. Detail under it: down to tile / 24. Depth = ±strength × tile × 0.3.
  File format 21.
- The display item points at the sculptor's mesh (aliasing shared_ptr), and
  `Viewport::meshPointsChanged` uploads just the changed range with glBufferSubData.
- Sculpt steps (slice 21): `BooleanOp::Sculpt`, one operand, `SculptFinish{detail,
  strokes}`; each `SculptStroke` keeps brush, invert, radius, strength, mirrors, finest
  detail, its dab centres (floats) and, for Grab, the final offset — all in the part's
  own coordinates, so moving or turning the part carries them with it. A mesh-engine
  op: `Document::sculptStart(part, detail)` is the part's surface (mesh-engine
  triangles, or the B-rep tessellated finely), unplaced, welded and divided to the
  Detail's triangle count (`sculpt::startingMesh`); `sculpt::replayed` plays every
  stroke on it (each dab starts from `triangleAt(centre)`, the mirror planes through
  the start's middle) and the result is placed by the part's `localTransform`. Change
  a size below and the strokes play again on the new surface; scaling maps the
  strokes through the part's old and new placements. The app sculpts in the part's
  coordinates (`worldTransform(part)` shows it) exactly as replay does (centres and offsets rounded to float,
  seeds from `triangleAt`), so live and replayed meshes are identical; Done hands the
  live result to `Document::rememberSculpt` (the last 4, keyed by starting surface and
  strokes) so making or undoing the step doesn't play it again. Editing a step replays
  its strokes and appends new ones (Detail fixed). File format 18: `"sculpt"` op.

## Releases (slice 16)

- `installer/Forge3D.iss` (Inno Setup 6): per-user or all-users install, Start menu,
  optional desktop icon, `.f3d` association (HKA, so it follows the install mode). The
  Windows build makes it and a portable zip after packaging, and on a `v*` tag publishes
  them with `gh release create` (notes from `docs/release-notes/<tag>.md`). See
  docs/RELEASING.md.
- `FORGE_RELEASE_LABEL` (top-level CMakeLists) → `build::kReleaseLabel`; shown after
  the version.
- `updates::newerRelease` (core, tested) reads GitHub's release list; the app fetches it
  with QNetworkAccessManager (Qt Network; on Windows the schannel TLS plugin is
  packaged). Preferences: `updates/atStart`.
- The app icon: `src/app/appicon/forge3d.svg` (window icon, through `icons.qrc`) and
  `forge3d.ico` (the exe, through `Forge3D.rc`).

## Quick start (slice 15)

- `tools/make_quick_start.py` writes the guide twice from one text:
  `docs/QUICK_START.md` (GitHub) and `src/app/help/quick-start.html` (in `help.qrc`
  with the screenshots from `docs/quick-start/`), shown in a QTextBrowser dialog.
  Re-run it after changing the guide.
- `Tour` (src/app/Tour.*): a mouse-transparent overlay that dims the window except the
  target, plus a note (QFrame) placed below / left / right / above the target. Steps
  find ribbon buttons with `MainWindow::ribbonButtonFor(action, tab)`. The first run
  starts it (QSettings `tour/seen`).
- The Properties dock is a QScrollArea; PropertiesPanel's hidden page is size-policy
  Ignored so only the shown page sets its height.

## Icons (slice 14)

- `src/app/icons/*.svg` (24 × 24, 1.6 px strokes, `#3a3f45` lines, `#2b78d0` accent),
  listed in `icons.qrc` (AUTORCC). `ribbonIcon(name)` renders one with QSvgRenderer at
  16–64 px into a QIcon (so Qt's SVG icon plugin isn't needed), swapping the line colour
  for a light one when the window palette is dark. Actions carry the icons; ribbon
  buttons are `ToolButtonTextUnderIcon` at 32 px.

## Phase 1 polish (slice 13)

- `faceUnder` / `laidOnFace` (Arrange): the clicked point and facing from the shape's
  display mesh (`emboss::surfaceAt` with a tiny radius, so a flat face's own facing);
  the turn taking it to -Z (Rodrigues, about the shape's visible centre), then down so
  the lowest mesh point is at Z = 0; back to a placement with `placementFromTransform`.
- Ribbon pages sit in `RibbonScroll` (a QScrollArea as tall as its buttons, plus a
  scroll bar only when the window is too narrow). Undo / Redo ribbon buttons keep
  short text; the full label is the tooltip.
- Objects double-clicks are handled in `eventFilter` (MouseButtonDblClick): the first
  click's selection rebuilds the tree, and QAbstractItemView then drops the
  double-click because its pressed index is gone.

## Emboss pictures (slice 12)

- `EmbossPicture` (in `BooleanSpec::picture`, instead of `emboss`): the name, a shared
  `PictureData` (grey bytes, at most `picture::kMaxSide` = 1000 px; the app converts any
  picture with `picture::fromRgba`, transparent as white; SVG drawn by QSvgRenderer
  first), logo or relief, threshold, invert, width, depth, raised, angle.
- `picture::flatPieces` turns it into `text::FlatPiece`s, the same flat triangles words
  use. Logo: `picture::outlines` (marching squares at the threshold, so outlines run
  smoothly between pixels; Douglas–Peucker to 0.35 px; specks under 4 px² dropped; at
  most 5000 loops / 200000 points), nested by containment into OCCT faces with holes,
  meshed by `text::flatPieces`. Relief: one sheet of at most 200 squares along the long
  side, each point carrying a height share (`FlatPiece::heights`, the shade averaged
  over its square).
- `emboss::onSurface` (was the body of `letters`) lays any pieces on the surface and
  makes them solid; a point with a height share stands out (or sinks) that share of the
  depth (at least 0.02 mm). `emboss::pictureSolid` is the picture's way in. The walks
  across the surface now go the whole span each way, so a loop round the shape is
  always noticed.
- File format 17: `"picture"` with `"image": {width, height, grey}`, grey deflated
  (miniz) and base64, inside document.json.

### Follow: checks (0.20.2)

- `follow::apply` cuts / fuses with a fuzzy value (1e-5 × the part's box diagonal): a
  round groove's tube is centred on the surface, and without it some cuts removed
  nothing. The result must be valid, have one shell per solid, and lose (groove) or
  gain (ridge) volume, else `GeometryError`.
- `checkNotOverItself` (in `swept`, so patterns get it too): a run that comes back
  within 0.9 × the cross-section's width of itself, more than 1.6 × the width further
  along (cyclic if closed), is refused.

## Patterns (slice 11)

- `BooleanOp::Pattern` + `PatternFinish{kind, feature, directions, counts, spacings,
  centre, axis, count, angle}`: a one-part step. `pattern::placements` gives a
  transform per copy (the first the identity); circles turn about a line (Rodrigues).
- The whole part (`feature == false`): a compound of the part placed by each transform
  (like Group; meshes: `meshkernel::together`).
- Its last feature (`feature == true`): the operand must be a Merge / Subtract of two
  parts (its tool, through all stretched as the step does) or a Follow (its swept
  solid, recomputed); the copies of the tool are fused to / cut from the step's result
  in one boolean (OCCT SetArguments / SetTools; meshes: merged / subtracted). Because it
  reads the feature's tool every time, the copies follow any change to it.
  The boolean runs with a fuzzy value (1e-5 × the part's box diagonal) and in
  parallel: without it, overlapping or nearly touching curved copies (a Follow groove
  round a cylinder) took minutes and came out invalid. A `Message_ProgressIndicator`
  (`Deadline`) stops it after 30 s, and a `BRepCheck_Analyzer` check refuses an
  invalid result; both throw `GeometryError`, so the step is marked ⚠.
- Directions and centre are kept in step coordinates (moved like the other steps'
  picks); scaling stretches each spacing by the scale along its direction.
- App: `PatternPanel` (lists with their labels above), preview via `previewMesh`.
- File format 16: `"pattern"` steps.

## Rendering

`Document::mesh()` → `forge::Mesh` (positions, normals, indices) → `DisplayItem`
(mesh + model matrix + colour) → `Viewport::setItems()` → one GPU buffer set per body →
drawn each frame.

Tessellation gives each B-rep face its own vertices, so normals are smooth within a face
and sharp across edges.

## Conventions

- Namespaces: `forge` (core), `forge::primitives`, `forge::view`, `forge::app`.
- Every source file starts with `// SPDX-License-Identifier: GPL-3.0-or-later`.
- Log with `qInfo()`, `qWarning()`, `qCritical()` in app code; they go to the log file.
- Each delivered slice gets a test sheet in `docs/test-sheets/` and a `CHANGELOG.md` entry.

## Measure (slice 25)

- `measure::Shape` (core, `Measure.h`) prepares a placed solid (`pickableShape`): its
  real edges (two faces; no seams) as polylines, their end corners, a `FaceFinder`, and
  face triangles on demand. A `Target` is a face, an edge or a point (plate
  coordinates). `describe` reads the OCCT geometry (BRepAdaptor: line, circle/arc;
  plane, cylinder, cone, sphere, torus; lengths and areas by GCPnts / BRepGProp).
  `between` takes the nearest points (BRepExtrema_DistShapeShape; a point is a vertex),
  the acute angle between directions (a line against a face measured from the face),
  how far apart parallel faces / lines lie, centre to centre (points, or parallel
  axes), and a centre or face-parallel axis to a flat face.
- The app: `pick` finds the shape under the mouse; then a corner within 10 px, else an
  edge within 8 px (not hidden behind the shape), else the face; Shift or a mesh shape:
  the exact point. Shapes are prepared once per Measure session (cleared on any
  document change). Highlights are ghost items (orange hover, red picks, green nearest
  line, blue centre line); the panel shows rich text.

## Threads (slice 26)

- `BooleanOp::Thread`, one operand, `ThreadFinish{face (a FaceRef, as Shell's open
  faces), size, pitch, fit, leftHand}` in step coordinates (`threadSpec`,
  `threadInPlate`, `withThread`; `pickableShape` gives the operand, as for Shell).
- `thread::roundFace` reads the cylindrical face: radius, axis, its extent along the
  axis (UV bounds) and whether it's a hole (the oriented normal points at the axis).
  `suggest` picks the nearest ISO coarse size (a hole by D − P, the tap drill).
- `thread::cutFor` makes closed triangle meshes: a peg's crest at min(R, D/2 − fit)
  (a tube clears the peg down to it if bigger), a hole's at max(R, D/2 − 0.5413 P +
  fit) (a bar opens it up); the groove is a four-sided section (60° flanks, 0.6134 P
  deep, P/8 flats) swept round a helix, 64 steps a turn, run a pitch past both ends and
  trimmed (Manifold intersection) to the face's length. The step subtracts them from
  the part with the mesh engine. File format 22.

## Loft and sweep (slice 27)

- Two more `PrimitiveSpec` kinds made from sketches (before `MeshSpec`, so
  `kPrimitiveKindCount` is size − 6): `LoftSpec{sections (sketch, height), ruled}` and
  `SweepSpec{profile, spiral, path, pitch, turns, leftHand}`. They have no size
  fields: `halfExtents` reads the shape's box and `setSize` / scaling are even only
  (`scaled()` scales the sketches, heights and pitch).
- `loftShape`: each section's outer wire, raised to its height (heights must
  increase; one closed shape each), through `BRepOffsetAPI_ThruSections` (solid,
  ruled or smooth).
- `sweepShape`: `BRepOffsetAPI_MakePipeShell` with the profile's face wire. A drawn
  path is joined into one wire, turned round if drawn from the far end (it must start
  at the sketch origin, where the outline is), and stood up (sketch Y → Z); corrected
  Frenet off, round-corner transitions. A spiral is a 2D line on a
  `Geom_CylindricalSurface` round the sketch's Y axis (radius = the profile's centre),
  swept with a fixed binormal (`SetMode(gp::DY())`); the profile must sit on one side
  of the axis and the pitch must exceed its height. On the plate a spiral uses the
  upright transform, as Revolve does.
- The app: `SketchMode` keeps the loft/sweep being drawn; `storeSketchStage` saves
  the sketch on screen into the current outline or the profile/path before switching
  (`loftStep`, `sweepStage`); neighbouring outlines (or the profile edge-on and an
  upright guide) are grey reference lines. File format 23.

## Sketch tools (slice 28)

- `SketchEdit.h` (core): `roundCorner`, `trimPiece` / `trim`, `offset`, `mirror`. Each
  edits the `Sketch` and adds the rules that hold the result; they throw
  `std::invalid_argument` with a user message and change nothing when they can't.
- Round corner: the two lines are shortened to new points, an arc joins them (two
  Tangent rules and a Radius dimension), and the corner point stays on two helper
  lines Parallel to the lines (sharing their new ends, so in line with them). A
  length on either line becomes a Distance from its far end to the corner; Equal
  rules on them are dropped.
- Trim: `cutsOf` finds where other curves cross a curve (line/line, line/circle,
  circle/circle, within both curves); the piece between the cuts either side of the
  click goes. Ends: the end point is replaced (PointOn the cutting curve, or an
  existing point there). Middle: a second curve is added (lines: Parallel + PointOn;
  arcs: the same centre + Equal). Circles become arcs. Lengths on a cut line go.
- Offset: `chainOf` walks the joined lines and arcs (no branching); each joint moves
  to where the two offset curves meet (smooth joints: straight out); closed chains
  use the signed area to know which way is out. Copies: lines Parallel to the
  originals, arcs on the same centre point, Tangent rules copied, and a `Rule::Gap`
  dimension (two lines: the copy's start a signed distance left of the original;
  circles / arcs: the difference in radius) for each run of pieces joined by Tangent
  rules (a run shares one gap). File format 24.
- Mirror: each point gets an image held by a Symmetric rule (points on the axis are
  shared); arcs swap start and end; circles get an Equal rule. `endsOntoLine` first
  moves loose ends within 3% of the picked curves' size onto the axis (PointOn), and
  the app calls `straighten` (an axis within 10° of upright / level is turned to it,
  its PointOn points with it, and gets a Vertical / Horizontal rule) when the rules
  allow. Both place the points directly: left to the solver, a PointOn pull can send
  the line's free end far away.
- The app: `SketchView::change` wraps a tool (undo snapshot, solve, put back with the
  reason on failure). Trim is a tool mode (`Tool::Trim`, hover shows `trimPiece`);
  the others act on the picks and ask for a size.

## Taper (slice 29)

- `PadSpec::taper` (degrees; 0 keeps the old straight path through `padShape`
  untouched). Each sketch face is pushed from the sketch plane (`taperedPrism`) and its
  side faces leaned with `BRepOffsetAPI_DraftAngle` (neutral plane: the sketch plane;
  pull: the way it's pushed), so planes stay planes and cylinders become cones.
  Midplane: two halves from the sketch plane, fused.
- Too steep is caught first in 2D: the face offset inward by length × tan(taper)
  (`BRepOffsetAPI_MakeOffset`) must keep as many wires as the face has.
- Through-all pockets drop the taper (their tool is rebuilt from below the part).
  Scaling keeps the sides' slope (tan × across / along); uneven across isn't allowed.

## Text in sketches (slice 30)

- `Sketch::texts` (`Words`: text, font, bold, italic, capital height, angle, and `at`,
  a sketch point for the left end of the baseline). The point is an ordinary solver
  point; the letters themselves aren't in the solver. Point renumbering
  (`mergePoints`), `pointsInUse` (so the point isn't a loose point / hole spot),
  `removePoints`, `scale` (even only) and `checkRefs` know about them.
- `wordsFaces` (SketchShape) builds the letters with `text::letterFaces` (em size =
  height / capitalRatio), turned and moved to the point; `faces()` adds their wires to
  the sketch's loops, so the usual even-odd nesting makes letters solid on their own
  and holes inside an outline. Saved as the sketch's `"texts"` (file format 24).
- The app: `Tool::Text` asks with a small dialog; `Pick::Text` picks words by their
  box; outlines for drawing come from `wordsOutlines` (at the origin, unturned) and
  are kept per text / font / style / height in `m_lettering`.

## Section view (slice 31)

- View only: `Viewport::setSection({normal, offset})`. The mesh fragment shader
  discards fragments with dot(normal, world position) > offset (`uModel` gives the
  world position) and, while cutting, draws back-facing fragments (the inside of a
  closed solid seen through the cut) in a flat darker shade lit as the cut plane: the
  cut reads as a filled face without building any geometry. Nothing in the document or
  picking changes.
- `Section::selectedOnly`: the viewport remembers the ids of the selected items
  (`noteSectionShapes`, on every `setItems`; an empty selection keeps the last ones)
  and switches `uClipOn` per item. `sceneBounds(cutOnly)` gives the slider its reach.
- `SectionPanel` in its own dock (hidden until View → Section View); the dock's
  visibility is the on/off switch. `MainWindow::applySection` sets the slider's reach
  from `Viewport::sceneBounds()` when it opens or the axis changes.

## Recent files, plate size, ribbon (slice 32)

- Recent files: `file/recent` in Preferences (native separators, newest first, six),
  noted by `openFile` and `saveTo`; `noteRecentFile({})` rebuilds the menu.
- Plate: `Viewport::setPlateSize` (grid lines counted from the middle, an edge line;
  rebuilt in `paintGL` when dirty); `plate/x`, `plate/y` in Preferences (an app
  setting, not saved in models).
- Ribbon: five tabs (Build, Design, Sculpt, View, Print/Save); `common()` adds Check
  and Undo to each. `Viewport::setLeftDrag` makes the left button orbit, pan or zoom
  (an `ExclusiveOptional` action group: one or none); the Section dock follows
  `m_sectionAction`.

## Fit warning (slice 33)

- `Viewport::checkFit` (on `setItems` and plate changes): an item whose box corners
  all sit inside the plate and under `m_plateZ` fits; otherwise its points are tested
  (a turned shape's box overshoots). Ids that don't fit go in `m_offPlate`; the mesh
  shader's `uWarn` tints them and `offPlateChanged(count)` feeds the status bar.
  `plate/z` and `plate/warn` in Preferences.

## Backup copies (slice 34)

- Each session has `<AppLocalData>/recovery/<time>-<pid>.f3d`, with a `.json` beside
  it (the model's own path, when it was written) and a `QLockFile` (`.lock`) held for
  the session's life. `autosaveNow` (a 2-minute timer; `FORGE3D_AUTOSAVE_SECONDS`
  shortens it for testing) writes only when the stack isn't clean and the document
  changed since the last backup (`m_docSerial`), to a `.part` file swapped in.
- `removeRecovery` on save, open, new and a normal close. At start `offerRecovery`
  lists backups whose lock can be taken (their session is dead) and asks;
  `recoverFrom` loads one and marks the stack modified (`CommandStack::setModified`).

## Slice 35

- Backups: `backup/on`, `backup/minutes` (2..60) in Preferences; `chooseBackups`
  re-applies them to the timer.
- `pick(doc, ray, const PickClip*)` skips hits on a section's hidden side (all bodies,
  or `only`); `MainWindow::pickShown` builds the clip from `Viewport::section()` and
  is what selecting, dragging, Lay on Face and Measure's body pick use.
- `Viewport::setLabels` draws lines with a boxed text at the middle (QPainter, after
  the GL scene). `m_measureLabels` (the live measurement) and `m_keptLabels` (Keep on
  Screen; cleared by the document listener on any change).

## Sketch on the section's cut (slice 36)

- `sketchOnPlane(which, atSection)`: the middle-plane sketch with the plane moved to
  the section's position along its axis (`sketch::middlePlane` at that point;
  `sectionOutlines` gives the reference). `otherWay` is preset when the plane's normal
  points at the hidden side.
- In `sketchFaceClick`, a ray that meets the section plane coming from the hidden side
  at a point inside the shape (`BRepClass3d_SolidClassifier`) is a click on the cut
  face and goes to `sketchOnSection`.

## Theme (slice 37)

- `Theme.h/.cpp`: `theme::apply(app, choice)` sets Fusion with a dark palette for
  Dark (Follow Windows reads `AppsUseLightTheme` in the registry), and the starting
  style and palette for Light (Fusion's light palette if the computer started us dark).
  `theme::look()` gives the colours Forge3D paints itself: the 3D view's background and
  grid, the sketcher's paper, lines and labels, the view cube, the tour note.
- `MainWindow::chooseTheme` switches live: icons are drawn again from their SVGs
  (`setIconNamed` keeps the action → name list), style-sheeted widgets are polished
  again, and the viewport rebuilds its plate lines. `ui/theme` in Preferences.

## Split for printing (slice 38)

- `PrintSplit.h` (core). `sectionLoops` slices the body's display mesh with the plane
  (crossing points computed from a canonical edge order, joined end to end), so it
  works for solids and meshes alike; `sectionArea` uses even-odd nesting.
- `keySpots`: a grid over the cut, kept where it's inside (even-odd) and at least
  r + clearance + 1.2 mm from every edge; grouped by the smallest loop holding it
  (one group per piece of the cut); in each, the roomiest spot, then the furthest
  from those chosen (2, or 3 over 4000 mm²), each checked by a ray through the mesh
  for room for its hole. Diameters ×0.75 and ×0.5 are tried before giving up.
- `splitWithKeys`: `splitBody` (Both), then `ConeSpec` bodies placed along the
  normal: pegs (frustums, embedded 0.3 mm) merged into the back piece, holes (radius
  + clearance, 0.5 mm deeper, same taper) subtracted from the front one; loose pins
  are two cones merged, standing beside the model. All in one macro.
- `smartSplit`: while a piece doesn't fit the volume (X/Y may swap; room along the cut
  axis is reduced by the peg length), cut it across its most-overflowing axis at the
  sampled position (14 samples in the window that leaves a fitting first piece and a
  cuttable rest) with the smallest section area, lightly weighted towards even
  spacing. `planSmartSplit` counts pieces from the box for the confirmation.
- Viewport fit warning: `m_offPlate` holds 2 (too big) or 1 (off the plate, would fit
  if moved; X/Y may swap); `uWarn` 1.0 / 0.5.

## Robustness (0.47.1 audit)

- `SafeApplication` (main.cpp) overrides `QApplication::notify`: a `std::exception`,
  OCCT `Standard_Failure` (not a `std::exception` in OCCT 7) or anything else thrown
  from an event handler is logged and reported in one deferred message box instead of
  ending the process.
- `Document::shape` / `mesh` turn `Standard_Failure` into `GeometryError`, so callers
  only need `catch (const std::exception&)`.
- Input bounds live in core, where both the UI and files go through them:
  `primitives::requirePositive` (1e-4 … 1e6 mm), `text::kMaxLetters` (120),
  `edges::apply` (size ≤ the shape's largest box side), `thread::cutFor` (≤ 2000
  turns), 3MF corner count (counted with memoised component expansion before
  building, 90 M corners), `repairMesh` (finite, |v| ≤ 1e7).
- Files: `fromJson` refuses any number that is non-finite or over 1e7 in size;
  `sketch::damage()` checks every curve's and rule's indices (and that direction rules
  are on curves with two points) after a sketch is read.
- `MainWindow::refreshScene` catches per body: an unbuildable shape is skipped (and
  named in the status bar) rather than ending the loop.
- `tests/fuzz_files.cpp` (hidden tag `[.fuzz]`): reads saved documents from
  `FORGE3D_FUZZ_CORPUS`, checks each still opens, then replaces leaves with odd values
  (`FORGE3D_FUZZ_PER_FILE` per file) and opens and builds every body.
  `FORGE3D_FUZZ_TRACE` names a file that holds the case in hand, for finding hangs.

## Colours (slice 39)

- `Body::colour` (optional 0xRRGGBB); `Document::colourOf` walks first operands until
  a body has one, else `kDefaultColours[(id - 1) % 6]` (the old display palette, now in
  core). `Document::setColour` notifies Modified without invalidating the shape cache.
- `SetColourCommand(ids, colour)`: one undo step for several objects. The app colours
  `history::objectOf` of each selected id (`selectedObjects`).
- File: `"colour": "#RRGGBB"` on a body, only when set (a string, so the reader's
  1e7 number limit doesn't apply). No format-version change: older readers ignore it.
- 3MF export: `ExportMesh::colour`; one `<basematerials>` (id after the objects) with a
  `<base displaycolor="#RRGGBBFF">` per distinct colour; objects carry `pid` / `pindex`.
  Import reads `basematerials` and an object's `pid` / `pindex` (or its first
  triangle's `pid` / `p1`, or a coloured component's) into `RawMesh::colour`.
- UI: `m_colourMenu` (Build → Look), also a submenu in the Objects context menu; a
  `QWidgetAction` grid of `kSwatches` buttons, More Colours… (`QColorDialog`) and
  Automatic. Each choice is applied on a zero-length timer, after the menu has closed.

## Smooth, Extrude Down, looks (slice 40)

- `BooleanOp::Smooth` (`SmoothFinish::strength` 1..10) and `BooleanOp::ExtrudeDown`
  (`planePoint` / `planeNormal`: the plate and "up", in the step's coordinates, set when
  the step is made) are mesh-engine steps. File format 25 adds `"smooth"` /
  `"extrudeDown"`.
- `meshsteps::smoothed` (MeshSteps.cpp): under 150k triangles, remesh to an edge of
  min(diag/60, mean edge) first; then uniform-Laplacian steps (λ 0.5), about
  (reach / edge)² of them (reach = strength × diag / 60; at most 300), open-edge points
  pinned, in chunks of 12, remeshed again between chunks (points drift and bunch up,
  which made lumps); then scaled about the centroid back to the starting volume.
  Points are welded by position first.
- `meshsteps::columnsBelow`: triangles facing down (against up) and above the plane are
  grouped into connected patches. Each patch becomes one closed solid (`solidBelow`):
  the patch turned over on top (lifted a hair), its projection a hair under the plane,
  and walls round its rim. Corners are merged through shared patch edges (union-find),
  so patches touching at a single point don't pinch. Patches over 40k triangles are
  simplified first, with the top lifted by 2× their mean edge. Solids with well-separated
  boxes are packed into one mesh (`packed`), so a curved underside's many small patches
  merge in a few batches. The step is `merged({part, solids…})`.
- `Viewport::Look` (Solid / SeeThrough / Wireframe): see-through draws normal shapes in
  the translucent pass at alpha 0.42, back faces then front faces (face culling);
  wireframe uses `glPolygonMode(GL_LINE)` from `QOpenGLFunctions_3_3_Core` (not on
  OpenGL ES) and an unlit `uWire` path in the shader. `paintGL` now re-enables depth
  testing (and resets the depth mask, blending and culling) every frame, because the
  QPainter overlays leave it off.
- Saved results: `file::save` writes `results/<id>.bin` (magic `F3DRESU1`, a key, then
  `meshToBytes`) for each top-level mesh-engine shape whose solid is already cached and
  that has no known problem in its tree. `file::resultKey` is FNV-1a over
  `kResultsVersion` and the JSON of the shape and everything it's made from (name and
  colour left out, and the top's placement). `file::useSavedResults` (called after
  `replaceAll` on open and recover) checks each key and `seedSolid`s the matches. Bump
  `kResultsVersion` when any mesh-engine step's result changes. `addStepRows` uses
  `knownProblem` rather than `problemWith` for an object whose result is cached, so
  listing steps doesn't build them.

## PLY and glTF import (slice 41)

- `ImportPlyGltf.cpp`: `readPly` parses the header into elements and properties
  (scalars and lists, all eight PLY number kinds), then reads the body as text or
  binary (either byte order), skipping elements it doesn't use. Element counts are
  checked against the bytes left before anything is reserved. Polygons become
  triangle fans; vertex colours are averaged into `RawMesh::colour`.
- `readGltf`: GLB chunks (JSON, BIN), or a `.gltf` whose buffers are `data:` base64 URIs
  or files beside it (percent-decoded). It walks the default scene's node tree
  (matrix or TRS, column-major), one `RawMesh` per node with a mesh (primitives in modes
  4 / 5 / 6 combined). Positions go through the node's world matrix, then
  (x, −z, y) × 1000 (Y-up metres to Z-up mm); a negative determinant reverses the
  winding. Accessors are bounds-checked against their views and buffers; sparse
  accessors and the Draco / meshopt extensions are refused. `baseColorFactor` is
  converted from linear to sRGB for the colour.
- `importFile` skips the "saved in metres?" question for .glb / .gltf as for .3mf.

## Split to Fit, planned (slice 42)

- `FitCut` {axis, position (where it crosses the middle of the model's box), tiltAxis,
  tilt°}, and `planeOf(cut, box)`. `planFitCuts` takes its per-axis counts (and the
  X/Y turn) from `planSmartSplit`, then places each axis's cuts in order. Each cut is
  sampled at the even spacing and 14 places along the allowed range (and, when angled,
  ±10/20/30° around both other axes, near the best level place). The cost is the
  section area (from a mesh slice of the whole model, its points transformed once),
  plus small penalties for distance from even spacing and for leaning. A candidate must
  leave this piece and the rest able to fit: `spanAlong` gives a plane's lowest and
  highest value along the axis over the box's four edges, so the check errs safe.
- `fitProblems` uses the same spans to report pieces that could be too long, cuts that
  cross inside the box, and cuts that miss it. `splitAlong` applies every cut to every
  current piece whose section it has area in (`splitWithKeys`, one macro), passing the
  other planes as `keepClear`. `keySpots` drops candidates whose hole (along its whole
  depth, both ways for pins) comes within the needed radius of those planes.
  `smartSplit` is now `splitAlong(planFitCuts(..., false))`.
- App: `FitMode` (target, plan, selected cut, the box the plan was made from) and
  `FitPanel` (in the Properties dock). The planes are helper `DisplayItem`s (ids from
  `~0 - 100` down). Pressing on one picks it and starts a `Drag::Kind::FitPlane` along
  the cut's axis. `DisplayItem::helper` keeps tool planes and arrows out of the fit
  warning and the Fit view.

## Lay out (slice 43)

- `Layout.h/.cpp`: plate k (0-based) is centred at x = k × (plate width + `kPlateGap`
  20 mm). `plateHolding(box, plate)` gives the plate a box lies wholly on, or -1.
- `flattestSide`: triangles grouped by facing direction (rounded to 1/60); the 12
  largest groups, plus the way it sits now, are scored by `contactArea`, the area of
  triangles lying flat within 0.05 mm of the lowest level with that side down. Fitting
  the printer comes first, `favour` directions (±, within 5°) count triple, and the
  way it sits now must be beaten by half as much again.
- `layOut` (one macro): `laidOnFace(flattestSide)` (or `sitOnPlate`), a quarter turn
  if that's the only way it fits or it puts the long side along X, then shelf packing
  (sorted by depth, then width) with a 2 mm plate margin and `gap` between pieces,
  starting a new plate when a row won't fit behind the last.
- `CommandStack::abortMacro()` undoes and drops the innermost open macro. Every "on
  failure, endMacro then undo" now uses it, so a failure nested inside another macro
  (or before anything was done) can't undo an earlier step.
- App: `refreshScene` sets `Viewport::setPlateCount` from the highest plate holding a
  shape; `buildPlateGeometry` draws plates 2+ (edges and 50 mm lines); `checkFit`
  judges each shape against the plate nearest its middle. Export groups shapes by plate
  and can write one file per plate, shifted back by `plateCentreX`.


## Sculpt engine (slice 44)

- `sculpt::spatialOrder(Mesh&)`: points sorted by a 63-bit Morton (Z-order) key of
  their position in the mesh's box, triangles by their lowest point. The `Sculptor`
  constructor and `setMesh` call it, so a brush's points are close together in memory
  and in the GPU buffers. Saved results (`kResultsVersion` 2) are from meshes in this
  order.
- Change tracking: `noteChanged(points)` / `noteTriangle(t)` mark blocks of 256
  (`kBlockShift` 8). `takeChanges()` returns them as merged runs `[first, last)`, or
  `everything` after a rebuild (new sculptor, `setMesh`, remesh, mask clear/invert).
  `normalsAround`, the mask brush and `splitAround` report what they change.
- The grid that finds the surface: `gridUpdate` no longer refiles moved triangles; it
  puts them on `m_stale` (`m_isStale` keeps each once). `hit` and `triangleAt` test the
  stale triangles directly as well as the grid. `settle(most)` refiles the oldest
  `most` (only those whose cells changed): all on button release, a quarter of them on
  each dab once more than 100,000 are waiting.
- `parallelFor(n, work)` splits loops of 4,096 or more over up to 8 threads: the Draw
  and Inflate brush loops and `normalsOf`.
- App: `MainWindow::sculptShown` passes `takeChanges()` to `Viewport::meshChanged(id,
  MeshChanges)`, which queues runs per mesh (`m_changes`). `syncGpuMeshes` writes each
  merged point run into the position, normal and mask buffers and each triangle run
  into the index buffer (`glBufferSubData`). `upload(..., headroom)` allocates 1.25 ×
  the mesh plus 4,096 points / 8,192 triangles (`GpuMesh::pointRoom`/`triangleRoom`),
  so added detail is a write too; outgrowing the room uploads everything again, with
  more room.
- Qt 6.4 (Linux distributions) has a heap overflow in `QFormLayout` height-for-width
  with hidden rows (QTBUG-109237). The Properties panel keeps its wrapping "Made
  from" label outside the form, and `showRow` hides rows by their widgets before Qt
  6.5.

## Custom shape library (slice 45)

- `ShapeLibrary.h/.cpp` (`forge::library`): a custom shape is an ordinary `.f3d` file
  in the library folder, named by `fileNameFor` (characters Windows can't hold become
  '-', at most 80 bytes). `save` copies each selected shape's tree (`captureTree`) into
  a scratch `Document`, moves the roots so the group's box is centred on the plate's
  middle and resting on it, renames a single root after the shape, seeds the scratch
  document with any results already worked out (`cachedSolid` → `seedSolid`, valid
  because a result doesn't include the root's placement), and `file::save`s it, saved
  results included.
- `add` loads the file into a scratch document, `useSavedResults`, then for each root
  `cloneTree`s it into the model (new ids) shifted to where `suggestPlacement` puts a
  new shape, restores the saved names (a single root takes the file's name), adds it
  in one macro ("Add <name>", `abortMacro` on failure), and seeds each new root with
  the scratch document's result.
- App: `MainWindow::customShapesFolder()` (preference `library/folder`, else
  Documents/Forge3D/Custom Shapes). The Custom submenu of Add Shape is filled on
  `aboutToShow`. `CustomShapesDialog` lists, adds, renames (`library::rename`),
  deletes (`QFile::moveToTrash`) and changes the folder.

## Quick Socket (slice 46)

- `BooleanOp::Socket` (mesh engine), with `SocketFinish` (kind, size, depth, fit,
  printer, snap / grip, peg shape, turn, relief cuts). Like Emboss, the spot is the
  step's `planePoint` / `planeNormal` (facing out), in the coordinates of whatever holds
  the part. File format 26 (`"operation": "socket"`, a `"socket"` object).
- `Socket.h/.cpp`: `socket::cutters` builds closed meshes in a frame at the spot (z into
  the part; x across, as Emboss lays words, turned by `turn`): a ball (UV sphere, its
  corners pushed out so the facets' middles are on the true radius), a prism for pegs
  (polygon corners at `half / cos(π/n)`, so the flats are where asked) or, for round
  shapes, enough sides to stay within about 5 µm. Each starts `max(0.5, size/2)` outside
  the surface. A snap-in ball's middle is at `sqrt(R² − (opening/2)²)` below the opening.
  Relief cuts are slots from the axis out past the hollow. `Document::combineMeshes`
  subtracts them all from the part.
- `socketSpec` / `withSocket` / `socketSpot`; `surfaceUnder` picks on the part of a
  Socket step (as it does for Emboss), so a socket can be moved. `socket::matchingPart`
  gives a Sphere, Cylinder, Box, or a Pad of a hexagon / octagon sketch.
- `Scale`: the spot moves with the shape; scaled evenly, size and depth scale, the fit
  doesn't.
- App: `SocketPanel`, `MainWindow::SocketMode`. The preview is `previewMesh` of the
  step, or, for parts over 300,000 triangles, the cutters drawn as a red ghost. The last
  settings are kept in the preferences (`socket/...`).

## Join Parts (slice 47)

- `Join.h/.cpp` (`forge::join`): a `Feature` is a point and an outward direction in
  plate coordinates, of a kind (Flat, Peg, Hole, Ball, BallSocket, Socket, Spot), with
  a size and a suggested gap. `featureAt` casts the click against the shape's display
  mesh (`emboss::surfaceAt`), then: a Quick Socket step in its history whose hollow
  holds the hit (point: the ball seat's middle, or the peg socket's bottom; gap: its
  fit); for shapes not using the mesh engine, `measure::Shape` gives the face's kind:
  Flat (middle by area), Cylinder (ends from the face's triangles along the axis; the
  open end is the one further from the shape's middle; peg or hole from the hit
  normal against the axis), Sphere (ball or cup); for meshes, `ballAround` fits a
  sphere (least squares) to the points round the hit over growing reaches and keeps
  the largest that stays round (RMS < 2% of r, and the hit on it); then a round side:
  `patchAround` grows the smooth patch from the triangle under the hit (corners joined
  by place; edges bending under 30°), and `roundAround` takes the axis as the
  eigenvector of the area-weighted normals' covariance with the smallest eigenvalue
  (normals all across it, spread round it), fits a circle to the corners across it, and
  gives its ends along the axis; growing pieces of the patch round the click are tried
  and the largest still round is kept; else the spot.
- `mating`: the least turn taking the moving direction (flipped if asked) onto minus
  the fixed one, a spin about the fixed direction by `turn`, then the shift putting the
  moving point on the fixed point plus `along` along it and `acrossX/Y` in the Emboss
  frame. `joinedPlacement` applies it to the shape's world transform
  (`placementFromTransform`).
- `join::apply`: one macro, a `SetPlacementCommand`, then (kept together) `groupBodies`
  with the fixed shape, or, when the fixed shape is a Group, a `SeparateCommand` of it
  and a new group of its members plus the moving part, renamed as it was.
- Quick Socket's Center buttons use `centeredSpot` (Emboss's `centeredOnFace`), which
  picks on a Socket step's part as it does for Emboss.
- App: `JoinPanel`, `MainWindow::JoinMode` (`pick` finds the shape clicked; the moving
  shape's display item takes the new placement as a preview). Apply is one macro
  ("Join A to B") with a `SetPlacementCommand`.

## Split by Mask (slice 48)

- `BooleanOp::MaskSplit` (mesh engine), `MaskSplitFinish`: the dabs (centre, radius,
  erase) in the step's coordinates, in order, and which piece the step keeps. File
  format 27 (`"operation": "maskSplit"`, `"mask": {"piece", "dabs": [[x, y, z, r, erase]]}`).
- `MaskSplit.h/.cpp`: `mask::Field` files the dabs in a grid of cells as big as the
  largest; a point is masked if the last dab covering it painted. `mask::split`:
  `refineNearEdge` splits long edges whose middle is near a dab's sphere (1-, 2- and
  3-edge splits keep the surface joined) down to a quarter of the smallest radius; each
  edge crossing the mask's edge is cut where 32 halvings from its masked end find the
  edge; crossing triangles are split three ways. The masked piece's open edges are
  chained into loops; each loop gets rings drawn in to its middle, then 300 passes of
  umbrella smoothing (a membrane). The masked piece takes the caps, the rest takes them
  reversed: the pieces share the cap exactly.
- `splitByMask` mirrors `splitBody` (a copy of the shape for the second piece, both
  worked out first). `withMask` changes a step and, if it's still on the plate with the
  same dabs, its other piece (the dabs copied in step coordinates, since the pieces may
  have moved apart). `Scale` moves the dabs and grows them when scaled evenly.
- App: `MaskPanel`, `MainWindow::MaskMode`. The part's surface is shown (refined to
  about 60,000 triangles if coarser) with the paint as its shade (the sculpting mask's
  look); each dab sets the shade of the points it covers and sends just those runs to
  the graphics card (`Viewport::meshChanged`). Mouse jumps are filled with dabs a
  quarter of the brush apart.

## Reference images (slice 49)

- `Reference.h/.cpp`: `ReferenceImage` (direction, the picture file's bytes as read,
  shared; its size in pixels; mm per pixel; its middle along the view's right and up;
  turn; how far behind the plate's middle; opacity; shown; active). `reference::frameOf`
  gives each direction's right, up and towards-the-eye (the view cube's faces);
  `corners`, `pointAt`, `hit` (from its own side only), `pick` (active and shown only:
  inactive pictures are never in the way), `calibrated` (sized from two pixels and a
  length, the first point kept where it was), `modelLength` (a real length shown at
  1:N), `placed` (a new picture's size and spot), `validate` (one per direction).
- The pictures are not bodies: `Document::references()` / `setReferences()` (whole set
  at once; their own listener), changed through `SetReferencesCommand` (undoable;
  slider and drag steps merge while the label is the same). So nothing that works on
  bodies (export, Send to Slicer, printing splits, the custom shape library) ever sees
  them.
- File format 28: `"references"` in document.json, and each picture file stored as it
  was in `references/<view>.<kind>`. `file::load` still returns just the bodies;
  `file::loadReferences` reads the pictures (a broken one is left out, never a reason
  to refuse the file).
- App: `ReferencePanel` (a tool panel: View → Pictures → Reference Images), and
  `MainWindow::ReferenceMode` (sizing clicks, dragging). `Viewport::setPictures` draws
  them after the solid shapes, see-through, without writing depth, each only from its
  own side and fading out as it turns edge-on; textures are kept per picture file (at
  most 4096 pixels a side) and the chosen picture is outlined. Pictures are read with
  `Viewport::readPicture` (camera rotation applied) both for their size and for drawing.
  A click outside the panel that hits no shape but an active picture opens the panel on
  it; dragging it moves it. **Show Pictures** hides them all (the view only).

## Quick Hinge (slice 50)

- `BooleanOp::Hinge` (mesh engine), `HingeFinish`: the kind (single, double, swivel),
  the half this step makes (`Fork`: the slot and pin hole, or the swivel's bore with its
  groove; `Tab`: the part's end made into the tab, or the peg put on it), sizes, the pin
  (printed, 1.75 filament, rod), fit, stiff, swing, turn, reach, gap (double), lip
  (swivel) and `link`, a number both halves of one hinge share. The spot is the step's
  planePoint / planeNormal, on the fork's face, facing out of the fork. File format 29
  (`"operation": "hinge"`, `"hinge": {...}`).
- `Hinge.h/.cpp`: a frame at the spot (x along the pin, from `emboss::upFor` and the
  turn; z into the fork). `forkCutters`: the slot down to the pin, a round room for the
  tab's end, deeper slots on the side(s) it bends to, the pin hole through the arms
  (pin + fit). `tabHalf`: clears the other part inside the reach and `fit` off the
  fork's face, adds the tab (or the peg), cuts its pin hole (pin + fit/2 when stiff,
  + 2 fit when free; the peg's slit). `pieces`: the tab, link or peg and printed pins,
  in place, as closed meshes; `pieceBody` makes each an imported-style mesh shape.
  `otherHalf`: the partner's spot and settings (a double hinge's second fork faces back,
  `gap` out, its turn worked out so the pins line up, forward and back swapped).
  `hingePartner` finds the other half by its link number.
- Scaling evenly grows the joint, and a printed pin, but not a filament pin or rod, nor
  the fit.
- App: `HingePanel`, `MainWindow::HingeMode` (like Quick Socket: a spot on the part,
  centring on the face, preview or the red cut on big shapes, a blue ghost of the other
  half). Apply is one undo step: the fork step, the other part's step (if picked), and
  the pieces. A printed pin is cut to the part's width there (rays from both sides along
  the pin). Changing either half (double-click) changes its partner too.


## Scale Calculator and mask colours (0.59.1)

- `ScaleCalculator` (Tools menu, a modeless dialog, made when first opened):
  `reference::modelLength` and `reference::fromMm` (units now include yards);
  settings kept under `scaleCalculator/*`.
- Painting a mask: `DisplayItem::maskColours` (with `unmasked` / `masked`) makes the
  mesh shader draw the shade as a mix of two plain colours with nearly flat light
  (`uMaskOn`). Used for Split by Mask's part and for the sculpted part while the Mask
  brush is chosen (`SculptPanel::brushChanged` refreshes the scene). The colours live
  in `MaskPanel` (preferences `mask/unmaskedColour`, `mask/maskedColour`).

## Pose Test (slice 51)

- `Pose.h/.cpp`: `findJoints` reads the Hinge (fork) and Socket steps: pivot (the pin's
  middle, the ball's middle, half way down a bore), axis, kind (hinge, swivel, ball,
  fixed), the holder (`history::objectOf` the step) and the other part (the tab's, by
  the hinge's link number, else the biggest part on the plate whose box holds the
  pivot). `build` makes the rig: a breadth-first tree from the held part (the biggest
  jointed one unless chosen), other groups from their biggest part, and parts with a
  pivot inside them (pins) riding with the joint's parent side. `transforms` composes
  each joint's turn (about the build-pose pivot) down the tree; `turn` /
  `ballAngles` (bend, sideways, twist: R(across) R(axis × across) R(axis)).
  `collisions` intersects pairs that don't move together (bounding boxes first);
  `range` steps a hinge 5° then 1° each way until parts it moves hit others.
- The pose never touches the bodies: `MainWindow::PoseMode` keeps the angles and the
  moved transforms, multiplies them into the display items' models, and picks with
  `pick(..., posed)`. Hit checks and Find Range run on `QThreadPool`, on copies of the
  parts' solids, and their answers are dropped if the pose has changed since
  (`generation`).
- `SavedPose` (name, held part, angles by step id) in `Document::poses()`, changed with
  `SetPosesCommand`; file format 30 (`"poses"`), read with `file::loadPoses`.

## Tolerance test print (slice 52)

- `Tolerance.h/.cpp`: `steps` (the fits, to 0.01 mm, at most 12), `label` (".15"),
  `digits` (raised seven-segment numbers, no font needed), and `pieces`: a bar per kind
  with `socket::cutters` at each fit (a round peg; a snap ball; a through hole for a
  pin), labels merged on, and the pieces to try (pegs, a ball on a stalk, pins), all as
  closed meshes standing on the plate. The app adds them as mesh shapes
  (`hinge::pieceBody`) in one undo step, beside what's on the plate.
- `app/Fits.h/.cpp`: the measured fits per printer and kind (preferences
  `fit/<resin|fdm>/<peg|ball|pin>`); `fits::starting` gives the measured fit or the
  usual 0.1 / 0.2. SocketPanel and HingePanel use it when the printer (or the socket's
  kind) changes; recording also updates `socket/fit`, `hinge/fit` and
  `split/clearance`. `ToleranceDialog` (Tools menu) makes the test and records.

## Clicks and ridges (slice 53)

- `HingeFinish::clicks` / `clickDepth`: `wedge` makes a triangular ridge or groove;
  `clicksOf` gives where they run (round the pin from the tab hole to the end's edge,
  or along a swivel's peg between the face and the lip) and their width (no more than
  1.2 × the depth, and 0.225 of the spacing). `tabRidges` (the tab, the tab half, each
  end of a link) and `armGrooves` (fork cutters: the groove is the ridge grown by
  1.5 × the fit and set the fit back); `swivelClicks` for pegs and bores. At every
  click the ridges clear the grooves; between, they overlap the arms by about the depth
  less the fit.
- `SocketFinish::ridges` / `ridgeHeight`: the ball cutter has slices of its outer shell
  (a slot through the axis minus the ball shrunk by the height) taken out of it, so
  ribs stay in the cup.
- `pose::Joint::clicks` and `nearestClick`: Pose Test snaps such joints to their
  clicks, and `range` steps by clicks. File format 31.

## Magnet pockets (slice 54)

- `SocketKind::Magnet` (size: the magnet's diameter, depth: its thickness) and
  `SocketFinish::cover` (a skin over it; 0 open). `socket::cutters` cuts a round prism
  from outside the surface (or from `cover` down) to `cover + depth + fit`; no relief
  cuts. `matchingPart` gives a stand-in cylinder; `facingSpot` finds the matching
  pocket's spot on another part: its surface straight out from the spot, within 3 mm,
  facing back. The app cuts both pockets in one macro.
- Pose Test: a magnet is a `Fixed` joint; the held part is found just outside the face.
- File format 32 (`"kind": "magnet"`, `"cover"`).

## Print Check (slice 55)

- `printcheck::faceThickness`: per triangle, a ray from its middle straight in (against
  its outward normal, following the vertex normals if the winding disagrees) to the
  nearest other triangle, up to `kMaxWall` (5 mm), so changing the setting doesn't
  measure again. The triangles go in a uniform grid (about two triangles across a cell,
  at most about four million cells) walked cell by cell (Amanatides–Woo); big meshes
  are split over `std::thread`s.
- `printcheck::classify`: thin (thickness under the setting) and overhang (the normal,
  placed on the plate, below −sin(angle); faces whose corners all lie within 0.05 mm of
  the part's bottom rest on the plate). Builds the shown mesh with each triangle's own
  corners and `Mesh::shade` 0 / 0.5 / 1, and the areas.
- App: `PrintCheckMode` keeps each part's measured mesh and thickness (measured on
  `QThreadPool`, dropped if the part changed since); the settings only re-classify.
  `DisplayItem::checkColours` draws the shade as three flat colours (`uMaskOn` 2 and
  `uOverhang` in the mesh shader).

## Rescale Design (slice 56)

- `Body::hardware` marks a joint part (file key `"hardware"`, left out of the result
  fingerprint; `Document::setHardware`, carried by `EditBodyCommand`). Set by Quick
  Socket's matching part, Quick Hinge's pieces and PrintSplit's `coneBody` and loose
  pins.
- `ScaleOptions{keepJoints, keepWalls}` threads through `scaledTree` (even factors
  only). With `keepJoints` a hardware body is moved rigidly by its own origin
  (`movedRigidly`); Socket, Hinge and Thread steps keep their sizes while their plane
  points move. `keepWalls` keeps `ShellFinish::thickness`.
- `rescaledDesign(doc, ids, factor, anchor, options)`: each top-level body by
  `scaledTree` with the anchor taken into its own frame (a top-level hardware body
  moved whole). `jointCount` counts hardware bodies and joint steps. The app anchors
  at the middle of the footprint at its bottom and applies one `EditBodiesCommand`.

## Figure Guide (slice 57)

- `Mannequin` (Mannequin.h): height, heads, place, turn, shown, and two angles for each
  of ten joints (`MJoint`). `mannequin::landmarks` and `mesh` work out the skeleton
  from the height in heads (head H = height / heads; the rest R = height − H; joint
  heights as shares of R) and pose it by forward kinematics: root → waist → neck and
  shoulders → elbows; root → hips → knees. The figure faces −Y, its left at +X. A
  second pass lifts or lowers the root so the lowest foot (an ellipsoid turned with the
  shin) rests on the plate. Drawn as ellipsoids and rounded rods.
- `Document::mannequin` / `setMannequin` (validated) / `addMannequinListener`;
  `SetMannequinCommand` merges runs with the same label (`kMergeMannequin`).
- File format 33: `"mannequin"` in document.json; `file::loadMannequin` /
  `mannequinFromJson` (a broken one is left out).
- App: `MannequinPanel` (a tool panel like Reference Images); the mesh is rebuilt on
  each change and drawn as a see-through helper item that Fit still counts
  (`DisplayItem::fitted`).

## Hollow (slice 58)

- `BooleanOp::Hollow` with `HollowFinish` (thickness, hole size, `DrainHole`s: point and
  outward normal in step coordinates; file format 34, `"hollow"`). A mesh-engine step.
- `hollow::hollowed`: voxels of `cellFor` (a third of the wall, grown to keep under 16
  million): inside found by a ray up each column (triangles binned by column), then an
  exact squared Euclidean distance transform (Felzenszwalb–Huttenlocher, three 1D passes,
  over the cores) to the nearest outside cell; distance to the surface ≈ that − half a
  cell. The cavity is `meshkernel::levelSet` (Manifold `LevelSet`) of the trilinear field
  at the wall thickness, sampled coarser than the grid (it's never seen), subtracted
  from the part. Not deep enough anywhere: the part is returned as it was.
- `holeCutter`: a 24-sided rod from 1 mm outside the spot to 1.5 × the wall + 1 mm in.
  `lowSpots`: triangle middles, lowest first (then most downward), at least four hole
  sizes apart. `plug`: a cylinder, hole radius less the fit, wall-thick.
- `hollowSpec` / `hollowInPlate` / `withHollow` move the hole spots between plate and
  step coordinates (like Socket). Scale moves the spots; `keepWalls` keeps the thickness,
  `keepJoints` the hole size.
- App: `HollowPanel`, `HollowMode` (holes in plate coordinates, red cutters shown); plugs
  added with the step in one macro, as hardware bodies.

## Surface stamps (slice 59)

- `BooleanOp::Stamp` with `StampFinish` (kind, size, height, sunk, spin, spacing, and
  `StampSpot`s: point, normal and `along`, in step coordinates; file format 35,
  `"stamp"`). A mesh-engine step. `StampKind::Custom` takes a second operand: the shape
  used as the stamp (a custom shape from the library, added and taken into the step).
- `stamp::shape`: built-in stamps made in mm on the origin facing +Z (revolved domes,
  prisms, stadium slots; the screw's slot subtracted), each with a stem
  max(0.4 × size, 0.5 mm) the other way; sunk is the same mirrored in Z. A custom shape
  is fitted by its bounds to size × size × height and sunk 15 % into the surface.
- `stamp::frame`: origin on the point, Z the normal, X `along` made square to it, then
  turned by spin. `apply`: raised merges the part with every placed stamp (one batch);
  sunk subtracts them. `rowPoints` spreads points evenly so the last lands on the end.
- App: `StampPanel`, `StampMode` (spots in plate coordinates, `groups` for Remove Last).
  A press records the row start, a drag rebuilds the row (each point dropped onto the
  surface along the averaged normal), a release keeps it; a click adds one.
- Scale moves the spots and, evenly scaled, grows the size, height and spacing.

## Panel lines (slice 60)

- `BooleanOp::PanelLines` with `PanelLineFinish` (profile, width, depth, and
  `PanelLine`s of `PanelPoint`s: point and normal, close together, in step coordinates;
  file format 36, each point stored as six numbers). A mesh-engine step.
- The app lays each line between clicks: points every `panel::pointSpacing(width)`
  along the straight run, each dropped onto the surface along the two clicks' averaged
  normal (`surfaceUnder`), so the step itself needs no ray casting.
- `panel::cutters`: one convex prism per pair of neighbouring points, the section
  (V: a pentagon with a point at the depth; square; round: a half-ellipse) set upright
  to the surface at each end and square to the piece, each end reaching on
  min(width/2, half the piece) so bends have no gaps. `apply` subtracts them all in one
  batch; a closed line has a piece back to its start.
- App: `PanelLinePanel`, `PanelLineMode` (finished lines, the clicked points of the line
  being drawn and the surface pieces between them, re-laid when the width changes).

## Straight lines (0.69.1)

- `MainWindow::straightPlane`: Shift gives the level plane through the line's last
  point (normal +Z); Ctrl the upright one across the view (normal up × the view's level
  direction). `onSurfaceInPlane` moves a point into the plane, then back onto the
  surface along its normal's part lying in the plane, so the point stays in it.
- Panel Lines keep each piece's plane (`PanelLineMode::planes`) to lay it again when the
  width changes; Stamp rows use the plane through the row's start.

## Split for painting (slice 61)

- `MaskSplitFinish` gains `keys` and `keyFit` (file format 37: `"keyFit"` in the step's
  `"mask"`, present only when keyed).
- `mask::split` also gives a `KeySpot` per cap: the cap's middle point after smoothing,
  the cap's area-weighted normal (out of the masked piece into the rest), a direction
  across it (towards the loop's first point) and the room (nearest loop point).
- `mask::keyed`: an isosceles triangular prism per spot big enough (`keySize`: a third
  of the room, at most 3 mm, none under 0.5 mm; `keyLength` 1.5 × that, 1–4 mm). The
  masked piece merges pegs from −length to +length; the rest subtracts them grown by
  2 × fit (in the size) from −0.5 to length + fit. Both pieces work the spots out from
  the same mask, so they match.
- `maskSplitSpec` / `splitByMask` take a key fit (negative: none); `withMask` can change
  the keys on both pieces.

## Kit layout (slice 62)

- `kit::plan`: parts sorted biggest first (depth, then width), packed into shelf rows
  about √(total area) × 1.1 wide; rows stacked with a bar under each and one over the
  last, side bars, and `gap` (grown to fit the number tags) all round. Each part's gate
  runs from the nearer bar (mid-height) to the part's point scoring lowest on distance
  to that bar plus half its height off the bar (a few thousand of its points sampled),
  0.4 mm into it. Tags (1 mm plates) with `tolerance::digits` numbers sit beside each
  gate in the gap. Everything is merged into one closed mesh.
- `kit::make`: one macro: an `EditBodiesCommand` moving (and renaming) the parts, the
  frame added as a mesh body (`hinge::pieceBody`), and optionally a Merge of the frame
  and parts.
- `EditBodyCommand` / `EditBodiesCommand` now apply the name as well.

## Kit name tag (0.71.1)

- `kit::Settings::name` / `includeName`: the words are made with `emboss::letters`
  (raised 0.6 mm) on a big flat plate first to measure them, shrunk to fit the frame's
  width if need be (2 mm letters at least), then laid on a 1.2 mm tag under the bottom
  bar, overlapping it 0.2 mm, and merged with the frame.

## Parts list (slice 63)

- `parts::rows`: per top-level shape (and, if asked, the operands of a Merge or Group
  under it at depth 1) its world-box size, `meshkernel::volume` of its solid, weight =
  volume (cm³) × density × fill × (1 + waste), cost = weight × price per kg. `total`
  sums the depth-0 rows. `csv` (quoted where needed) and `html` (escaped) render it.
- App: `PartsListDialog` (material presets from `parts::materials`, recomputed on every
  change through a callback to the document); copy as tab-separated cells, CSV with a
  byte-order mark, PDF through `QTextDocument::print` on a `QPdfWriter` (Qt GUI only, no
  print-support module).

## Tidy-up towards 1.0 (slice 64)

- Help: `help/figure-tools.html` (in `help.qrc`), shown by `MainWindow::showFigureTools`
  in a `QTextBrowser` dialog like the Quick Start, from Help → Figure, Toy and Kit Tools.
- `tests/test_heavy.cpp`: hidden `[.heavy]` timings on a 1.3-million-triangle bumpy ball
  (Print Check measuring and colouring, Hollow, a row of Stamps, Panel Lines, the shown
  mesh). Not run by CTest; run `forge_tests "[.heavy]" -s` to see them.
- `docs/release-notes/v0.73.0.md`: the notes the publish step needs for v0.73.0.

## Pose Figure (slice 65)

- Core `Rig.h` / `Rig.cpp` (namespace `rig`): a 19-point skeleton (`rig::Point`) and 14 joints (`rig::Joint`: the
  figure guide's 10 in its order, then wrists and ankles), 15 bones. `BooleanOp::Posed` with `PosedFinish` (points
  in the step's coordinates, absolute angles in the figure guide's convention, blend, feetFlat, onGround); a mesh
  engine step, file format 38 (operation "posed").
- Angles are absolute (0 = standing straight), so the guide's presets work on any figure. Each joint's rest turn is
  measured from the points; `restAngles` gives the angles it was made in, and a per-joint correction
  (`local(rest)^-1 * restTurn`) carries what the angles can't say (a twist, a lean), so the made angles move
  nothing exactly.
- `rig::fit`: torso from 7.5-head proportions of the mesh's height, centred on the waist's surface; arms out if
  something reaches past the shoulder above mid-thigh (else down); feet from the lowest surface each side; elbows,
  wrists, knees and shoulders centred across the limb.
- `rig::Skin`: weights per vertex to the nearest bones (distance to each bone's segments; smoothstep falloff over
  `blend` from the nearest, top four kept), worked out once (multithreaded); `posed()` blends dual quaternions.
  About 0.1 s for weights and 0.02 s per pose on 650 thousand points.
- App: `PoseFigurePanel` (stages Fit / Pose), `MainWindow::PoseFigureMode` (rest mesh in step coordinates, the
  skin, the posed preview, the skeleton drawn ghosted on top). Dragging a ball: fitting moves it in the view plane
  (mirrored about the waist's X); posing searches the joint above it for the angles that point its bone at the
  mouse (`rig::moves`, a halving pattern search within the joint's range).

## Paint (slice 66)

- Core `Paint.h` / `Paint.cpp` (namespace `paint`): `BooleanOp::Paint` with `PaintFinish` (dabs in order:
  centre in the step's coordinates, radius, colour 0xRRGGBB, erase). A mesh engine step whose shape is its
  part's, divided finer (`paintSurface`: `sculpt::refined` to about 60 thousand triangles) when it has fewer.
  File format 39 (operation "paint": a "colours" list of "#RRGGBB" and dabs `[x, y, z, r, colour number]`).
- Colours are spatial, like Split by Mask's dabs: `paint::Field` files dabs in a grid (dabs much bigger than most,
  such as Fill All, kept apart and checked everywhere); a triangle takes the last dab over its middle
  (`triangleColours`). `objectPaint` gathers every switched-on Paint step of an object's history into its own
  coordinates, so later steps that move the shape rigidly keep the paint on it (steps that reshape it, such as a
  pose after painting, don't carry it).
- Display: `Mesh::paint` (four floats per point: colour and how much) as vertex attribute 3; the mesh shader mixes
  it over the shape's colour. `MainWindow::paintedMesh` caches each painted object's coloured copy by mesh pointer
  and dabs. The Paint tool shows the fine surface with each triangle's own corners and updates only the triangles
  under each dab (their middles filed in a grid).
- 3MF: `ExportMesh::triangleColours`; base materials hold the shapes' colours then the painted ones; painted
  triangles get `pid`/`p1`, plus `slic3rpe:mmu_segmentation` and `paint_color` (filament n: "4", "8", then
  "0C".."DC") when there are 16 colours or fewer.
- Split by Mask: `paint::maskFor` turns one colour's dabs into mask dabs (other colours' dabs rub out).

## Joint standards (slice 67)

- Core `JointStandard.h` / `.cpp` (namespace `standards`): `Standard` (name, notes, joints) and `Joint` (name, a
  `SocketFinish` or a `HingeFinish`). `applied` puts a joint's sizes on a socket or hinge being made, keeping its
  fit, printer, turn (and a hinge's half and link); `jointFrom` keeps the sizes from one. `toleranceSizes` sizes
  the tolerance test from the first ball, round peg and printed hinge pin. JSON ("forge3d-joint-standards",
  version 1) for the library and for sharing; not part of the .f3d file.
- App: `Standards.h` (`standardsfile`: Documents/Forge3D/Joint Standards.json and the one in use, a preference;
  `StandardRow`, the row at the top of SocketPanel and HingePanel), `JointStandardsDialog` (Tools menu),
  `MainWindow::refreshStandardRows` / `saveToStandard`.

## Cut into Parts (slice 68)

- Core `LimbCut.h` / `.cpp` (namespace `limbcut`): `BooleanOp::LimbCut` with `LimbCutFinish` (the joint, the cut's
  point and normal, the limb's reach as rods, the gap, which piece). A mesh engine step: the reach (merged rounded
  rods, `rod`) trimmed at the cut plane, intersected with the part (the limb) or subtracted from it (the rest).
  File format 40 (operation "limbCut").
- `plan`: the cut through the joint's ball, square to the limb (halfway between the two bones at elbows, knees,
  wrists and ankles); the reach rods along the bones below, each as fat as nearly all (97 %) of the surface nearest
  that bone (`rig::nearestBones`), so a stray point (the crotch nearest a thigh) doesn't swell it; the limb's
  thickness at the cut, the median distance of the limb's surface round it.
- `cutIntoParts`: from the middle out, each cut makes the rest (on the piece) and the limb (on a copy, its solid
  seeded so it isn't worked out again); each bone's piece is tracked, so later cuts find their limb, and pieces are
  named by `rig::pieceName`. Then the joints on the finished pieces: a ball joint is a Socket step in the limb and a
  Merge of a ball on a neck (`ballOnNeck`, an imported-style body) onto the other piece; a hinge is a fork step on
  the piece nearer the middle and a tab step (`hinge::otherHalf`) on the limb, sharing a link number, the pin square
  to the limb and the front, the slot reaching just through the limb, and the pins (`hinge::pieces`) as joint parts.
- Rig: bones exposed (`rig::boneOf`, `parentBone`, `boneAndBelow`, `boneTitle`, `pieceName`, `boneSegments`,
  `nearestBones`). (Fixed: `boneSegments` looped over a part of a temporary.)
- App: `CutPartsPanel` (skeleton, Usual Figure, a joint at a time, what goes in, printer) and
  `MainWindow::CutPartsMode` (the figure see-through, the skeleton and red discs ghosted; balls dragged as in Pose
  Figure; the cuts planned again when a ball is let go).
- 0.77.1: cuts on the body go the body's way (shoulders square to ±X, neck and waist level, hips level); elbows,
  knees, wrists and ankles stay square to the limb. Reach measured only beyond the cut, and the first bone's capped
  at 1.4 × the limb's thickness (not for the neck or waist). `rig::fit`: shoulders found by `meetsBody` (along
  the arm's line in from the elbow until the surface round it changes: much more, much less, or further off),
  hips at the crotch (the lowest surface on the middle line), and `centred` run again with a reach just past the
  limb's own surface so a neighbouring limb doesn't pull it.
- 0.77.2: `limbcut::Tilt{forward, side}` turns a cut's normal by hand after the default: `tilted` turns it about
  `cross(n, front)` (forward) and about the back-to-front line (side); right-side joints flip `side`, so equal
  numbers make a mirrored pair. `Choice::tilt` carries it into `cutIntoParts`; the app replans the preview when a
  joint's tilt changes (`CutPartsMode::plannedTilts`).

## Make Mould (slice 69, 0.78.0)

- `BooleanOp::Mould` with `MouldFinish` (which half, parting height, wall, keys, spout and vents, in the step's
  coordinates), worked out by the mesh engine: `mould::apply` takes the part's box plus the wall, subtracts the part
  (and, for the top, the spout, funnel and vents as round rods straight up), trims at the parting height, then adds
  the key pegs (bottom) or cuts their holes, bigger by the fit (top). Keys sit in the box's corners, half way through
  the wall, so they never reach the cavity.
- `mould::widest` samples level outlines (signed area of the triangle-plane crossings) and takes the widest, nearest
  the middle on a near tie; `highest` puts the spout in the middle of a flat top (a straight-down line onto the
  part); `highSpots` keeps the top vertex in each cell of an XY grid that is the highest within a vent gap round it.
- `makeMould` (one macro) gives two Mould steps, the top on a `duplicateTree` copy, lifted together so the bottom
  half stands on the plate; `withMould` changes a half and its pair (same settings but `top`), keeping an upright
  half's underside where it was when the wall changes. `mouldPart` gives the part in the step's coordinates for the
  app, and `embossedPart` sends clicks on a half to the part inside.
- File format 41.
- 0.78.1: `MouldFinish` gained the first cut's `axis` and an optional second cut (`axis2`, `parting2`, `secondIn`:
  both halves or one), with each piece named by `top` and `side2`; `mould::pieces` lists them and `sameMould`
  matches a mould's pieces for `withMould`. Keys: four in the corners of the first cut, two at the far corners of
  the second in each half it cuts; a piece gets a cut's pegs on its low side and holes on its high side.
  `mould::undercuts` files the part's triangles on a grid square to each cut's axis (`Shadow`) and marks a triangle
  when it faces away from its piece's pull (by more than about 3°) or a line from it along the pull meets the part;
  a piece of a second cut may come away along either cut. `bestSplit` scores each axis at its widest place and at
  20–80% across. File format 42.

## Hand Ports (slice 70, 0.79.0)

- `BooleanOp::Port` with `PortFinish` (a peg or a grip hole, its sizes, the spot and outward direction, a grip's way
  out; step coordinates), worked out by the mesh engine: `port::apply` merges a peg (a prism of rings round the
  outward axis, starting inside the part so it joins a curved surface; a chamfer ring; or a neck and a ball as two
  surfaces) or subtracts a round grip hole (2 mm out from the way in to 2 mm past the way out, or through the
  part's whole reach).
- The hand's socket is a Socket step (`port::socketFor`: a peg socket of the peg's shape, size, length and turn, or
  a snap-in ball socket for a ball end), so Quick Socket changes it. `fromSocket` / `jointFor` turn a standard's
  peg or ball joints into a peg or grip size and back; the Hand Ports panel's StandardRow offers them.
- Port steps count as joints for "keep joint sizes" when scaling. File format 43.

## Make Hand (slice 71, 0.80.0)

- `hand::make` builds the hand as a signed-distance field in hand units (the hand's length is 1): a rounded-box palm
  and wrist, each finger three capsules and the thumb three more plus the ball of it, smoothly joined, cut flat at the
  wrist, and meshes it with `meshkernel::levelSet` (L/75 apart). A left hand mirrors the field in X.
- Poses bend each finger's joints round a fixed axis towards the palm. Fist, gripping and pointing fingers are
  *wrapped*: each joint bends as far as it can (in 2° steps, up to its limit) before the segment would come within
  the rod's radius plus its own of a rod in front of the palm (the handle with its fit; a thin core for a fist), so a
  grip fits the handle snugly. The thumb lies across the front of the curled fingers.
- The wrist is made wide and long enough for the socket's room (`socketRadius`, `socketDepth`) plus a wall.
- `hand::addHands` (one macro) adds the mesh (`hinge::pieceBody`), a Socket step at the wrist face (opening down) and,
  gripping, a Port grip step along the handle's line. No file-format change.

## Make Room (slice 72, 0.81.0)

- `pose::room` sweeps the parts a joint moves (as `range` finds them) from the joint's current angle to the target
  on one of its angles, at steps small enough that the scallops between them are under 0.2 µm deep at the turning
  parts' farthest reach (≤ 1°), then past it by the clearance's angle at the farthest overlap. At each step it
  intersects each turning part with each still one (pairs already touching as built are skipped) and maps the
  overlap back into the part to be cut (the still part's or the turning part's as-built frame); the overlaps are
  merged per part.
- `makeRoom` (one macro) adds each cut as a mesh shape and subtracts it from its part with a Subtract step that keeps
  the part's name. The Pose Test panel runs it on the thread pool and applies the result if the document hasn't
  changed meanwhile; the document change rebuilds the pose's joints.

## Texture stamps (slice 73, 0.82.0)

- Seven more built-in patterns in `Patterns.cpp` (chainmail, twill, knit, leather, cracks, wood, pores), made from
  seamless value noise (`smoothNoise`) and seamless cells (`cellDistances`, Worley-style with a jittered point per
  grid square, the grid wrapped).
- `SculptStroke` gained `turn` (the pattern's u/v turned round the first dab's facing) and `once`: a stamp, the
  picture `tile` wide centred on the first dab (`PatternLayer::origin`), sampled without repeating, every point the
  brush reaches facing within about 84° of the pressing direction taking all of it (the picture makes the edges).
  `stampRadius` reaches the picture's corners; a stamp's depth is 6% of its width at full strength (30% for a
  repeat). A stamp stroke keeps only its first dab. File format 44.

## Linked mirrors (slice 74, 0.83.0)

- `BooleanOp::Linked`: a step with no parts and a `MirrorLink` (source id, mirror point and normal). The mesh
  engine makes it (`Document::linkedMirror`): the source followed up through every step it's the first part of
  (`linkedTop`, not into a group), its solid placed on the plate, reflected in the plane, the triangles turned the
  right way out. Its plate coordinates are its own (pivot set from the result at creation), so it can be moved on.
- Keeping up: `Document::notify` first calls `touchLinks`, which clears the caches of every linked mirror whose source
  (followed up to the top of the plate) is where the change was (any link at all on a removal), and of links of those
  links, then invalidates what's above each and tells listeners they changed. A guard stops it re-entering, and a
  thread-local set refuses a link that would take in itself.
- A problem (the source gone, the step off) leaves it empty with the problem noted. It's added with
  `AddBodyCommand` (CombineCommand needs parts); `withLinkPlane` moves the mirror; `unlinkMirror` swaps it (on the
  plate) for a mesh shape of its triangles. Scaling refuses it. File format 45.

## Will it stand? (slice 75, 0.84.0)

- `balance::of` takes the Pose Test parts (as-built solids, the pose on top): each part's volume and centre from
  signed tetrahedra, weighted together into the centre of weight; the ground is the lowest posed point. Points within
  0.4 mm of it are joined into patches along the surface's edges (union-find), each a `Foot` with its outline (convex
  hull) and middle; the support is the hull of them all. The margin is the distance from the centre's foot to the
  support's nearest edge (negative outside), and the lean `atan(margin / height)`.
- `pegSpots` maps each patch's middle back through its part's pose into as-built coordinates, facing down; the app
  makes a Peg Socket step at each in one macro. Pose Test redraws the balance whenever it rechecks for hits.

## Display bases (slice 76, 0.85.0)

- `displaybase::make` builds the base from a `balance::Balance` as posed: it reaches round the support, the centre of
  weight and the peg spots (the posed middles of the feet, `footSpots`), by the margin. Round and hexagonal bases
  are centred on the middle of that box and reach its farthest point; square ones are the box; ovals are the box's
  half-widths × √2 (so they hold its corners). The plate is stacked outlines (bottom, the bevel's start, the inset
  top) with its top at the ground; pegs are rods (their tops chamfered) merged on, holes rods subtracted (with the
  fit).
- `addDisplayBase` leaves out any earlier base (named "Display base..."), adds the base as a mesh shape and, if asked,
  the foot holes, in one macro. `addFootHoles` (shared with Peg Hole in Each Foot) skips a spot within 0.6 mm of
  an existing Socket step's plate point in that part's tree, checks each hole against the part first, then makes
  them, a second hole in the same part going into the step the first made.

## Design variables (slice 77, 0.86.0)

- `Variable{name, formula, note}`; the table is on the Document (`variables()`, `setVariables`, checked by
  `variables::checkTable`, with its own listeners), saved as the root's "variables". `variables::evaluate` is a
  small recursive-descent parser (+ - * / ^ right to left, unary minus, brackets, pi, min/max/abs/sqrt/round/floor/
  ceil, names looked up); `compute` works the table out in any order, a loop or a broken one a problem without
  spoiling the others.
- `Body::formulas`: field key -> formula. Keys are a primitive's spec field keys ("width", "radiusX") and the
  placement's "at.x" ... "at.rotationZ" (`hasField`, `fieldValue`, `setFieldValue`, `fieldLabel`). `applied` puts each
  formula's value in. Saved per body as "formulas" (left out of the result key: it doesn't change the shape).
  `EditBodyCommand` carries them (`Document::setFormulas`).
- `SetVariablesCommand` changes the table and, through `variableChanges`, every body following it (renames carried
  into their formulas, formulas naming a variable that's gone dropped, the new spec validated first) as one
  EditBodies step. Setting a field's formula is an EditBodyCommand; the app drops a field's formula when a different
  number is typed in it in Properties (`MainWindow::runEdit`). Other edits (handles, Align) leave formulas alone, so
  the next table change puts the value back. File format 46.

## Instruction sheets (slice 78, 0.87.0)

- `parts::Row` gained `id` and `number`: rows numbered in order, skipping a joined shape that has its parts listed
  after it (`inside`).
- `illustrate::exploded` takes the numbered rows' world meshes (`meshSolid` through `worldTransform`) and moves each
  by `spread` × (its bounds centre − the mean of the centres). `illustrate::render` is a software rasteriser: an
  orthographic camera per view (Left looks from −X, as the view cube), a z-buffer and part-id buffer at 2× size,
  flat shading of each triangle (two-sided, the part's colour lightened), outlines where the id changes (drawn on the
  nearer part) or the depth jumps by more than 2% of the scene, averaged down with alpha.
- Balloons: each part's anchor is the visible pixel (3 px in from its edge) nearest the middle of what shows. Of 24
  directions, the nearest clear spot each way (the balloon and a ring round it off every part, apart from other
  balloons, inside the picture) is scored by leader length, the length over other parts, crossings of earlier
  leaders, and turning from straight out of the middle; the cheapest wins.
- The app paints the picture and the balloons (vector) with QPainter onto a QPdfWriter at 200 dpi, then the parts
  list and notes, starting new pages as they fill.

## Sewing patterns (slice 79, 0.88.0)

- `sewing::fromPaint` colours the shape's triangles from its paint (`paint::triangleColours`, the shape welded),
  places them as they stand on the plate, and calls `sewing::make` with the triangles of one colour.
- `make`: unpainted patches enclosed by paint and under 5% of its area are filled in. The plane through the middle
  of the region's bounds (normal +Y for front/back, +X for left/right) cuts it: triangles crossing it are clipped,
  the points on it shared by both sides through an edge map. Each side's edge-connected parts are pieces (crumbs
  under 0.5% dropped), named by side and ordered by X.
- Each piece is thinned to at most 4000 triangles (`remesh::simplified`, open edges kept) and laid flat: the start
  is the piece seen along its average facing, or Tutte's embedding (the longest edge loop round a circle by arc
  length, uniform Laplacian) if more than a tenth of it folds that way; mirrored starts are flipped. Then up to
  150 as-rigid-as-possible passes (Liu et al.: per triangle the closest rotation from the cotangent-weighted
  covariance, then two cotangent-Laplacian solves with one point held), stopping when nothing moves more than
  1e-4 of the size. The solves are Jacobi-preconditioned conjugate gradients on compressed rows.
- Reported: the 95th-percentile and worst edge-length change, folds over 0.2% of the area. The piece is turned so
  the area-weighted image of world +Z points up the page, moved to the origin, and its edge loops (outer first,
  anticlockwise) smoothed twice and simplified (Douglas-Peucker, 0.05 mm).
- The app makes the cutting line as the stitching path united with its stroke (twice the allowance wide, round
  joins), lays pieces out in rows across the printable width after a 50 mm check square, and draws the same
  QPainter code into the preview, a tiled QPdfWriter (600 dpi, mm units) and a QSvgGenerator (10 units per mm).

## Pictures for sharing (slice 80, 0.89.0)

- `render::itemsOf` takes the shapes' world meshes, colours and per-triangle paint (`paint::triangleColours`).
  `render::picture` is a software renderer: a perspective camera (28° high) on the bounding sphere's middle,
  distance radius / (sin(half the narrower view) × fill), so every turn frames the same; corner normals smoothed
  between faces under 40° apart (sharp edges stay), the points welded at 1e-4 mm; a z-buffer of 1/depth with
  perspective-correct normals at `smooth`× size; per sample a hemisphere ambient, key, fill and rim lights fixed
  to the camera, and a Blinn highlight, in squared (near-linear) colour; one-sample cracks closed from a side.
- The ground's shadow: the model's lowest point over a 256² grid round it, exp(-height / (0.35 × radius)), three
  box blurs; background samples whose ray meets the ground plane darken by it (as see-through black when clear).
- `render::gif`: one median-cut palette (255 colours and a see-through one if any pixel is) from up to 300k
  samples of every frame, nearest colours cached by 15-bit colour, a 4×4 Bayer dither of ±8, LZW with a
  stamped 4096×256 table (no clearing), the NETSCAPE2.0 loop block and a delay per frame. The test reads it back
  with a decoder written the way browsers decode.
- The app renders in a QThread (frames counted for a QProgressDialog, Stop between frames) and writes PNG through
  QImage.

## Joint sizes from the variables (slice 81, 0.90.0)

- `variables` gained step fields ("socket.size"... "port.ball") read and written through member pointers into the
  step's `SocketFinish`, `HingeFinish` or `PortFinish` (`stepValue`). `variableChanges` checks each changed joint with
  `socket::check` / `hinge::check` / `port::check`, and for a hinge with a partner remakes the partner from the half
  with the lower id (`hinge::otherHalf`, `withHinge`, its half and link kept, its formulas kept).
- App: `FormulaFields` gives a tool panel's spin boxes the = key and the context menu (several boxes may share a
  field), tints them, and drops a field's formula when the user types or steps a number in one of its boxes (a box
  the user touched, not programmatic changes). Each panel's `attachFormulas` registers its boxes; the main window
  loads a step's formulas when editing it and stores the panel's on Apply (`withPanelFormulas` keeps the step's
  other keys), on both hinge halves and a magnet's matching pocket, maps a peg's to a Hand Ports socket's, and gives
  Add Matching Part's shape radius and length formulas.

## Hinge pieces that follow the hinge (slice 82, 0.91.0)

- `Body::jointPiece` (`JointPiece{step, index, withTab, pinSpan, madeAt, label}`) marks a shape Quick Hinge made: its
  place in `hinge::pieces`, the arguments it was made with, where it was put and the name it was given. Saved as a
  body's "jointPiece" (format 47); `EditBodyCommand` carries it (`Document::setJointPiece`).
- `refreshedPieces(doc, step, finish, spot)` remakes each piece of a step (pin spans no longer than the new reach),
  moving a piece only if it's still where it was made (unturned), renaming one whose name still starts with its
  label. `variableChanges` adds them for every changed hinge step; the app adds them (for the step and its partner)
  to the Change joint macro.

## Moving by hand stops following the variables (slice 83, 0.92.0)

- `variables::dropChanged(before, after)` removes the formulas of fields whose value changed and returns their
  labels. The app uses it when a handle drag is committed (one body or a combined shape's parts), in `runEdit`, and
  through `placementCommand` (an EditBodyCommand that drops them when a formula is affected, else the plain
  SetPlacementCommand) for Align and Sit on Plate; `tellDropped` says so in the status bar. The variables' own
  changes (SetVariablesCommand) don't go through it.

## Faster Make Room (slice 84, 0.93.0)

- `pose::room`: still parts are placed once (the joint doesn't move them) and cut to the box the turning parts'
  boxes sweep through (their corners turned at 73 angles from the start to 20° past the target, grown by the most a
  turn between two of those can bulge a corner); turning parts are cut, in their own coordinates, to the box the
  still parts' remaining boxes map back to at those angles. Every solid is evaluated before sharing.
- The steps' transforms are worked out first (they share the angles map); the booleans run on up to 8 threads
  pulling step numbers from an atomic counter, each keeping its own pieces and farthest reach, merged after (a
  thread's exception is rethrown). The clearance sweep goes the same way.
- A hidden benchmark: `forge_tests "[.bench]" -s` ("making room on detailed parts").

## Seams you paint (slice 85, 0.94.0)

- `sewing::make` takes `seams` (per triangle). Seam triangles are kept with the cloth (not holes), and each takes the
  cloth triangle it's reached from, out from the cloth a ring at a time (`source`); seam paint not reached is
  dropped. Two triangles side by side join (into a piece, and at their shared points) only if their sources touch
  (share a point): along a line they do, across its middle they don't. Clipped triangles keep their source.
- Each piece's points are copied per group of corners joined round them, so a line's middle opens even where the
  cloth joins round the other way (a sleeve becomes a strip).

## Pictures of a pose (slice 86, 0.95.0)

- `render::itemsOf(doc, ids, moved)` applies each shape's pose transform after its world transform (as Pose Test's
  `moved`); `PictureDialog` takes ready-made items as well as shapes. Pose Test's button passes every top-level
  shape with `m_poseMode.moved`.

## Cut surfaces for Split by Mask (slice 87, 0.96.0)

- `MaskSplitFinish` has `cut` (`MaskCut::Curved`, `Flat`, `Dome`) and `fit` (the socket's clearance), saved as the
  mask's `"cut"` and `"fit"` (format 48).
- `mask::split(..., cut)`: for Flat and Dome the mask's edge must be one loop. The plane goes through the loop's
  middle, its normal the loop's area vector, turned out of the masked part. The refined surface is re-cut by the
  plane (crossing edges shared through an edge map); the masked piece is the triangles on the masked side joined,
  not across the plane, to ones whose middle is masked. The cap is made as before (a flat loop gives a flat cap).
- Dome: `Pieces::dome` at the cap's key spot, foot radius 0.6 × the cap's room, height 0.45 × that (none under
  1 mm of room). `mask::domed` merges the top of a ball (cut by a slab from just under the cut) onto the masked piece,
  or subtracts the same ball grown by `fit` (and a slab grown by it) from the rest. Keys are off with a dome.

## A joint at a split (slice 88, 0.97.0)

- `splitjoint` (SplitJoint.h): `planeSpot` finds the point of a plane's section (`sectionLoops`) farthest from its
  edges (a grid, then finer grids round the best); `maskSpot` takes the mask cut's one `KeySpot` (now with `reach`, the
  farthest edge). `Spot.normal` faces out of the first piece (socket, fork, bore) into the second.
- `addJoint` does what Cut into Parts does at a joint, sized by `limbcut::ballFor` / `hingeFor` from the spot's room
  (or the size given): a Socket step and `ballOnNeck` merged on; Hinge steps on both (the tab half from the first
  piece's end) and the pin and link added as hardware; or Magnet Socket steps facing each other.
- `splitWithJoint`: `splitBody`, then for a gap (`limbcut::gapFor`: ball, double hinge) the back half's plane moved
  back by it (keeping its own, flipped, normal), then `addJoint`. `splitByMaskWithJoint`: `splitByMask` without keys,
  then a disc of the gap's thickness subtracted from the rest round the joint. One macro each; nothing new in the file.
- App: `JointAtCutBox` (kind, labelled on top; size with "Fit the cut" at 0; fit), remembered under split/... and
  mask/...; it turns the pegs or keys off while a joint is chosen.

## Rotate for Best Print (slice 89, 0.98.0)

- `orient` (PrintOrient.h): `facts(mesh, down, goal)` measures a way down: height along it; overhang area (faces
  facing down more than the overhang angle allows, not on the plate) and support volume (their area × how much they
  face down × height above the plate); base area (flat faces within 0.2 mm of the plate); staircase area (faces 30° to
  80° from upright); and `alongLength`, the main axis's (area-weighted surface PCA) share standing up, times how
  elongated the part is.
- Scores (lower better, in mm-like units using a typical width √(area/6)): Fastest height + support volume / width²;
  Quality (3 × overhang + staircase) / area × width + a little height; Strongest 4 × width × alongLength + support.
  All add a penalty when under 2% of the surface rests on the plate.
- `best` tries the 26 cube directions, the 24 biggest flat-face directions and 200 spread round a sphere, keeping the
  current way unless one is better by 2%. `bestPlacement` works in plate coordinates and turns with `laidOnFace`.
- App: `RotateForPrintDialog` (goal labelled on top, a Now / Turned table), work cached per goal; applied with
  `placementCommand` in one macro, as Sit on Plate.

## Flat mask cuts with uneven paint (slice 90, 0.98.1)

- `mask::split` (Flat, Dome): the plane fits the longest edge loop (centre weighted by edge length); loops shorter
  than half of it (gaps in the paint, specks) are ignored, and two or more at least half as long are refused as a band.
- The masked side is the largest-area painted patch on the plane's masked side (patches joined by edges not along the
  plane), grown from there as before, so specks elsewhere don't seed other regions.
- The dome and `splitjoint::maskSpot` take the key spot with the greatest reach (the main cap), not the first or only.

## A tidier ribbon (slice 91, 0.99.0)

- `MainWindow` ribbon tabs: Build, Design, Figure Design, Features, Sculpt, Tools, View, Print/Save; `common()` adds
  only the Undo group. The tab you were on is still kept by name (a tab that's gone falls back to Build).
- `m_manageLibraryAction` (Tools → Library) runs `manageCustomShapes` (the CustomShapesDialog, also on Add Shape →
  Custom). Rotate for Best Print's one action appears on Tools and Print/Save.
- User-visible text uses American spelling (Color, Mold); code names, settings keys and file fields keep theirs.

## Rotate for Best Print for resin (slice 92, 0.100.0)

- `orient::Settings` has `printer` (Filament, Resin) and `turnToFit`. `Facts::largestLayer` is the biggest slice: each
  triangle's up-facing area (n·up × area, signed) binned by height into 256 bands, summed from the top down (the
  surface above a height closes over the slice there).
- Resin scores: Fastest = height (+ a little support and peel); Quality = (3 × overhang + base + 0.3 × staircase) /
  area × width + 0.6 × largestLayer / width; Strongest = 4 × width × alongLength + peel + support. No stability term.
- `turnToFit(points)`: the 2D outline (monotone chain), the smallest box along one of its sides (kept only for a 1%
  gain), then a quarter turn if needed so the long side is along X. `bestPlacement` applies it after `laidOnFace` with
  `rotatedAboutPlateAxis(…, 2, angle, visibleCentre)`.

## Faster Split by Mask (slice 93, 0.101.0)

- `refineNearEdge` now splits a triangle only if `Field::changesAcross` finds the mask state changing over it (sampled
  on a grid about half the smallest dab apart, skipped when no dab cell is near), and only its longest side (so slivers
  left by merges get squarer). Only triangles made by the last pass are looked at again. Before, any dab's sphere near
  an edge triggered a split, which refined the whole painted area where strokes overlap.
- Caps: the inner rings have at most 96 points, zipped to the full-resolution edge loop (stepping whichever of the two
  is behind), so a cap costs about (n + 96 × rings) triangles rather than n × rings, and the 300 smoothing passes run on
  far fewer points.
- A hidden benchmark test, `[maskbench]`, times a dense-stroke split.

## A joint at a split follows its cut (slice 94, 0.102.0)

- `BooleanSpec::cutJoint` (`CutJoint{kind, size, fit, link, first}`) on both pieces' Split / MaskSplit steps;
  `Body::jointFor` (= link) on everything `addJoint` makes (its Socket / Hinge / Merge / Subtract steps, the ball, the
  gap disc, hinge pieces). Format 49; both are left out of the results-cache key.
- `splitjoint::joinCut(first, second)` puts the joint in from the cut as it is: a plane's spot from `planeSpot` on the
  first step's operand, the second's plane set to the first's (back by the gap); a mask's spot from `mask::split` on
  the operand's plate triangles with the step's dabs moved to the plate.
- `removeJoint(link)`: the tagged steps newest first (Separate if on the plate, RemoveStep if inside a history), then
  the tagged loose shapes. `moveCut` / `changeMask` run remove → the edit (both pieces) → `joinCut` in one macro, only
  re-adding if something was removed.
- App: Move cut / Change mask go through these when the step has a `cutJoint`; a jointed split can be edited from
  inside a history (startSplit and the Properties button allow it).

## Make Part from paint (slice 95, 0.103.0)

- `mask::Pieces::surface`: the masked piece's own triangles, without caps (the painted patch, cut cleanly along the
  paint's edge by the mask split's refinement).
- `makepart::slab(patch, inner, outer, shrink)`: a closed shell between two offsets of the patch along its vertex
  normals (area-weighted, evened with neighbours 3 times), the outer layer facing out, the inner reversed, and a wall
  on each rim edge. `shrink` moves the rim's points in along the surface (n x edge). Refuses a patch whose rim touches
  itself at a point.
- `makePart`: on top = slab(fit, fit + thickness), a new mesh body. Set in = slab(-thickness, 0, shrink fit), and the
  body a Subtract step of slab(-(thickness + fit), +0.5) (hardware). One macro.
- App: the mask painting mode with `makingPart`; `MaskPanel::startPart` hides the split options and shows the part's
  (placement, thickness, fit; remembered under part/...). On the Figure Design tab.

## Toy joint recipes (slice 96, 0.104.0)

- `limbcut::Recipe` (Butterfly, DropHip, AnkleRocker, AbCrunch) on a `Choice`; `recipeFits` limits each to its joints.
- `cutIntoParts`: after a recipe's cut, a second Limb Cut on the rest makes the block: the plane moved back in by
  1.4 x the limb's radius (3 to 20 mm), its reach one rod round the joint (1.2 x the radius) from there to past the
  cut face. The block owns no bones (named "<joint> block"; ids tracked through later steps).
- Joints: `join(a, b, kind, ..., pinWant)` (the old hinge / ball code, with the pin's direction projected into the
  cut): parent to block is a single hinge (Butterfly upright pin; DropHip and AnkleRocker left to right) or a swivel
  (AbCrunch); block to limb is the choice's kind (a ball, or a hinge front to back for AnkleRocker, left to right for
  AbCrunch).
- App: four recipe types in CutPartsPanel's list before the joint standard's (each enabled only where it fits), and
  a Super Poseable preset.

## Sculpt strength (slice 97, 0.105.0)

- `SculptFinish::strength` (0..1.5, default 1; saved as the sculpt's "strength" only when not 1, so saved results
  of full-strength steps keep their keys). File format 50.
- `Sculptor::restPositions()`: where every point started. Set from the mesh in the constructor and `setMesh` (after
  `spatialOrder`, so a Remesh stroke starts afresh with what was sculpted before it baked in); `splitAround` gives a
  new middle point the middle of its ends' rests.
- `sculpt::replayedFully` returns the full-strength mesh and its rests; `atStrength(full, rest, s)` puts each point
  at rest + s x (moved - rest) and works out the normals again. `replayed` is the two together.
- `Document`'s known sculpts are kept at strength 1 with their rests, so changing a step's strength is a blend,
  not a replay. The app's sculpt mode hands over the sculptor's rests when it finishes.
- App: Properties shows a slider and percent box for a sculpt step; dragging sends the change when let go. An
  `EditBodyCommand` ("Sculpt strength"). Editing the step's strokes keeps its strength.

## Show and hide (slice 98, 0.106.0)

- `MainWindow::m_hiddenObjects`: top-level ids left out of the view. Only a view setting: not in the document, the
  file or the undo stack; cleared on New, Open and recovery, and ids no longer top level are dropped on each
  `refreshScene`.
- `refreshScene` skips a hidden shape unless it's selected: then it's drawn see-through (a ghost, picked in Objects
  so its handles have something to show), or as usual while a tool is open (a tool's target shows while it works).
- The Objects tree has a third column (logical 2) for the eye, moved to the front (`moveSection`), with
  `setTreePosition(0)` so the branch arrows stay by the names. Only top-level rows get one. The viewport event filter
  takes a press on that column (and its double-click) as show / hide, so the selection doesn't change.
- `setHidden` lets hidden shapes go from the selection; `showOnly`, `showAll`; View menu Hide Selected (Ctrl+H) and
  Show All (Ctrl+Shift+H); Hide / Show Only This / Show All on the tree's right-click menu.

## Lasso cut and lasso mask (slice 99, 0.107.0)

- `lasso::Loop`: points on a plane square to the view, and the view's direction (`along`, into the screen).
  `frameOf` (u, v across, w towards the viewer), `flat`, `simplified` (Ramer-Douglas-Peucker on the ring, at most
  200 points), `crossesItself`, `insideFlat` (even-odd), `distanceFlat`.
- `lasso::cutter`: the loop (simplified to a 200th of its size) as a sketch of lines, a midplane Pad long enough to
  pass right through the shape's bounds, placed with local Z = w. `lasso::cut`: Subtract (cut away inside),
  Intersect (keep inside), or Both (the target copied with `duplicateTree`, one of each, with its own cutter); one
  macro; refuses a loop that misses or would leave nothing, before anything changes.
- `MaskDab` can be a lasso (`loop`, `along`; centre and radius cover it). `mask::Field` keeps lassos out of its grid:
  `masked` lets a lasso decide when it comes later in the order than the last ball covering the point; `nearEdge`
  and `changesAcross` look at lassos too (a triangle near one if its box overlaps the lasso's, seen its way).
  `movedDab` moves a lasso's points and turns its direction; Rescale stretches them. Saved as
  {"loop", "along", "erase"} among a mask's dabs.
- Sculpt: `Brush::MaskLasso` (14), a whole-mesh stroke: its dabs the loop, `grab` the direction, `invert` to unmask;
  `Sculptor::maskLasso` sets the mask inside (and in each mirror image of the loop). File format 51.
- App: `LassoDraw` collects the rays of a left drag where they meet the plane through the shape's middle facing
  the view, shown by `Viewport::setLasso` (a dashed outline, filled once closed). Lasso Cut mode (`LassoPanel`), the
  mask panel's Lasso button, and the sculpt panel's Lasso mask button use it.

## Accessory makers (slice 100, 0.108.0)

- `AccessorySettings`: the kind, the scale (1 : n), the handle diameter as printed, and each kind's sizes (life size,
  divided by the scale; the belt's waist and the fits as printed). Never thinner than `accessory::kThinnest` (0.8).
- `accessory::make`: each kind is a signed distance (spheres, capsules, rounded boxes, flat outlines with a tapering
  thickness for blades and the spear's leaf, smooth unions), meshed by `meshkernel::levelSet` sampled finely
  enough for its thinnest part (at most about four million samples), then centred and set on the plate. The shield
  is bowed by unrolling a cylinder round an upright line behind it; the belt's band follows the waist's ellipse.
- `accessory::add`: a mesh body (`hinge::pieceBody`) as one undo step.
- App: `AccessoryPanel` (a page of sizes per kind, remembered under accessory/...; the handle shares
  ports/handle with the hands), a see-through preview, and "Your accessories": a second `library` folder
  (accessories/folder, Documents/Forge3D/Accessories) with Save Selected and the custom shapes' manage dialog.

## Proportions (slice 101, 0.109.0)

- `PosedFinish::proportions` (7 shares, 1 as made; `rig::Proportion`): saved in a posed step as "proportions" only
  when changed (file format 52).
- `rig` builds an affine map per bone from the figure as made to its proportions, down the bones from the hips: the
  chest stretched along the waist-to-neck line (torso) and across the shoulders (shoulder width) about the waist;
  the head, hands and feet scaled all round about the joint they hang from; arms and legs stretched along each bone;
  each carried to where its parent's map put its joint, so neighbours meet. `proportionedPoints` maps the
  skeleton's points.
- `Skin::posed`: with proportions, each rest point is moved by its bones' maps blended with the skinning weights
  (linear, so joints stay joined), its normals worked out again, then posed as before. `moves` poses the
  proportioned skeleton, so angles keep meaning what they did.
- App: Pose Figure's third stage (sliders with percent boxes, Ready proportions), and a Proportions button that
  opens it straight there (on the figure's pose step if it has one).

## Reshape box (slice 102, 0.110.0)

- `BooleanOp::Reshape` with `ReshapeFinish`: the box (min, max in the step's coordinates), its handle grid (2 to 4
  a side; X fastest) and each handle's move. A mesh-engine step (file format 53, operation "reshape").
- `reshape::moved`: a Bezier lattice (free-form deformation): a point's place in the box as (s, t, u), moved by
  the sum of the handles' moves weighted by Bernstein polynomials of degree count - 1 (a point where every handle
  moves the same way moves that way). `finer` makes the surface fine enough to bend (welded, edges no longer than
  a 60th of the box's diagonal); `reshaped` is both. Rescaling stretches the box and the moves.
- App: Reshape mode keeps the fine surface, so a drag only moves points; the handle nearest the ray is dragged on
  a plane facing the view through it (its mirror partner across the box's middle in X too, when on). The handles
  and grid lines are one see-through helper mesh.

## Print-in-place joints (slice 103, 0.111.0)

- `limbcut::InPlace` (on, clearance 0.2 to 1 mm) passed to `cutIntoParts`. `inPlaceBall`: fit = clearance, snap on
  with at least 15% grip (the opening narrower than the ball), no ridges or relief cuts, filament.
  `inPlaceHinge`: fit = clearance, not stiff (the tab's hole fit-wide all round), no clicks, a printed pin.
- Hinges: the pin is made a touch wider than the fork's arm hole (armHole + 0.05) and merged onto the fork as a
  step; the tab (single) or the link (double) is given that pin size, so its hole is the clearance wider. A double
  hinge's first pin goes to the near fork, its second to the far one; the link stays an extra piece. Swivels are
  already one piece each side (the peg on the limb, the lip in the bore's groove).
- The pieces stay where they were cut, joined only by the joints; a test checks no two of them overlap.
- App: Cut into Parts' "Print in place (filament)" with a Clearance (remembered under cutParts/...).

## Rough edges (slice 104, 0.112.0)

- `Document::uniqueName(base)` gives `base` itself while no body has that name, then "base 2", "base 3"... (the
  lowest free). Every new shape and step is named through it.
- Cut into Parts' joint line is worked out from `limbcut::inPlaceBall` / `inPlaceHinge` when Print in place is on,
  and the panel's in-place box and clearance send `changed` so it follows them.

## Figure styles (slice 105, 0.113.0)

- `Proportion` gains `LimbThickness` ("limbs") and `BodyWidth` ("body"); `kProportionCount` is 9.
  `proportionMaps` builds each bone's linear part as round·I + (along − round)·aaᵀ + (across − 1)·round·ssᵀ: the
  limbs thicker all round their bone, the chest and hips wider all round the line up through the waist (the
  shoulders' extra width on top, across).
- `PosedFinish::blocky` (0 to 1): after the proportions, each point's offset across each of its bones (in a frame
  with u to the front where it can be) is pushed out to the square round its circle (× length / larger of its two
  sideways parts), blended by the skin weights, then the normals again. `rig::shaped` is proportioned or blocky.
  Saved as "blocky" only when it isn't 0 (file format 54).
- `figurestyle::look(style, points, strength)`: each style's shares raised to the strength, rounded to whole
  percent, kept in range; a caricature multiplies them by the figure's own measured lengths against the figure
  guide's (from its skeleton's points), clamped to 0.5–2; Blocky sets blocky = strength.
- `figurestyle::separateHead`: plans the neck cut, moves it down to where the neck is narrowest (median ring
  radius, slice by slice down to 70% of the way to the shoulders' line), then in one macro Cut into Parts at the
  neck (`limbcut::Choice::shift`, new) and two steps: a rounded rod socket (spring + 2·fit wide, 1.5 spring deep)
  subtracted from the head, a post (spring − 2·wire − 0.1 wide, 1.2 spring tall) merged onto the neck.
- App: Pose Figure's 4. Style stage (style, strength, blocky, the bobblehead's spring, remembered under
  poseFigure/...); the Figure Style button opens Pose Figure on it (editing the tip if it's a Posed step). Apply
  with the head cut off is one undo step with the pose; the step is named for the style.

## Figure styles refined (slice 106, 0.114.0)

- Blocky (slice 105) removed: `PosedFinish::blocky`, `rig::shaped` and the squaring in `Skin::posed` are gone; a
  0.113.0 file's "blocky" is ignored.
- `Skin::posed`'s reshape: when the head's size changes, its weight is sharpened (smoothstep over 0.3–0.7) and
  faded out from the neck's ball to a sixth of the head's height below it (smoothstep), the other bones sharing
  what's left in their own proportions. The neck under a big head keeps its thickness.
- `figurestyle::look`: Vinyl and Caricature use half the strength as the power (100% is 0.113.0's 50%);
  `kMostStrength` 2.
- `figurestyle::neckCut(surface, points, raise, tilt)`: `limbcut::plan` at the neck with `Tilt::forward`, the
  narrowest ring below it, then `raise` along the cut's normal (the ring measured again there). `cutDisc` is the
  preview's disc. `separateHead` takes raise and tilt and passes the tilt and the shift to Cut into Parts.
- `figurestyle::separateHeadByMask`: `mask::split` (Flat) on the figure's joined-up plate triangles for the main
  cap's spot (point, which way the head is, room), then `splitByMask` (Both, Flat) and the same socket and post.
- App: the Style stage's "Where the head comes off" (remembered as poseFigure/headByMask), Cut higher by and Tip
  forward; the disc is drawn with the skeleton. Mask mode gains `head` (with the spring): `MaskPanel::startHead`,
  Apply calls separateHeadByMask.

## Brick figure (slice 107, 0.115.0)

- `brickfig::body(settings)`: the body's parts from signed distance fields (rounded boxes, capsules, flat-ended
  cylinders) meshed with `levelSet`, all sizes shares of the height T: legs (with feet and side plates up beside
  the hips, kept clear of them by the fit, a blind hole for the hip's peg), torso (narrowing 6% to the top, rounded
  shoulders; hips; the head's post; pegs out of the hips' sides and the shoulders), arms (shoulder to elbow to a
  round hand forward, a blind hole for the shoulder's peg, a grip hole down through the hand). One piece: one field,
  the parts' minimum, without holes or fit. Parts are made standing put together, the fit apart.
- `brickfig::make`: the head is the figure's solid beyond the neck's cut (`limbcut::plan` with the point moved to
  `figurestyle::neckCut`'s narrowest), turned so the cut faces down (Rodrigues), scaled so it's 30% of T × head
  size, set on the torso's top (70% of T) with a socket for the post (Parts only); every part added beside the
  figure as a mesh shape, one undo step.
- App: `BrickFigureDialog` (settings remembered under brickFigure/...); the skeleton is fitted to the figure as it
  stands (`rig::fit`).

## Brick figure reworked (slice 108, 0.116.0)

- `figurestyle::neckCut` finds the neck from the surface: the plane's outline (triangle edges crossing it, within
  60% of the head-to-waist span of the neck's line) sliced every span/160 from the top of the head down; the
  running widest until a slice is under 80% of it, then the narrowest (its outline's middle and median distance
  from it) until a slice is 1.4 times wider (the shoulders), at most 85% of the span. No narrowing: the skeleton's
  neck ball. `point` is the outline's middle (raise and tilt applied after).
- `brickfig` body: the torso's half width and depth taper linearly from waist to shoulders; legs: a box to the
  axle (hips' bottom less half the leg's depth, less the fit) and a cylinder along X round it; the hips' lug and
  axle stubs between the legs; arms: shoulder → elbow along the torso's slant, → wrist forward, a C-hand (vertical
  tube, the grip hole, a slot 0.75 × grip to the front). `Settings` gain raise, tilt and headForward.
- `brickfig::make`: the head's cut uses the neck cut's middle and normal, its reach 1.3× (all the head); the cut's
  middle goes on the post's middle; a collar (the socket's radius + a wall) when the neck is thinner.
- App: `BrickFigurePanel` (replacing the dialog) and Brick Figure mode: the figure see-through, the cut's disc.

## Brick figure preview and head mask (slice 109, 0.117.0)

- `brickfig::build(doc, figure, points, settings, preview)` makes every part where it will be on the plate (the
  head first); `make` adds them. With `preview` the body's surfaces are 3× coarser (about 0.35 s at 60 mm) and
  the head has no collar or socket; `brickfig::preview` joins them with display normals.
- `Settings::headMask` (plate coordinates): the head is `mask::split`'s masked piece (Flat) on the figure's
  joined-up plate triangles; its main cap's middle is the cut's middle, its normal (turned towards the head) the
  way up, its room the neck. A mask whose piece's middle isn't above 60% of the way from the waist to the neck
  is refused.
- App: Brick Figure mode keeps the head's mask and a preview mesh (a 300 ms timer after any change). Paint the
  Head sets Brick Figure aside (`m_brickPainting`), opens mask painting with `MaskMode::brickHead`; Use This Mask,
  or cancelling, resumes it (`resumeBrickFigure`).

## Forge3D Scenery groundwork (slice 110, 0.118.0)

- Two apps, one engine: `src/core` (the engine) and `src/view` (camera maths) as before; `src/shell` (new,
  `forge_shell`) holds the window pieces both apps use: `Viewport`, `ViewCube`, `Theme`, `Log`, `CrashHandler`
  (still in `forge::app`). `src/app` is Forge3D's window; `src/scenery` is Forge3D Scenery's
  (`SceneryWindow`), built as "Forge3D Scenery.exe" with its own BuildInfo (`SCENERY_VERSION`).
- `modelscale` (core): a scale 1:ratio, the usual named ones, parsing and formatting. Scenery remembers its scale
  in its own settings ("Forge3D"/"Forge3D Scenery"); the plate size and theme come from Forge3D's.
- `updates::newerRelease(json, current, tags, appName)`: only tags that are the prefix and then a digit
  (`v` for Forge3D, `scenery-v` for Scenery).
- CI packages dist/Scenery from Forge3D's package (the same DLLs, plugins and licenses) with its exe;
  installer/Scenery.iss (its own AppId); Scenery releases are tagged scenery-vX.Y.Z and not marked Latest.

## Building designer (slice 111, Forge3D 0.119.0, Scenery 0.2.0)

- `BuildingSpec` (core, BuildingSpec.h; real mm and a scale): kept on the walls' shape as `Body::building`; a roof
  made as its own shape has `Body::roofOf` (its walls' id). File format 55 writes them ("building", "roofOf");
  they're left out of a step's results key (the shape is its mesh).
- `building::make(spec, quick)` (Building.cpp) builds in model mm with Manifold: plain shells (inset by the mortar's
  recess) merged with the units composed together (bricks and blocks: full-thickness boxes along each wall's run,
  running bond, corners bonded by alternating which walls run through; stone lengths from a seeded random 0.6-1.4);
  logs: 12-32-sided prisms, the sides half a log higher, ends crossing 0.5 d past the corners, chinking shells;
  planks: a shell, bevelled planks along each outside face (convex prisms), corner boards. Openings: boxes
  subtracted (composed), then frames, a window's sill and bars (if printable), a door's leaf merged. Roofs: a slab;
  a gable prism (pentagon: eave thickness, ridge) along the longer side; a hip roof is the two gables
  intersected. Details under `smallest` are widened (mortar) or dropped (plain walls), with `notes`.
- `building::spotAt` (a ray against the four outside faces), `openingAt`, `keptIn`, `clashes`, `pickedOpening`,
  `openingMarker`. `add` / `update` (one undo step; `spec.offset` keeps the building where it was).
- Scenery: `BuildingPanel` (a scroll area in a right dock; wheel scrolls the panel, not the fields under it) and
  build mode in `SceneryWindow`: the edited shapes hidden, the preview drawn (quick at once; in full on a
  background thread 0.5 s later, dropped if the description changed since), clicks place or pick openings, drags
  move them.

## Rock designer (slice 112, Forge3D 0.120.0, Scenery 0.3.0)

- `RockSpec` (core, RockSpec.h; real mm and a scale): kept on the rock's shape as `Body::rock`; file format 56
  writes it ("rock"). `offset` is where the made mesh's middle was put, so `rock::update` makes it again where the
  shape is now, even after it's moved (in Forge3D too).
- `rock::make` (Rock.cpp) builds a signed field and meshes it with `meshkernel::levelSet`: an ellipsoid (boulder) or
  a rounded block cut by 9–14 random planes (crag, slab: flattened), roughened by hashed value noise (fbm), seeded
  by `seed`. A pile is up to 40 such rocks joined by a smooth minimum; each rock's field is skipped where a lower
  bound of it (its distance past its reach, scaled) can't change the result, which keeps big piles quick and
  seamless. Layers are grooves every `layerThickness`. The field is cut at the ground (`sunk` of the height) for
  a flat base; the mesh edge is max(smallest x 0.75, smallest half-size / 18, extent / 90), x2.5 when `quick`.
- `EditBodyCommand` now carries a body's design (`Document::setDesign`: building, roofOf, rock) and colour, so
  changing a building or rock updates its stored description (before, a building's stayed as first made).
- Scenery: `RockPanel` in a right dock, and a rock mode beside build mode (one at a time: `designing()`): a quick
  preview at once, the full one on a thread 500 ms after the last change (a generation counter drops stale ones).
  Change opens the picked shape's designer, whichever it is.

## Terrain designer (slice 113, Forge3D 0.121.0, Scenery 0.4.0)

- `TerrainSpec` (core, TerrainSpec.h): ground sizes in real mm and a scale; base thickness and bevel in model mm.
  Its craters, crags and paths are `TerrainFeature`s (real mm from the base's middle; a path runs to x2, y2;
  `scattered` ones are replaced by the next Scatter). Kept on the shape as `Body::terrain`; file format 57.
- `terrain::make` (Terrain.cpp): the ground's height is a 2D function (hills: value-noise fbm, stretched and
  lowered; roughness; faded to the base's height at the edge when `levelEdges`; craters a bowl and rim; paths
  levelled to their centre line and sunk, the banks smoothstepped), sampled on a grid at half the mesh's step
  and looked up between. Crags are rock fields (RockField.h, shared with the rock designer) smooth-unioned
  with it. The 3D field is meshed by `levelSet`; the base's rim is a separate exact loft (outline to inset
  outline) unioned on, so a round or bevelled edge stays clean, the ground tucked inside it below the base's
  top. `hitAt` marches a ray against the height function (the view's clicks); `pickedFeature`, `scatter`,
  `marker` (a see-through column) serve the panel.
- Scenery: `TerrainPanel` and a terrain mode beside build and rock modes, the same quick and full previews;
  clicks place (a path: two), drags move (a path: whole, or the end nearest).

## Tree designer (slice 114, Forge3D 0.122.0, Scenery 0.5.0)

- `TreeSpec` (core, TreeSpec.h; real mm and a scale): kept on the tree's shape as `Body::tree`; file format 58.
- `tree::make` (Tree.cpp) builds a skeleton of tapered segments and foliage clumps, then meshes them directly (no
  level set): each segment a frustum with a ball at its joint, each clump a noise-displaced icosphere (the noise
  is RockField.h's). Broadleaf and dead trees branch recursively (a Grower: wander, tropism, children along the
  branch, a da Vinci-like radius rule); conifers are a trunk with tiers of drooping branches and flattened
  clumps; palms a bent trunk with arching fronds of flattened leaf blobs. The skeleton is stretched (positions,
  not thicknesses) to the height and crown width asked for, and a broadleaf's crown drawn in from a box to an
  ellipsoid (a warp, so branches still meet their clumps). Branches are thickened to `thinnest` (2.5 x smallest,
  at least 0.8 mm). Roots flare from the foot below Z = 0; the union (`merged`) is trimmed at Z = 0. `quick` skips
  the union (overlapping parts, for the preview) and uses coarser spheres.
- More kinds (slice 120, file format 64): willow (arching branches, hanging bead strands), birch, cypress (a
  column of clumps), fruit (a broadleaf-like crown; fruit balls placed after `fit` on the clumps' outer lower
  sides, kept only where no other clump swallows them), bush (stems from the ground, no roots, a rounded crown),
  and alien in four `AlienStyle`s (pods, spiral discs, tendrils with beads, giant mushroom), built from the same
  segments and clumps.
- Scenery: `TreePanel` (sizes a new tree, or another kind, to fit the printer) and a tree mode beside the others.

## Building shapes (slice 115, Forge3D 0.123.0, Scenery 0.6.0)

- `BuildingSpec::shape` (Rectangle, L, T, U, Courtyard) with `wingDepth` and `wingWidth`; file format 59.
  `building::outlines` gives the footprint as rings (the outside counter-clockwise from the front-left corner, a
  courtyard's inside clockwise: the material always on the left), and its sides are the walls, numbered in that
  order (a rectangle's are as before: 0 front, 1 right, 2 back, 3 left). `wings` gives the rectangles each roof
  goes on; `kept` keeps the wings buildable and drops openings on walls a shape hasn't got.
- `make`: the plain shell is the footprint less the footprint set in by the wall's thickness (`offsetRing`), each
  split into rectangles (`rectsOf`, vertical slabs) and joined. Every wall knows whether its ends are outside
  (a left turn) or inside corners: bricks bond at outside corners and run to inside ones; logs cross past outside
  corners and meet at inside ones; planks run past outside corners, with corner boards there. A roof per wing,
  joined.
- `corners`, `movedCorner`, `cornerMarker`, `pickedCorner`: the footprint's draggable corners (outside: width
  and depth, about the middle; inside: the wings). Scenery shows them as posts and drags one on the plane at the
  height it was grabbed.

## Rough stone walls (slice 116, Forge3D 0.124.0, Scenery 0.7.0)

- `WallMaterial::RoughStone` and `Fieldstone` (file format 60). Their faces aren't laid unit by unit: each wall's
  face is a height field, `faceSkin` (a closed slab on a grid, from inside the wall out to the height), unioned
  over the shell set in by the mortar's recess. The height: below the mortar's level in the joints, a rounded
  dome with noise on each stone. Rough-hewn stones are found by course (random heights) and joint (random
  lengths); fieldstones are cells round jittered points (distance to the nearest two: the border). The grid is
  at least 0.75 x the smallest detail and 1/12 of a stone; joints are widened to 1.6 grid steps. Skins reach past
  outside corners by the relief, so corners close.

## Battlements and towers (slice 117, Forge3D 0.125.0, Scenery 0.8.0)

- `BuildingSpec::battlements` (+ `parapetHeight`, `merlonWidth`, `crenelWidth`) and `towers` (`BuildingTower`:
  round or square, x, y, size, height, top flat/battlements/roof); file format 61.
- Battlements: the walls' height (`wallsOf`) includes the parapet, so every material's pattern carries on up it;
  crenels are boxes cut through each wall's top (n merlons + crenels stretched to fit, merlons at the ends). The
  roof then starts at the old wall top, its wings inset by the wall's thickness, no overhang.
- Towers: a solid core to the walkway, a parapet ring above if battlemented, set in by the material's recess.
  Square towers' four faces join the walls in `laid`, so bricks, blocks and stone skins are laid on them like any
  wall (with their own height); round towers get blocks round them (tangent boxes per course). Crenels on round
  towers are radial boxes. Cone or pyramid roofs go with the roof; the building's roof is cut round the towers.
- `tower`, `snapTower` (corners within 0.75 x its size, else a wall's middle line within 0.6 x), `pickedTower`
  (a ray against the upright cylinder round it), `towerMarker`. Scenery places one by a click on a corner's
  post or a wall, and drags it on the plane at the grabbed height, snapping.
- Slice 118: towers are made after the walls, each from its own `BuildingSpec` (the building's, or
  `defaults(tower material, building)` for its unit sizes); `layingOf` gives a material's joints, recess and
  relief at the scale; `layCourses`, `roundCourses`, `stoneFace` and `roundSkin` (a ring-shaped height field,
  its stones meeting round the tower: fieldstone cells and rough joints repeat over the girth) lay them.
  File format 62 (a tower's "material", null for the building's).

## Import from LDraw (slice 190, Forge3D 0.197.0)

- `core/LDraw` (`ldraw::read`): the model's text (an MPD split at `0 FILE` into its files, the first the model) and
  the parts library, indexed by key (lower case, `/`): a folder walked once, or a zip read with miniz (complete.zip,
  LeoCAD's library.bin; a leading `ldraw/` dropped). `parts/` keys are parts (but `parts/s/`, subparts), `p/` keys
  primitives, `models/` and `LDConfig.ldr` too; official files win over `Unofficial/`. A file is looked up in the
  MPD, the library, then the model's folder; each is parsed once (types 1, 3, 4 and BFC metas; lines 2 and 5 are
  edges, skipped).
- The model is walked; a reference to a part (in `parts/`, or saying `!LDRAW_ORG Part`) starts a new mesh named by its
  title, coloured by its colour code (16: its parent's; LDConfig.ldr's `!COLOUR`s, else a built-in table; direct
  `0x2RRGGBB`); submodels are walked through. Transforms compose (`x y z a..i`); a face is reversed when its file's
  winding is CW xor the inversions so far (mirroring matrices, `INVERTNEXT`); each mesh is then made outward-facing by
  its signed volume. Points: LDU × 0.4 to mm, (x, y, z) → (x, z, −y) (LDraw's −Y up to +Z, its −Z front to −Y).
- `importMeshes` (Import): `importFile`'s adding, for meshes already read, as one step; the app's `LDrawImportDialog`
  (the library, found by `findLibrary` or chosen; Make; a LeoCAD OBJ's units and up, `fromLeoCadObj`).

## Mega-Style Figure (slice 189, Forge3D 0.196.0)

- `core/MegaFigure` (`megafig::build`, `make`): the body's shapes are distance fields (ellipsoids, rounded boxes and
  tapered rods, blended) meshed as level sets (cell 0.08 mm, then `simplified` to 0.004 mm); every joint is exact,
  turned solids (`lathe` about X, Y or Z) merged on or cut out. Sizes are at 50 mm, scaled by the height; the joints
  aren't. Left pieces are made and mirrored for the right.
- Pegs and holes (`PegSpec{d, collar, fromTip, length}`, `peg`, `holeFor`): a plain rod with one collar (a rib
  0.6 long, `fromTip` from its tip, bevelled when at the tip); its hole is the rod's size + the fit with a groove
  for the collar. Sizes measured off a real figure: arm connector pegs 2.1 (into the torso / forearm 4.5 long,
  collar 2.5 at 2.8; into the upper arm 3.2 long, collar 2.6 at 0), waist peg 3.1, collar 3.5 at 2.6.
- The connector (Mega's): a ball of R 2 cut flat 0.5 from its middle, the 3.2 peg out of the flat face and the 4.5
  one out of its edge at right angles. The shoulder's (turned so): edge peg in, into a grooved hole in the middle of
  a cup in the torso's shoulder (R 2.45, centred on the connector at `sx + 0.6`, so the collar lands in the torso
  beyond it), with a rim counterbore (R = arm peg + 1.25, 1.0 deep) that the upper arm's top turns in; face peg
  forward into the upper arm's round top, its dome at the back of the arm (pocket open to the back), and a slot in
  the arm's top for the edge peg as the arm swings out. The elbow's (z 28, so its 4.8 deep hole fits the upper arm):
  on the inside of the arm, edge peg up into the upper arm, face peg out through the lower arm. Each piece has a
  pocket (R 2.15) for the connector's ball.
- The knee: the thigh's inner half and the lower leg's outer half below and above it, each round (R 2.6) about the
  knee's line, 0.1 apart; the arm peg out of the lower leg's half inward through a grooved hole in the thigh's (the knees' pegs face each other on the inside). The legs are 8 mm apart
  (a foot on each of two studs).
- The T connector (measured): 14.3 long from the balls' bottom to the peg's tip, a 3.1 peg with its 3.5 collar 2.6
  below the tip (in a grooved hole in the torso), a flange the waist sits on, a stem down between the thighs, a
  2.65 bar across its foot with 4.18 balls at its ends, 11.16 across their outsides. The thighs'
  sockets open to the inside; their tops are round about the balls' line (R 3), and the waist is cut round that, so
  they swing under it. The neck: a 4.0 ball on a stalk up from the torso's shoulders, a 4.2 socket in the head.
- The hand: a C (the grip's radius + 1.1) about the grip across it, open underneath (0.8 of the grip, rounded), the
  back of the hand up to the wrist's peg, and three soft grooves round the curl on the outside fading over the back
  (meshed finer: 0.6 of the cell).
- The look (from a photo of a real figure): chest and back muscles, a belt over briefs in front and a seat behind,
  cuffs at the wrists.
- The app: `MegaFigureDialog` (build, height, joints from a table of `Settings` members in groups; Mega's Sizes), its values kept in the preferences
  (`megaFigure/...`); the pieces made together where there's room on the plate (`roomOnPlate`), one undo step.

## Less memory for big shapes (slice 188, Forge3D 0.195.0)

- `MeshSolidImpl` is either a Manifold, or (`meshkernel::compacted`) just shared-point triangles and their
  bounds, the Manifold made from them under a mutex the first time `unwrap` is needed (then kept with them).
  `triangles`, `bounds` (also moved: from the points), `triangleCount`, `volume` (signed tetrahedra),
  `displayMesh` and `isEmpty` answer from the triangles without making it. A Manifold is about 190 bytes a
  triangle (halfedges, double-precision points and normals, the collider); the triangles about 18.
- `Document::keptSmall(id, solid)`: a boolean body's solid, not already compact, with more than 250,000 triangles.
  Compacted when it's cached with no parent (`meshSolid`, `seedSolid`), and when it loses its parent
  (`removeBody` of the step above it, `rebuildParents`); a compact one that's had its Manifold made again is
  compacted afresh then, dropping it. Parts (with a parent) keep their Manifolds, so rebuilding the step above
  costs what it did.
- Measured (core, 2.76M-triangle mesh merged with a box): steady 1.77 GB → 1.34–1.44 GB; the app with it open on
  Xvfb (software GL) 2.21 → 1.88 GB. Left: the part's Manifold (~520 MB, needed to remake the step quickly) and the
  flat-shaded display mesh (~230 MB).

## Brick Figure: long hair clear of the arms (slice 187, Forge3D 0.194.0)

- With `hairBelow`, the arm's shape (`armField`, the left one) is sampled on a grid (T/100) for how far it reaches
  from the shoulder's line (y 0, `shoulderZ`) and how far out it goes; the room left in the hair round the arms is
  the cylinder along X it sweeps as it turns (`reach + 2·fit`, from the torso's side at the shoulder to
  `out + 2·fit`), mirrored for the right arm. (Slice 186's was `armR + 2·fit`, round the shoulder only.)

## Brick Figure: long hair on the brick head (slice 186, Forge3D 0.193.0)

- `Settings::hairBelow`: the hair field loses its cut at the head's foot; instead the room it leaves is also the
  torso (as `torsoRoom`, a box of its half width and depth at each height, plus the fit), the arms' tops (a
  cylinder along X round the shoulder, `armR + 2·fit`, from the torso's side out past the arm) and the plate.
- The hair's box is now from its reach in each direction with hair (not a cube round the middle); its cell is the
  head's, or coarser to keep to about 25 million points.

## Brick Figure: the hair as a piece (slice 185, Forge3D 0.192.0)

- `Settings::hairMask` (brick heads only; `check` refuses it with an own head). `brickHead` now returns the head
  and the hair; `assemble` puts the hair last, a part named "Hair" (in both builds: it's an accessory).
- `FaceMap` keeps its frame (origin, left, up, out), scale `k`, and level at the middle, so the brick head's middle
  can be found on the figure: `c`, from which the figure is turned as the head.
- `HairShape`: the painted surface's furthest reach from `c` on a 90 × 180 grid of directions (each painted
  triangle sampled finer than a cell). Tidied: the rings round the poles one value; gaps closed (8 passes, a cell
  with 4+ neighbours); a `there` grid (1/0, blurred twice) for the edge; the reach carried past the edge and blurred.
- Its scale: the larger of the face's `k` and the 85th percentile, over the directions with hair, of
  (the head's reach that way, its stud solid + fit + wall) / (the hair's reach); the reach then at least that
  (dilated and blurred, so never less). Wall `max(0.8, 0.8·sc)` mm.
- The field: `max(r − reach(d), (0.5 − there(d))·r·step·3, −(head − fit), 0.2·sc − z)`, the stud's room exact
  (a snug grip); meshed like the head.

## Brick Figure: the face as it is (slice 184, Forge3D 0.191.0)

- `faceMap`'s level is now a surface fitted (least squares) through the cells round the face's edge only:
  a + bx + cy, plus dx² on a round head (the face's curve across follows the head's), so its edge lies on the
  head and the rest stands up from there in proportion. The displacement is that times `faceDepth`, then (if
  `faceStandOut` > 0) what's above pressed in by `most · tanh(r / most)`, less `faceInset`; eased in at the
  edge. Across it's scaled up to a quarter more (`kx`) to reach the head's face width.
- `brickHead`, flat: the flat takes the face's hollows; what stands out is a slab in front of it (past the round
  if need be). The level set's box reaches as far as the face stands out.
- Settings: `faceDepth` (1), `faceInset` (0), `faceStandOut` (0: no limit); the panel's keys are new
  (faceDepth, faceSetIn, faceMostOut).

## Brick Figure: a standard brick head with the face (slice 183, Forge3D 0.190.0)

- `Settings::headStyle` (Own, BrickRound, BrickFlat), `faceMask` / `facePoints` (eye, eye, chin; plate),
  `faceInset`, `faceStandOut`. `build` takes `brickHead` for a brick style, else `ownHead` (what it did), then
  `assemble`s the body round it.
- `faceMap`: the face's frame (out of it `f`: the painted triangles' mean normal, or the eyes-and-chin plane
  turned to the surface's normal there; up; the figure's left), its region (the paint, or an oval from 0.6 over
  the eyes to 1.12 under them as far as the chin, 1.05 eye-gaps either side), its scale (painted: the head's face
  width; clicked: the eyes 36% of the head across). Its triangles that face out are drawn into a grid of heights
  (0.05 mm cells on the head, the frontmost kept). The level they're measured from: a quadratic fitted through
  them all plus a broad (σ 0.15 of the face's width) normalised blur of what's left, so only features count.
  Up from it is pressed into `faceStandOut` (`most · tanh(r / most)`), down into `faceInset`; eased to 0 over
  the outer tenth of the face.
- `brickHead`: one level set (0.05 mm; preview 0.12): the round body (R5.055, 9.74 tall, R1.75 edges) its radius
  plus the map at (angle × R, height); or flat 0.7 R out in front, the map added to that; the collar, the hollow
  stud, and (Parts) the post's socket with the fit. Put on the torso's top, centred on the post.
- Panel: Head list (its label on top), The face group (Choose the face by, Paint the Face... / Click Eyes and
  Chin, Set into the head, Stands out at most); the own head's groups hidden for a brick one. MainWindow: the
  mask flow paints the face (`m_brickPaintingFace`), `brickFaceClick` takes three points (labelled 1-3).

## Brick Figure: the toys' proportions; hips their own part (slice 182, Forge3D 0.189.0)

- `kStandardHeight` 41.83 (the toys' drawing: legs 13.96, hips 2.15, torso 12.77, collar 1.21, head 9.74, stud
  2.0); `sizesFor` takes every size as its drawing value / 41.83 × T. New `Sizes`: `legTopR` (R3.54; the axle
  is that far under the hips), `bandW/bandD`, `hipPost*` (half across flats 2.40, 4.75 tall, at x ±4.0, hole
  R1.40, taper 0.20, corners R0.50), `armHoleR` (R1.96; the arms' pegs are this less the fit, the clip's mouth
  this).
- `torsoField` is now the torso from the waist up: the head's post, the arms' holes and two sockets for the
  hips' posts (`hipPost` grown by the fit, up the post's height and the fit). `hipsField` is the band, the two
  posts (hollow) and, under it, the web (1.35 wide, `webHalf`), round about the axle with R3.54 less the fit,
  and the axle's stubs (R1.16) out by `pegL` past the web. `legField` cuts the legs' inner tops back round the
  web (by the fit) and its axle holes reach `webHalf + pegL + fit`.
- `body()`'s parts: Torso, the arms, the legs, then **Hips** (last, so the others keep their places). One piece:
  the band joined in (no posts).

## Brick Figure: the arms clip in (slice 181, Forge3D 0.188.0)

- After `body()` meshes the parts (Parts only), the clip's cut exactly with mesh booleans (the level set's
  ~T/220 cells are too coarse for 0.1-0.2 mm): `latheX` (a solid turned about a line along X from an (x, r)
  profile, 96 sides) and `boxSolid`. The torso loses the mouth (radius pegR + fit, exact) and, from the hole's
  end to 0.2 mm past the rim, radius mouth + 0.2. Each arm gains a rim at its tip (pegR up to mouth + 0.1 over
  0.3 mm, then 0.6 mm) and loses a slit 0.2 mm wide in Y from the tip to the torso's side. `check` wants the
  peg's depth in the torso to leave 0.5 mm of mouth past the wide part.

## Brick Figure: stud holes (slice 180, Forge3D 0.187.0)

- `brickfig::Settings::studHole` (mm; 0: none) → `Sizes::studR`. `legField` cuts a cylinder up into the foot
  (to 1.9 mm) and two in along +Y from the back at z = 4.2 and 12.2 mm (the upper one dropped if it doesn't fit
  under the hips, and kept 0.4 mm clear of the axle's socket), all at x = ±4 mm (the stud pitch) clamped to keep
  a 0.4 mm wall inside the leg. With them the back has no step above the heel. `check` wants the hole plus 0.8 mm
  within the leg's width and depth. Fixed size at any height (studs don't scale).

## Lighter and quicker (slice 179, Forge3D 0.186.0)

- Dragging a body that has a parent (a part inside a combined shape) sets `Drag::deferred`: each mouse move puts
  the new state in `Drag::pending` instead of the document. Moved or turned (the spec unchanged), it's drawn as
  `m_partGhost` (its own mesh at `parentWorld * placementTransform(pending)`, see-through orange,
  `kPartGhostItem`); resized, `m_dragRestTimer` (250 ms) previews it once the mouse rests. On release the
  pending state goes into the document (one rebuild) and the usual EditBodyCommand is recorded; cancelling
  puts back `before`.
- Viewport::upload: a mesh without a mask or paint gets no buffer for them (attributes 2 and 3 disabled, read
  as the constant 0, set before each draw: the constant isn't kept in the VAO). Sculpting's meshes (headroom)
  still have them; a partial update to a mesh without them uploads it again with headroom.
- remesh's `Nearest` is a tree of boxes (median splits, 8 triangles a leaf, nearest boxes first, pruned by the
  best distance yet) instead of a grid, which crawled where thousands of triangles fell in one cell.
- meshsteps `welded` keeps a mesh that's already closed by its own corners as it is: joining corners that only
  share a place (where the mesh engine keeps two parts that touch apart) made non-manifold edges there.
- CI: `ctest -j 4` (each test its own process; the tests' files have their own names).

## Make Solid; long hair solid (slice 178, Forge3D 0.185.0, file format 104)

- `solidify::solidified(surface, gap, closed, underneath)` (core/Solidify): on a grid 200 cells across the
  shape's longest side. The surface is welded and each open edge loop capped with a fan; the cells its
  triangles cross are the skin, grown by `gap/2` (0: not at all) to seal gaps. Outside is flood-filled from
  the grid's sides round that, then let back in over the seal to the skin. With `underneath`, an outside cell
  that meets the surface or the inside looking all 17 ways level and up (sweeps along each way: a cell hits if
  the next one on does) is inside too: a hollow bust's inside, never a cup the right way up.
- A solid given (`closed`) keeps its triangles: the filling is a level set of the distance to its triangles that
  face the outside (the first cell clear of the skin along the normal is outside), signed by the cells and,
  near the surface, by the nearest triangles' normals; filled from 0.3 cells in. Inner walls aren't counted,
  so it goes right through them. Merged with the solid; crumbs of filling on their own outside it are dropped.
  An open surface is made again from the same distance (all its triangles; near it, the side found by a probe
  a cell on from the nearest point).
- `BooleanOp::MakeSolid` with `MakeSolidFinish{gap, underneath}` (file format 104, "makeSolid"). `combineMeshes`
  takes its operand's solid if it is one, else its triangles as imported (`mesh()`), so an open scan works.
- `solidify::nearestTo(surface, chosen, depth, edge)`: the cells nearer a chosen part of the surface than the rest
  (spread out from the surface's sampled points, up to `depth`), as a rough solid. Brick Figure's long hair is
  the figure intersected with that round the mask's paint (depth two neck widths), replacing the curved mask
  split (the skin capped across its edge).

## Brick Figure: the toys' neck stud, collar and lug (slice 177, Forge3D 0.184.0)

- `brickfig::Settings::postDiameter` (mm; 0: in proportion, 4.9 mm at 41 mm). `sizesFor` sets `postR` from it;
  `check` wants 1 mm to 95% of the torso's top depth. The panel's **Head post diameter** offers 4.9 mm the
  first time (prefs `brickFigure/postDiameter`), so a print at any height fits the toys'.
- `Sizes::collarR/collarH` (6.52 and 1.21 mm at 41 mm, from the toys' head). `build` stands the head
  `collarH` over the torso's top (the head scaled to the height left over it) and merges a cylinder from the
  torso's top a little up into the head, of `max(collarR, socket + wall)`; if the head's own neck is thinner
  than the socket's wall, that one cylinder carries on up round the socket and closes over it (replacing the
  slice 160 collar that only Parts got). Preview and Parts both have it: it's part of the head.
- `torsoField`'s lug between the legs is a `cylinderX` of the legs' top radius (less the fit) about the axle,
  with a box up into the hips; the torso's mesh box goes down to its bottom.

## Brick Figure: busts, long hair, centring (slice 176, Forge3D 0.183.0)

- `headOf` (flat cut): `aboveCut` trims the figure by the neck's plane (`meshkernel::trimmed`) and keeps the
  piece whose cut face comes nearest the cut's middle, instead of `limbcut::apply` with the skeleton's head
  rods (which a bust's or a head's skeleton doesn't fit). The mask's "over the head" check uses the shape's
  own height (its upper 55%), not the skeleton.
- `Settings::longHair` with a `headMask`: the neck's cut as above, plus `mask::split(..., Curved)`'s masked
  piece merged on; `build` then subtracts `torsoRoom` (a frustum following the torso's sides, front and back,
  the fit round them, down to the plate) from every head.
- `placing(cut, s, head)` (the turn up and the scale) is shared by `build` and `sideToCentre`, which gives the
  `headSide` putting a clicked point at X = 0. The panel's third head-cut choice; MainWindow's
  `brickCentreClick` (the front view, a click on the figure's surface).

## Scenery polish (slice 175, Forge3D 0.182.0, Scenery 0.59.0)

- `lineStones`: `sloped` builds each kerb stone, dash and edging stone as a six-faced block whose top and
  bottom run from the line's level at its start (`levelAt`) to its level at its end.
- A date palm's leaf bases: `rows` from the trunk's length (about one per 0.7 trunk radii, 12–90), eight
  round, each a clump slanting 45 degrees one way or the other (alternating by row and place), so they cross.
- `SceneryWindow::setTreeMeshes`: with `twoShapes`, the preview's wood, foliage and fruit meshes from
  `makeParts`, drawn in `woodColour`, `foliageColour` and `fruitColour`.
- A new road's width: min(7 m, 0.65 × the piece's shorter side).
- `KitDialog`'s preferences use `QCoreApplication::applicationName()`, so each app keeps its own.

## Kit Layout in Scenery (slice 174, Forge3D 0.181.0, Scenery 0.58.0)

- `KitDialog` moved from `src/app` to `src/shell` (still `forge::app`), so both apps build it; its settings stay
  in Forge3D's preferences, shared.
- `kit::Settings::with` (part id → pieces): `plan` widens a part's box and gate points by its pieces'; `make`
  moves them by the part's offset in the same edit and adds them to the merged kit's operands. They are not
  numbered or renamed.
- `SceneryWindow::kitLayout`: the owners (top-level shapes not the `roofOf` piece of another on the plate) are
  the parts, each one's pieces in `with`; the picked shape's owner, or all of them.

## A tree's peg or base (slice 173, Forge3D 0.180.0, Scenery 0.57.0, file format 103)

- `TreeSpec::foot` (`TreeFoot` Flat, Peg, Base), `footSize`, `footHeight` (printed mm; 0 = auto). `footOf` gives
  the sizes made: a peg 0.7 of the trunk (2–6 mm) by 1.5 times that (at least 3 mm); a base the least gaming
  size (25/32/40/50/60) that takes a third of the crown or 2.6 trunks, 3 mm thick.
- `footMesh` (lathe-turned: a peg chamfered at its tip, reaching up into the trunk; a base bevelled at its top
  edge) and `lifted`: at the end of `makeParts` every part is raised by the peg's length or base's thickness
  and the foot is merged with the wood (appended in quick mode).
- `setOnTerrain` lowers a pegged tree by its peg's length, so the peg goes into the ground.

## Palms, eyestalks, fruit as its own shape (slice 172, Forge3D 0.179.0, Scenery 0.56.0, file format 102)

- `TreeSpec::palm` (`PalmStyle` Coconut, Date, Fan); `AlienStyle::Eyestalks`. `Tree` gains `fruit` clumps,
  stretched by `fit`, turned by the lean, counted in `reachUp`/`reachOut`. A fruit tree's fruit moved there from
  `leaves`; a coconut palm's nuts ring the trunk's top; a date palm's bunches are strands (wood) with dates round
  their lower half, its trunk's leaf bases knobs in `lumps`; a fan palm's leaves are flat clumps facing out along
  their stalks; an eyestalk's eye is a smooth clump (foliage), its pupil a flat clump on it (fruit).
- `Made::fruit`: the fruit less the wood; the foliage is then less the wood and the fruit, so the three shapes
  never overlap. `make` merges all three. `fruitColour`, `fruiting(s)` (has it fruit as made).
- `bodies()` adds "<name> fruit" with `twoShapes`; `update()` matches the old pieces to the new by sort (the
  fruit by its " fruit" name, else foliage), keeps their names and colours, adds or removes as needed.

## Scenery's ribbon scrolls (slice 171, Scenery 0.55.1)

- `SceneryWindow::buildRibbon` puts its row of buttons in a frameless `QScrollArea` (horizontal bar as needed,
  `QSizePolicy::Ignored` across, its height fixed to the row's plus a scroll bar), as Forge3D's `RibbonScroll`
  does. The row's minimum width no longer sets the window's, so a designer's dock opening on a narrow screen
  stays on it.

## Set on Terrain; level pads (slice 170, Forge3D 0.177.0, Scenery 0.55.0, file format 101)

- `TerrainFeatureKind::Pad`: `size` its width, `depth` its length, `angle` its turn. In `ground()` (after paths
  and roads) the ground within it is set to `padGround` (the mean of the ground at its middle, weighted twice,
  and corners), eased out over max(0.3·its shorter side, 1 m) by the distance from its rectangle.
- `terrain::seat(spec, points, angle, pad)`: with `pad`, the points' rectangle square to `angle` (300 mm more
  all round) becomes a pad, pads with their middles inside it removed, and `z` is `padLevel`; without, `z` is
  the lowest `heightAt` under the points (at most ~400 of them sampled).
- `SceneryWindow::setOnTerrain`: the shape and its pieces (as Turn takes them; a picked roof takes its
  building), their mesh points in the world; the terrain whose `designFrame` puts their middle `inside` it; the
  points into its frame; the turn as the owner's world turn less the terrain's; a pad for a building or fairy
  house (`terrain::update` in the same macro); each piece's placement raised or lowered by the difference.

## Roads; paths' own surfaces (slice 169, Forge3D 0.176.0, Scenery 0.54.0, file format 100)

- `TerrainFeatureKind::Road` (a line). `TerrainFeature` gains `surface` (a `GroundTexture`; None is a path's "as
  the ground" or a road's tarmac) and `edged` (a path's edging, a road's kerbs and pavements). `isPart` is now
  an explicit list (Crate..Pipe, Well).
- `textureAt` became `textureOf(s, texture, size, ...)` so a path or road can use any surface; `alongLine` gives
  a point in a line's frame (along, out to its left) so rows and ruts follow it; `surfaceSize` is a surface's
  piece size big enough to print.
- `ground()`: a road levels its width to `roadLevel` (the ground on its middle line, a weighted mean over ±its
  width along it), banks out over max(0.35w, 1.5 m). In the surface step a path's or road's own surface replaces
  the ground's inside its width (eased at its edge); with kerbs the pavement beyond `carriageway` + a part of
  `kerbWidth` stands `depth` up, flagstones on it, the step hidden under the kerb.
- `lineStones`: kerbs (900 mm stones with joints, tops flush with the pavement), tarmac's raised centre-line
  dashes, a path's edging stones (on the path's level, buried in a bank); clipped to the base's prism and above
  its underside; merged with the parts. `make` refines its step for paths' and roads' surfaces.

## Moats and wells (slice 168, Forge3D 0.175.0, Scenery 0.53.0, file format 99)

- `TerrainFeatureKind` gains Moat (a line: `isLine`, not `isPart`) and Well (a part: `isPart`, turned by its
  angle). In `ground()` a moat cuts a flat bed (the ground at its middle line less its depth, never through the
  base) with near-upright sides (0.5w to 0.52w), and shares the river's water: `waterTop` puts a moat's water
  0.65 of the way up from its bed to the lowest of its bank sampled along its line on the piece.
- `moatLining`: each side in its own frame (u along from its own end, v out to that side), in two-stone lengths:
  the rim found by `groundAt` just past the side, a backing slab into the bank, stones in courses (running bond,
  joints left between them; one course in quick mode) from the bed to the rim, and a coping slab over the water;
  then intersected with the base's prism (`outlinePoints`) so a moat running off the edge stops there. Merged
  with the parts.
- The well in `techPart`: a grooved ring (disc less its shaft to 0.2 of its height), a coping lip, two posts, an
  extruded gable roof, a winch drum (a disc turned across X) with a crank, a rope reaching into the drum and a
  lathe-turned bucket. `tallest` allows for its roof, `marker` uses it.

## Six- and eight-sided towers; chapels (slice 167, Forge3D 0.174.0, Scenery 0.52.0, file format 98)

- `TowerShape` gains Hexagonal and Octagonal. `sidesOf` (0 round, 4, 6, 8), `towerSide` (a side's length:
  size·tan(π/n)) and `towerRing` (corners at 2π(i−½)/n − π/2, r/cos(π/n) out, its first flat facing −Y — a
  square's as before) are public. Everything that was square-only now takes n sides: `towerSpot`, `spotAt` and
  `keptIn` (along runs over n sides), `TowerGeo::sides` with `ringOf`/`column` taking sides (0 round), the faces
  laid like walls (`squareFaces`, alongX by direction), shell holes, a hollow tower's `wallAt`, and Wall Panels'
  keep-out rings. A six- or eight-sided tower's roof is a plain spire (thatch and laid coverings stay round or
  square).
- `BuildingSpec::bellCote`: on a gable roof over a rectangle, a slab across the gable's top (its base into the
  roof), a gable cap, a pointed opening (`archOutline`) through it and a lathe-turned bell on a beam, made in a
  frame of its own and put on the front gable (or the left one when the ridge runs across), merged into the
  roof. `chapel(scale)`: the preset.

## Render, concrete blocks, shop fronts, loading doors (slice 166, Forge3D 0.173.0, Scenery 0.51.0, file format 97)

- `WallMaterial::Rendered`: the plain shells, then (not quick) a plinth band (450 mm, at most 15% of the height)
  and, with `BuildingSpec::quoins`, quoins at each convex corner: courses `unitHeight` high from the plinth up,
  `unitLength` and half of it in turn, the corner's two faces out of step so they interlock. `faceOut` is their
  proud. `WallMaterial::ConcreteBlock` is laid exactly as Brick (layCourses' stretcher bond, `layingOf`,
  towers' `laidUp`), at 440 x 215 x 100 mm.
- `OpeningKind::ShopFront` (from the floor; `keptIn` leaves 600 mm over it for its fascia): the hole, then
  pilasters and a fascia (with a raised sign panel and a cornice) as frames standing proud, a stall riser set
  back, a stall board as a sill, and the glazing (a surround, mullions about 900 mm apart, a transom at 3/4).
  `OpeningKind::LoadingDoor`: a door-like opening off the floor with a frame all round, two leaves with a
  split and three ledges each, and a hoist beam (1 m out) over it with a hanging block, if there's room
  under the wall's top (else a note).

## Curved walls, fences and hedges (slice 165, Forge3D 0.172.0, Scenery 0.50.0, file format 96)

- `BoundarySpec::curved`. `curvePoint` is a centripetal Catmull-Rom spline through the points (mirrored past an
  open line's ends, wrapped round a loop). `expand(s, most)` makes a straight-run spec along it: each run cut
  evenly by arc length into pieces of at most `most`, except that each opening (and a margin) gets one straight
  piece of its own and no sliver is left beside it; it returns which new points are the line's own (`corner`)
  and, per new run, its original run and where it starts (`runOf`), and moves the openings onto their pieces.
- `make` expands a curved spec (a fence: a post apart; a wall: at most 1.5 m, its pier spacing divided evenly;
  a palisade 1.5 m; a hedge 0.8 m) and calls `makeLine` with the corners. In walls, `pierAtPt` puts piers at the
  corners and their spacing along curves (stretches extend half the thickness into a joint with no pier),
  towers stand only at corners, `clearAt` keeps features clear of a tower or pier at either end, stairs go only
  in a run starting at a corner, and buttresses are spaced along the curve (`buttressDue` carried over).
- `runLength` (keptIn's limit, `length`) measures along the curve; `gateAt` on a curve finds the spot on a fine
  expansion (unclamped, `gateNear`) and maps it back to the line's run.

## Gates, gaps and more fences (slice 164, Forge3D 0.171.0, Scenery 0.49.0, file format 95)

- `BoundaryGate::style` (`GateStyle`: Gateway, Gap, Gate; Gateway by default, so older files are unchanged).
  `gateBlockWidth` for a gap or gate is the opening and a pier (walls with piers) or post (`postWidth(kind)`)
  each side; `keptIn` makes a fence's or hedge's gateway a gate and keeps a gate no higher than what it's in;
  `gateAt` works on every kind (a fence: a 1 m gate; a hedge: a gap).
- Walls: a gap or gate ends the stretches at the opening (at a pier's middle if it has piers), adds piers either
  side, and hangs `gatePanel` in a gate's.
- Fences: each run's infill (rails, boards, pickets, mesh, wire, weave, logs, bars) is collected and has a box
  over each opening subtracted (the strip under it kept); posts in an opening are dropped and one added either
  side; a gate's `gatePanel` (stiles, rails, a brace, and boards, pointed boards or spear-topped bars by kind)
  is hung in it. Hedges: the opening subtracted from the level set; a gate's posts and panel added.
- New kinds: Palisade (logs `postWidth` across, pointed by `pointed`, uneven by seed, rails behind; no separate
  posts), Ranch (`rails` boards on the posts' front face), IronRailings (bars `pitch` apart, spear points,
  stout capped posts), Hurdles (per post-gap panels with their own uprights, woven by the shared `weave`).

## Brick Figure's head sized across the face (slice 163, Forge3D 0.170.0)

- `firstHit(mesh, ray)` (Picking.h): where a ray first meets one mesh (Möller–Trumbore over every triangle).
- `brickfig::Settings::headWidthPoints` (plate coordinates, as the figure's surface) and `headWidth` (0: the
  toys' face, 10/41 of the height; `headWidthFor`): `build` takes the points through the same turn as the head
  (the cut's middle to the origin, its normal up) and scales by `headWidth·headSize` over their distance across
  (X and Y only, so clicks at slightly different heights don't count), instead of by the head's height.
- MainWindow's `BrickMode::widthPicking`/`widthPoints`: Pick Two Points turns the view to the front; presses hit
  the figure's surface (`brickWidthClick`, before the disc's grip), shown as viewport labels 1 and 2.

## Brick Figure at the toys' size; pegs on the arms (slice 162, Forge3D 0.169.0)

- `brickfig::kStandardHeight` (41 mm) is `Settings::height`'s default and what the panel offers the first time
  (and its Standard Size button). `sizesFor` takes the toys' drawing at 41 mm, scaled by T/41: hips 14 wide from
  15 to 17 up, torso 15→11 wide, 7.5→6.5 deep, its top at 30 (the head the remaining 11, `T - torsoTop`), legs
  7.5 deep, the post 5 across; the arms' line moves up with the torso; `handR` 0.062·T.
- `shoulderPegIn` (0.6 of the torso's half width at the shoulders): each arm's field adds its own peg from the
  shoulder's middle to that depth (less the fit); the torso's field (now given the fit) subtracts a blind hole on
  each side to that depth instead of carrying one peg through.

## Turning; turned shapes kept turned (slice 161, Forge3D 0.168.0, Scenery 0.48.0)

- `designFrame(body, offset)` (Transform.h): where a parametric shape's design origin is on the plate, turned as
  the body is (its placement transform with the spec's offset taken off). `placeIn(body, frame)`: a body made at
  the design's origin (as `add` makes it at 0, 0) put into that frame. Every Scenery `update` (building, rock,
  terrain, tree, fairy house, wall or fence) now makes its bodies at the origin and places them all, pieces
  included, with the old body's frame, instead of copying the walls' rotation onto the walls only.
- Scenery keeps `m_editTurn`, the turn of the shape being changed (identity for a new one), from
  `worldTransform(id) * T(-offset)`. The designers' previews are drawn with it after the design origin's move,
  and `intoDesign` turns the mouse's ray back about that origin before the click, press, drag and hover
  handlers, so all of them keep working in the design's own coordinates.
- `turnSelected(degrees)`: the picked shape and its pieces (as Move takes them) turned about the picked shape's
  middle (its bounds), each by `placementFromTransform(turn * placementTransform(...), pivot)`, in one "Turn"
  macro.

## Brick Figure: head sideways, the post's height (slice 160, Forge3D 0.167.0)

- `brickfig::Settings::headSide` (+X: right as you face the figure) moves the head as `headForward` does, in the
  same transform that sets it on the torso; the socket is cut afterwards, so it stays over the post.
- `Settings::postHeight` (5.8 mm) replaces the post's 5% of the height; `check` allows 0.5 mm to a fifth of the
  height. Both are remembered in the preferences (the post's height), or start at 0 (the head's offsets).

## Brick Figure on the plate; the head's cut dragged (slice 159, Forge3D 0.166.0)

- `roomOnPlate` (Layout.h): for boxes as they are now, offsets that stand each on plate 1 clear of every top-level
  shape (and of the boxes placed before it), `gap` apart, as near a wanted point as can be (a 1 mm grid search, or
  finer on a small plate); `together` moves them as one. A box with no room (or too tall) gets nothing.
- `brickfig::Settings::plate` (0: beside the figure, as before; MainWindow sets the printer's volume) and
  `brickfig::findRoom`: the parts together beside the figure if they fit, else apart; `Made::onPlate` and
  `Made::together` say which, for the status bar. The preview is placed the same way.
- `figurestyle::gripDisc`/`dragDisc`: picking the cut's disc (the ray's hit on its plane, or its nearest point to
  the middle laid on it when seen edge on). The tipping axis comes from the cut 2° more tipped; a pick in front
  of or behind it by more than 0.8 of the neck's radius tips (the tilt's change from the picked spot's movement
  along the normal: −lever·sin θ), else it slides (the raise follows that movement). The panels' spin boxes are
  set (`setCut`), so the previews follow as when typed. A bobblehead's disc is in the Pose Figure step's
  coordinates: the ray is taken into them first.

## Trees: bamboo, cactus, pine, crystal, coral; two shapes (slice 158, Forge3D 0.165.0, Scenery 0.47.0, file format 94)

- `TreeKind` gains Bamboo, Cactus and Pine and `AlienStyle` Crystal and Coral (appended, so older numbers keep
  their meaning). Their skeletons are built in Tree.cpp like the others: bamboo as canes with joint rings and
  flat sprays of leaves; a cactus as a fluted column (`Segment::ribs`: the frustum's radius is modulated by
  `1 + 0.09·cos(ribs·a)`) with elbowed arms and flowers as its clumps; a pine as a tall bare trunk with boughs
  carrying flattened clumps; a crystal tree as a rock (`Tree::lumps`, on the wood side) sprouting six-sided
  pointed prisms (`Tree::crystals`, on the foliage side); a coral as forking stems with knobs at their tips.
- `tree::makeParts` makes the wood (segments, balls, lumps) and the foliage (clumps, crystals) apart; the foliage
  has the wood subtracted so the two shapes don't overlap. `make` merges them, as before.
- `TreeSpec::twoShapes` (on for new trees via `defaults`): `add` makes the tree's body (its wood, carrying the
  spec) and a "<name> foliage" body linked to it with `roofOf`, as a building's roof is; `update` edits both,
  adds or removes the foliage when two shapes is turned on or off, and keeps each one's colour unless the
  kind changes. `woodColour`/`foliageColour` give their colours.
- Scenery: picking the foliage opens its tree; while a tree is edited its foliage is hidden with it.

## Ruined towers; walls' and fences' ruins (slice 157, Forge3D 0.164.0, Scenery 0.46.0, file format 93)

- `Ruin.cpp` (namespace `building`, declared in `Building.h`): `brokenDown(walls, wallTop, ruin, unit, course,
  seed, towers)` is the slice-156 height field, measured from the walls' own top, with a medium noise cell
  too; inside a `RuinTower`'s footprint its height is a tilted plane (toward a hashed low side, 0.15–1 of the
  tower's depth of break) plus a rim-only jag stepped by half a unit round its girth (`loopNoise`), so a tower
  breaks across rather than fanning. `rubbleHeaps(spots, reach, …)` (mounds no wider than `reach`, smooth wavy
  edges, blocks ≤ reach/4), `blastBall`, `standingOnly`.
- Buildings: shell holes pick walls or towers by run length; rough and fieldstone get scattered pockets.
- `BoundarySpec::ruin/missing/shellHoles/rubble`: a wall's runs and towers are made with `missing` and their
  share of `shellHoles` (by length); the merged boundary (not a hedge) is then `brokenDown` (its towers from the
  corner points), rubble heaped along it either side, and `standingOnly`. Coping is left off when broken down.
- Test: "Ruined towers break across; ruined walls and fences".

## Ruins (slice 156, Forge3D 0.163.0, Scenery 0.45.0, file format 92)

- `BuildingSpec::ruin` (% broken down), `missing` (%), `shellHoles`, `rubble`; `building::ruined(s)`.
- Missing bricks: `layCourses` and `roundCourses` ask `missingHere(z, tallest)` (a hash of a running count and
  the seed; chance 0.35·missing·(0.25 + 0.75·z/top)) and leave the unit out, a pocket (0.4·T deep) going into
  `holes`.
- Shell holes: rough turned balls (radius 350–800 mm, rough by hash) centred out of a wall's face or (half)
  in its middle (right through), added to `holes`; remembered as `blasts` for rubble.
- Broken tops: after the fittings and towers, the walls are intersected with a height field over their bounds:
  value noise (a big and a small cell), quantized along by half a unit and up by a course, the drop up to
  0.85·ruin of the top, never under 0.12 of it. No roof, no tower cones (a note).
- Rubble: low lumpy turned mounds against random walls (outside and in) and under each blast, unit-sized boxes
  tumbled on them (`Transform`); clipped to z ≥ 0. Then any piece of the walls not on the ground is dropped.
- Test: "Ruins: broken tops, missing bricks, shell holes, rubble".

## Lean-to, sawtooth and dome roofs (slice 155, Forge3D 0.162.0, Scenery 0.44.0, file format 91)

- `RoofKind` gains `LeanTo`, `Sawtooth`, `Dome` (saved by name). In `make`'s wing loop: a lean-to is one
  prism (plain) or `cover::field` with `cover::surface` (any covering, thatch's own surface too) falling to −Y;
  a sawtooth is `sawTeeth(s, depth)` (≈ 4.5 m) convex tooth prisms (or one field, the surface repeating per
  tooth), each upright face glazed: a recess box cut into it and bars added (`shapeCuts`/`shapeBits`, joined
  to the dormers' recesses and bits); a dome sits on a flat slab over the biggest wing (others flat), R inside
  its walls, rise R·tan(pitch), `cover::dome` (a turned quarter ellipse, the covering's relief along its
  normal) and `cover::finial`. A drawn outline's dome sits at `innermostRadius`; its lean-to or sawtooth is
  hipped, with a note. `roofTopOf` counts each one's height.
- `cover::surface`, `cover::grid`, `cover::field`: any slope's top in any covering, and a height-field roof
  over a rectangle.
- The panel sets a pitch to suit when the kind changes (20°, 25°, 45°), and shows Covering for every sloped kind.
- Test: "Lean-to, sawtooth and dome roofs".

## Roof coverings: tiles, slates, corrugated metal (slice 154, Forge3D 0.161.0, Scenery 0.43.0, file format 90)

- `RoofCovering` gains `Tiles`, `Slates`, `Metal` (after `Thatch`; saved by name). `forge::cover`
  (`RoofCover.h/.cpp`, beside `Thatch`): `relief(c, s, along, …)` is the covering's height above a smooth slope,
  s up from the eave in plan: tiles and slates step at each course's foot (lift·(1 − f)) and dip into joints
  staggered half a piece every other course (slates vary per piece by hash); metal is a cosine wave across
  plus a lap bump at each sheet's foot. `cell` is its grid.
- `cover::roof` is a height field like `thatch::roof` (gable: one slope pair; hip: the lower of both), slab `e`
  at the eave, a rounded capping along the ridge; `cover::cone` a turned profile for towers. A drawn outline uses
  `outline::styledRoof` with `e + d·t + relief`. Framed gables' verge cut and dormers work on it as on the plain
  prism (dormers are buried a little deeper).
- Test: "Roof coverings: tiles, slates, corrugated metal".

## Dormers, porches, framed gables (slice 153, Forge3D 0.160.0, Scenery 0.42.0, file format 89)

- `OpeningKind::Dormer` (last in the enum) rides the openings' list, placing and editing: `width`/`height` are
  its window's, `bottom` how far back its front stands. Wall cutting, timber jambs and `pickedOpening` skip it;
  `clashes` checks dormers only against dormers; `keptIn` has its own clamps.
- `dormerPlan(s, o)` (before `openingMarker`): the top storey's face of its wall; the wing side (via
  `roofWing`, the jettied wing rectangle shared with `make`) on that face's plane that slopes (gable: the sides
  along the ridge; hip: all four), and its distance to the ridge. The roof's top at u in from the wall is
  `top + e + (u + overhang)·tan(pitch)`; sill, head, eaves, ridge follow; too tall (ridge past the roof's) or
  not under a slope gives `why` (a note in `make`). In `make` the dormer's box and gable prism (`solidPrism`:
  winding fixed either way) join the roof; its window is a recess cut after, then bars, sill (and timbers).
- `BuildingOpening::porch` (doors): hood (a lean-to slab and two bracket triangles) or gabled (posts, plates,
  tie beam, a gable prism back to the wall, pitch ≤ 35° and kept under the eaves or a jetty's floor, ≥ 15°),
  added with the fittings.
- Framed gables (timbered, gable roofs): `framedGables(wg, ridgeX)` makes, for each end of a wing over an outside
  wall of the top storey, a gable plate (thickness T, up to the roof slab's underside) and its timbers
  (`gableWalls`, merged into the walls and cut out of the roof), and returns the verge cut (under the slab,
  past the wall).
- Test: "Framed gables, dormers and porches".

## Timber framing, jettied storeys (slice 152, Forge3D 0.159.0, Scenery 0.41.0, file format 88)

- `WallMaterial::Timbered` (last in the enum: combo indexes and file names stay as they were). `BuildingSpec`
  gains `timberPattern`, `timberSpacing`, `jetty`, `jettySides`; storeys use the existing `storey`
  (`building::storeys(s)`: round(height / storey) for timbered, else 1). `unitHeight` is the timber's width.
- `building::jettied(s)`: timbered, jetty > 0, 2+ storeys, not battlements, playset or solid. Then
  `ringsAt(s, n)` moves the outside ring's jettied sides (`jettyWalls`: by their way out) out n jetties with
  `offsetEach` (per-side offsets, corners where the moved sides meet; sides stay along X/Y, so `regionOf`
  still works). `shells()` builds each storey's shell from its rings plus a floor under each jetty (the storey's
  outer region less the inside of the storey below). `jettyAt(s, wall, z)` is how far a wall's face is out at a
  height: openings (cutting, markers) and `spotAt` (twice, settling on the storey) use it. `wallsOf(s, rings)`
  gives a storey's own faces; an opening's `along` stays measured from the ground storey's wall start (moved
  onto a storey's face by the starts' difference along it).
- The timbers (`case WallMaterial::Timbered` in `make`): per storey and wall, boxes `tp` proud (plates, posts
  evened at `timberSpacing`, middle rail, close studs, braces/crosses as strips trimmed to their panel); jambs,
  head and sill round each opening there, posts and diagonals kept clear of them; a plinth; under a jetty a
  bressumer on the floor's face and joists from the storey below's face. Merged with the walls (one piece).
- The roof: a drawn outline's eaves from `ringsAt(top storey)`; wings' rectangles grown on their sides that
  lie on a jettied wall's line (`jettiedWing`). `panelProblem` refuses jettied buildings.
- `building::timberHouse(scale)`: the New Timber House preset (ribbon).
- Test: "Timber framing: storeys, jetties, the roof and openings with them; saved".

## Hoarding corners; faceted laid shells (slice 151, Forge3D 0.158.0, Scenery 0.40.0)

- `CastleTrim.cpp`: `ringSwept(edges, profile)` sweeps a (w out, z up) profile right round a closed ring, each
  corner's point out along the mitre `(outPrev + out) / (1 + outPrev·out)` so every side stays w from its own
  face; a torus-like closed tube. Closed rings (buildings, towers) build the machicolation ledge and the
  hoarding's floor, front, roof and roof plate this way; open runs (a curtain wall between towers) keep per-edge
  boxes, plus end walls. Posts (one per beam spot, from the walk to the roof's underside at `-back`) carry the
  lean-to roof's high edge.
- `meshkernel::faceted(solid, length)`: `RefineToLength`, then every triangle its own `faceID`. Manifold
  retriangulates each input face as one polygon after a boolean; a laid wall's recessed shell face became one
  polygon with thousands of brick-shaped holes and, with square towers at the corners, its triangulation failed
  and overlapped (covering slits). `Building.cpp` facets the recessed shells (and laid towers' cores) under
  Brick and Stone courses, at `max(25, 12 · unit length)` mm.
- Test: "Hoardings meet at their corners and their roof is carried; slits stay open" (test_scenery_fit.cpp).

## Keeps, machicolations, hoardings (slice 150, Forge3D 0.157.0, Scenery 0.39.0, file format 87)

- `castle::` (CastleTrim.h): `Edge` (a, b, out), `ringEdges` (anticlockwise: out to the right), `Sizes`.
  `machicolations`: per edge a ledge (out p, height ≈ 0.9p) under the walk, carried p past a closed ring's
  corners; three-step corbels every `spacing` round the edges (`spots`); slots (0.2–0.78 p out) up into its
  floor between them. `hoardings`: per edge a floor, a planked front (grooves every 0.18p) up past the parapet,
  a lean-to roof swept over it (profile from p + over out to −0.5p in, rising), beams under the floor.
- `BuildingSpec::gallery` / `BoundarySpec::gallery` (`Gallery`): `building::make` adds them round `outlines`
  (with battlements, not solid blocks) at the walk, and round each battlemented tower's ring; a curtain wall
  along each run's outside face between its ends' clearance and gate blocks; its towers via the tower spec.
  Sizes: machicolations 450 mm out, 1100 apart; hoardings 1100 out, 1500 apart (real).
- `building::keep(scale)`: 12 m square, 13 m, 1.2 m stone walls, flat roof, battlements, four square 3.6 m
  turrets 3 m higher, slits at three heights on each wall (not over the door), a round-arched door, machicolated.

## Curtain walls (slice 149, Forge3D 0.156.0, Scenery 0.38.0, file format 86)

- `BoundarySpec`: `outsideLeft`, `towers` (+ `towerShape`, `towerSize` (0: `towerAcross` = max(3 × thickness, 3 m)),
  `towerRise`, `towerTop`), `stairs`, `buttresses` (+ `buttressSpacing`).
- In `boundary::make`'s wall: piers skip the points when there are towers. Each point gets a solid building core
  (half the tower's size, half the wall's height) with one `BuildingTower` at its middle (height = wall +
  rise), made by `building::make` and turned with its run; its pieces (a roof...) pass on.
- Stairs: per run, `n = ⌈H / rise⌉` boxes (rise 180 real mm, tread 1.3 × rise) from past the tower or pier
  along the inner face (the side away from `out`), each to the flight's end; skipped where there's no room or a
  gate's block. Buttresses: three boxes (depths d, ⅔d, ⅓d to 0.45, 0.72, 0.9 H) on the outer face, spaced about
  each run's middle, clear of ends and gates.

## Tech tiles (slice 148, Forge3D 0.155.0, Scenery 0.37.0, file format 85)

- `GroundTexture` gains DeckPlates, TreadPlate, Grating (`isTech`): heightfields in `textureAt` (plates with seams
  `techGroove` = max(2 × smallest, 0.025 × size) wide and corner rivets; lozenges alternating ±45°; slots 3:1
  between bars). With a tech surface the mesh edge goes down to 0.8 × the groove.
- `TerrainFeatureKind` gains Crate, Vent, Hatch, Console, Pylon, Pipe (`isPart`; Pipe `isLine`), and
  `TerrainFeature::angle`. `techPart` makes each as a solid about its foot (boxes, discs, a console's slope cut by
  a turned box, a pipe as a disc turned onto its side on box supports), turned and stood on `groundAt` − 0.3 mm;
  `make` merges them after the ground. `tallest` allows for them.
- `terrain::techTile(scale)`: 152.4 mm square, flat, level edges, deck plates four across. Scenery's New Tech
  Tile starts the terrain designer with it (named "Tech Tile"; Scatter set to tech parts only); terrain bodies
  with a tech surface are grey.

## Rivers, trenches, shell holes (slice 147, Forge3D 0.154.0, Scenery 0.36.0, file format 84)

- `TerrainFeatureKind` gains River, Trench (lines, `isLine`) and ShellHole. In `groundNoPaths`, a shell hole is
  `D·(1 − (r/R)²)^0.6` deep with a rim `0.35·D·(0.7 + 0.9·rag)` at `R(1 + 0.15·rag)` (rag: fbm round its angle).
  In `ground`, after paths: a river lowers toward a rounded bed (`gn(centre) − D` + `0.35·D·(d/½w)²`) over
  `½w..1.1w`; a trench toward `gn(centre) − D` over `½w..0.62w`, its parapet `0.3·D` round `0.95w` added after.
  After the texture, rivers' water: within `0.8w`, `max(h, top + 0.12 ripple)`, `top` = the lowest of the ground at
  its ends and middle − `0.4·D` (`waterTop`); for resin instead a dam (`top + 0.5`) within 1.2 mm of the outline.
- The floor under holes is now `max(min(0.4·base, 2), 2·smallest)` (was `0.4·base`), so thick bases dig deep.

## Printed sizes; bases that join (slice 146, Forge3D 0.153.0, Scenery 0.35.0)

- `joinSpots` walks `outlinePoints(s, 0)` (a rectangle's or hexagon's corners, anticlockwise): per side,
  ⌊length / spacing⌋ joins (at least 1) about its middle, its way out (uy, −ux). `check` allows joins on
  rectangles and hexagons with plain edges, needing the piece ≥ 2 × the slot's (or hole's) reach + 1 mm across
  and each side long enough for one.
- The terrain panel's Printed width and depth (model mm) set the real-world width and depth (× scale); they
  follow them back in `showFields`.

## Bases and ground surfaces (slice 145, Forge3D 0.152.0, Scenery 0.34.0, file format 83)

- `TerrainBase::Hexagon`: points at (±a, 0), flats at ±b; `outline` is the max of |y| − b and the slanted
  sides' distance; `outlinePoints` moves each side in by the inset.
- `TerrainSpec::texture` (`GroundTexture`), `textureSize` (real mm), `magnetUnder`. `textureAt` (model mm, added
  in `ground` after paths; faded over 1.5 mm at the edge on joined tiles) from hashed Worley cells: grass two
  sizes of cubed tufts; gravel domed pebbles; cobbles `sqrt((F2 − F1)/0.35)`; flagstones staggered rows with
  grooves and a little tilt; mud lumps, sine ruts and puddles. With a texture the mesh edge is down to a fifth
  of its size (no finer than the max of 0.6 × smallest and the base's size / 320), and pieces under 1% of the
  biggest are dropped. `check` refuses a texture under 3 × smallest on the model.
- `terrain::baseFor(scale, shape, across, deep)` (model mm): bevelled, flat, 15% rough, grassed. Scenery's New
  Base starts the terrain designer with it (named "Base"); the panel's Figure base size presets (shape, model mm).

## Terrain tiles that join (slice 144, Forge3D 0.151.0, Scenery 0.33.0, file format 82)

- `TerrainSpec::join` (None, Clips, Magnets), `joinSpacing`, `magnetDiameter`/`magnetDepth` (model mm). `check`
  needs a rectangle, plain edge, level edges, a base ≥ slot depth + 1 mm.
- `terrain::joinSpots`: per edge, n = ⌊length / spacing⌋ (at least 1) joins `spacing` apart about its middle,
  with the edge's way out: equal edges (and whole multiples of the spacing) line up either way round.
- `make`: after the ground and rim, subtracts a dog-bone (two r 3 mm ends 4.5 mm either side of the join, a 3 mm
  neck, 2 mm deep from Z = −1) centred on the edge, or a magnet hole (+0.1 mm radius, +0.2 mm deep) its radius
  + 1.5 mm in from the edge, turned to the edge.
- `terrain::clips(n)`: whole dog-bones 0.15 mm smaller all round, 0.25 mm shallower than the slot, in rows.
  Scenery's terrain panel has Tile size (inch squares × scale), Join, Join every, the magnets' size and Make
  Clips (a "Tile clips" shape beside the plate).

## Wall panels (slice 143, Forge3D 0.150.0, Scenery 0.32.0)

- `building::panels(spec, walls)` (BuildingPanels.h): for each outline side (`outlines`, × 1/scale: the outside
  face), a plan region between the corners' mitre lines — outside corner to where the two walls' insides meet
  (`v − T·(n1 + n2)/(1 + n1·n2)`) — carried on out 3 mm (or 500 real mm) past the outside face and 0.3 mm past
  the inside, extruded over the walls' height, less the towers' ground (+0.5 mm). The walls ∩ region, if any, is
  the panel; turned so its way out is +Z (along → X, up → Y: a turn, not a mirror) and dropped to Z = 0. The
  rest (walls less all the regions), less pieces under 1 mm³, is "inside".
- `layFlat(stack, doc, id)`: the walls' solid (`meshSolid`, + the spec's offset), replaced by the panels (side by
  side) and the rest (where it was), as plain mesh bodies in its colour. Scenery's `wallPanels` does it in a macro
  and lays out the panels, the rest and `ownPieces` (roof...) on the plates.
- `panelProblem`: logs (their ends cross the mitre) and curved (bulged) drawn walls are refused.

## Split to Fit hints (slice 142, Forge3D 0.149.0, Scenery 0.31.0)

- `FitHints` (PrintSplit.h): per axis, stretches (plate mm) a cut shouldn't cross, and `even`.
  `planFitCuts(..., hints)`: with `even`, a cut's cost is only its distance from the even spacing (and no
  leaning); otherwise a cut whose span along its axis overlaps a stretch costs 1000× its area per stretch, so it
  crosses one only when nothing else fits. Candidates include just outside each stretch (±0.5 mm) and half way
  between any two, besides the 14 even samples.
- `sceneryFitHints(doc, id)` (SceneryFit.h): a building's or fairy house's openings by their `openingMarker`
  boxes (model mm, less the spec's `offset`, through `worldTransform`), a wall's gates by their block
  (`gateBlockWidth` × thickness × `gateBlockHeight`, its run's points real mm × 1/scale), each grown 1.5 mm, on
  all three axes; terrain `even`. Scenery's `planFit` passes them.

## Split to Fit in Scenery (slice 141, Forge3D 0.148.0, Scenery 0.30.0)

- `FitPanel` moved from `src/app` to `src/shell` (shared); `setNotes(help, planesInView)` for each app's words.
  The plane's square and arrow meshes and `planeFrame` moved out of `MainWindow.cpp` into `shell/PlaneMarks`.
- `SceneryWindow::FitMode`: the target, its box, the `FitPlan`, the picked and dragged cut. Planned with
  `planFitCuts`, checked with `fitProblems`, made with `splitAlong` (then `layOut`, favouring the cuts'
  directions), all in one macro — as Forge3D's. The printer volume is the viewport's plate; the `KeyOptions` are
  read from Forge3D's settings (`split/*`), as the plate is.
- `ownPieces(id)`: top-level shapes whose `roofOf` is the shape or one of those (roof, lid, moss, ivy). Each is
  split with the same cuts after the shape (`splitAlong` skips a cut that misses it); their problems are listed
  too (bar "misses"/"cross inside", which don't matter for them). Picking one splits its owner.
- Dragging a plane: the press ray-casts the cuts' squares (as `planeFrame` draws them); the drag finds the point
  on the line along the plane's normal nearest the ray and moves the cut's position by that over the normal's
  part along the cut's axis (more when it leans). `designing()` includes Split to Fit, so nothing else can be
  started or picked meanwhile.
- Plates 2, 3... are drawn (`setPlateCount`) while something lies wholly on them, as in Forge3D.
- A roof whose house was split (its `roofOf` no longer top-level) can't be Changed.

## Doors on curved houses (slice 140, Forge3D 0.147.0, Scenery 0.29.0)

- A set-in door's face (`P`, at the face's nearest point over it) can be inside the hollow part of the way up
  (a pumpkin's: the nearest point is at its foot, where the body curves in). A jamb carries the wall in round it:
  the frame's outline grown by a frame's width (from a frame's width below the door), less the reveal, from
  `P - leaf` out, kept within `bodies.at(0)` — the recess's flat sides, joined to the shell and to the frame
  (`P - leaf .. P + proud`) all round. Not less the inside: it's meant to cross the hollow.
- `meshkernel::pieces` (Manifold's `Decompose`); a fairy house with openings drops pieces of no volume left
  by the cuts.
- The fairy panel's kinds carry their `FairyKind` as item data; the snail isn't offered.
- A set-in door's reveal and way in are cut only to just past the face's farthest point (`hi + 2·proud + 1`),
  not to `far`: cutting on through the house took out a window beside the door (the log's), leaving its frame
  floating. The log's default window moved from -60° to -35°. The joined-door test now keeps every default
  opening and covers all the kinds with doors.

## Flat fairy doors (slice 139, Forge3D 0.146.0, Scenery 0.28.0)

- `FairyOpening::proud` (doors). `faceDepths` casts rays in along the door's way (a grid over its frame's
  outline) at the house's outer face (`bodies.at(0)` as a mesh, made once per house when a door needs it): the
  nearest and farthest the face comes over it.
- Set in: the door's face `P` at the nearest less an inset; the frame's outline cut away from `P - leaf` out (a
  flat reveal), the opening through behind; the door a flat slab `P - leaf .. P`, grooved, with its knob, and a
  flat frame ring `P - leaf .. P + proud`, added after the cuts.
- Proud: `P` at the farthest plus `proud`; the frame's outline filled from inside the wall to the door's back
  (less the inside), the opening cut through it to there; the same slab and frame.
- Hill and snail doors keep their stones (gaps cut in the flat frame). Windows still follow the wall.
- The boot's default door faces +X (its leg's side).
- **File format 81**: a door's `"proud"`.

## Drawn cottages (slice 138, Forge3D 0.145.0, Scenery 0.27.0)

- **Roofs over any plan, made robust** (`Outline.cpp`, `carved`): the block is a hair inside the plan; each
  reach is pushed out back along its own sides (so neighbours' sides still meet); and the result is kept under
  the faces of *wider* reaches (each side's region a little past its bisectors, below its face plus a hair). That
  never removes anything true (a point's own face is among them) and removes the slivers and zero-width needles
  that could stand where three reaches meet. The block reaches as high as the plan is across (a face past an
  inside corner can rise higher than the biggest circle inside).
- `outline::styledRoof(plan, z0, ceiling, cell, h)`: the same with any surface `h(side, d, along, half)`; each
  side's part a height field over its reach. Used for thatch (`thatch::surface`, `thatch::cell`) on drawn
  buildings, and for a drawn cottage's swoop and wavy roofs (`cottageStyle`, taken out of `cottageRoofPart`).
- `meshkernel::triangulated` (Manifold's `Triangulate`) fills a drawn cottage's wall rings' foot and top (a fan
  from its middle can't, if it doesn't see all of itself); `meshkernel::simplified`; `planPrism` extrudes.
- **Cottages**: `FairyPlan::Drawn`, `FairyHouseSpec::outline`; `fairy::withOutline`, `withPlan`,
  `wallThickness`, `title(FairyPlan)`. `planOf` gives its polygon, `planCentre` its innermost point; posts at its
  own convex corners; turret at the front-left-most; chimney where a line out from the middle meets a wall.
- **Scenery**: `FairyMode` draws and reshapes like `BuildMode` (`fairyPlateSpot`, `updateFairyDraft`,
  `updateFairyPosts`, `finishFairyDrawing`, `setFairyOutline`); handles from `outline::posts`/`pickedPost`, the
  nearer of a post and a bend handle taken.
- **File format 80**: a cottage's `"plan": "drawn"` and `"outline"`.

## Drawn outlines (slice 137, Forge3D 0.144.0, Scenery 0.26.0)

- **Outline** (`forge/core/Outline.h`, `OutlinePoint.h`): corners with a `bulge` per wall (its sagitta over its
  half-length; `tan(θ/4)` of the arc's sweep). `polygon()` turns it into straight walls, a curved one into
  `kArcWalls` (fixed, so walls keep their numbers while a bend is dragged). `anticlockwise`, `crosses`,
  `problem` (self-crossing, a wall shorter than the thickness, the inner face folding), `simplified`
  (Douglas–Peucker on a closed freehand path), `snapped` (grid, square with the last wall, lined up with the
  first corner), `withCorner` (on an arc, two arcs of the same circle), `withoutCorner`, `inradius`.
- **Hipped roof over any plan** (`outline::hipRoof`): each face rises from its side; a point's height is the
  lowest of the faces whose *reach* holds it (the wedge between the bisectors at its side's ends — at an inside
  corner the bisector is the valley). Built by CSG: a block, less for each side the part of its reach above its
  face. Reaches are widened a hair and pushed out past their wall so no slivers are left where they meet.
- `meshkernel::extruded(outlines, z0, z1)`: Manifold's `Extrude` (any simple polygon, holes).
- **Buildings**: `BuildingShape::Drawn`, `BuildingSpec::outline` (width and depth kept to its box by `kept`).
  `outlines()` gives its polygon, so walls, openings, spots, playsets and towers work unchanged. What assumed
  square corners now doesn't: `regionOf` extrudes rings that aren't axis-aligned; `Wall` carries its neighbours'
  ways out (`mitred` cuts on the true bisector) and how far a skin must reach past a sharp corner; bonding
  alternates relative to the first wall; laid bricks are cut back to the wall shell. `withOutline` keeps doors on
  the nearest wall; `movedCorner`, `bent`, `bendMarker`, `pickedBend`, `outlineWall` for reshaping.
- **Scenery**: `BuildMode::drawing`, its draft (shown as a line on the plate), `plateSpot`, `drawClicked`,
  `finishDrawing`; freehand on press/drag/release; a double-click on a wall puts a corner in; Delete takes the
  picked corner out. While drawing, the building is faint and its posts hidden.
- **File format 79**: a building's `"shape": "drawn"` and `"outline"` (`[x, y, bulge]` each).

## More fairy houses (slice 136, Forge3D 0.143.0, Scenery 0.25.0)

- **Kinds** `FairyKind::Teapot`, `Boot`, `Pumpkin`, `Acorn` (FairyHouse.cpp). The round ones are lathes
  (`teapotR`, `acornR`, `pumpkinR` give a radius at a height; `pumpkinMesh` adds ribs). A boot is a leg (a lathe,
  `bootLeg`) and a foot (`footOf`: superellipse rings lofted with `lathe::rings` from heel to a rounded toe, flat
  under, a welt round the sole). `Bodies::at/inside` grow a case each, so doors, windows, frames and openings
  work on them as on the rest.
- `wallTop` is where the walls stop (a pumpkin's cut, else H); `topInner` the inside radius there, which every
  lid's lip is set from (`ri = topInner − lipGap`).
- **Fittings**: a teapot's spout and handle are `tube`s (a radius along a path, carried frames). A boot's laces
  are strips crossing up the front, kept to a skin just proud of the leg (`at(proud) − at(−0.4)`), with eyelets.
- **Lids** `Leaves` (`thatch::leafCone`, rows of pointed leaves with a midrib on a cone), `PotLid`,
  `PumpkinTop` (the full pumpkin trimmed above the cut, plus a stalk), `AcornCap` (a scaled cup over the top).
- **Chimney** (`chimneyAt`): stacked stones or a pipe with a hat, `FairyHouseSpec::chimneyStyle`. Any kind but a
  snail may have one; the lid (and its lip) are cut round it by a column `chimneyClear` wide.
- **Ivy** (`ivyOn`): vines found on the walls by level rays cast in toward the middle (triangles binned by
  height), climbing from the ground, wandering, now and then a sprig; three-lobed leaves either side, lying on
  the wall. Doors and windows kept clear by angle and height. Their union less the house is the "ivy" piece
  (colour `fairy::ivyColour`).
- **File format 78**: the new kind and roof strings; a fairy's top-level "chimney" (its style; for a non-cottage
  its presence means on) and "ivy" (its cover).

## Lids with lips (slice 135, Forge3D 0.142.0, Scenery 0.24.0)

- `FairyRoof::Flat` (a stump's lid: a rounded disc as wide as its top, rings engraved); a stump's `None` is open.
  File format 77: "flat"; a stump's `None` saved as "open"; a stump's "none" read as Flat (its old flat top).
- Stumps and toadstools are hollow to the top (their insides reach `H + 1`).
- A separate roof gets a lip: a ring `lipGap` (0.3) in from the walls' inside, `lipThick` (≥ 1.2) thick, `lipDepth`
  (≥ 3, 4 % of H) deep, under the walls' top: a cylinder less a smaller one round; a cottage's its plan offset in
  (and cut round the chimney). It's part of the roof (and the moss is made from that).

## Moss its own piece (slice 134, Forge3D 0.141.0, Scenery 0.23.0)

- `mossOn(roof, ...)`: the mossed roof less the roof: a piece "moss" (`fairy::mossColour`), after "roof" (or alone,
  the roof joined to the house). Pieces are matched by role on update, as before.
- Scenery's Move: a picked piece named "… roof" takes the "… moss" of the same house with it.

## Moss on roofs (slice 133, Forge3D 0.140.0, Scenery 0.22.0)

- `FairyHouseSpec::moss`, `mossCover` (%); file format 76 saves "moss": cover. `FairyRoof::Moss` stays in the
  enum, but isn't offered: it's read (file, panel, `make`) as Swoop with moss over at least 70 %.
- `mossed(roof, cover, ...)`: vertex normals from the roof's triangles; of the vertices facing up (n.z ≥ 0.2), a
  smooth field (ten plane waves at random slants, two sizes) picks the patches, its threshold the (100 − cover)
  percentile so they cover about `cover` % of them; each is pushed out along its normal by a thickness rising
  from the patch's edge, plus rough tufts (waves and a little per-vertex jitter). The mesh's topology doesn't
  change. Applied to the roof piece (cottage, stump, toadstool) before it's a piece or joined.
- A round cottage's foot is split as finely as its finish needs (it had been one point per 96th of a turn).

## Storybook cottages (slice 132, Forge3D 0.139.0, Scenery 0.21.0)

- `FairyKind::Cottage`, with `FairyPlan` (Rect, L, Round), `FairyWalls` (Fieldstone, Stucco, Brick), `depth`,
  `overhang`, `posts`, `chimney`, `turret`, `steps`, `shutters`; roofs `Swoop`, `Wavy`, `Moss` (and Thatch).
  File format 75 saves them under "fairy" / "cottage".
- Walls: `lathe::rings` rings up a closed mesh from points round the plan's foot, each pushed out along its way
  out (mitred at corners) by a `Finish` (fieldstone: Worley cells' F2 − F1, joints where it's small; brick:
  courses and staggered joints; stucco: low waves), plus each wall's bulge and lean. The grid is as fine as the
  finish needs, up to ~200k cells.
- `Bodies::at(d)` for a cottage is the plain plan prism, offset (out past the finish when d > 0): frames, door
  leaves, bars, shutters and window boxes are cut to those, as for the other kinds.
- Openings: `placeOf` finds where a ray from the middle at the opening's angle leaves the plan and that wall's
  way out; `along` runs an outline out from there, so openings face out of the wall.
- Roofs: per rectangle of the plan (an L's wing its own, its ridge across), `cottageRoofPart` (a height field:
  swoop's eaves thick and curling, `u^1.5` to the ridge, ends hipped by the same profile; wavy's barrel tiles and
  sagging ridge; moss a squarish mound) or `thatch::roof`; round plans a cone or dome. A mossy mound droops over
  the walls' tops and is cut clear of the walls and what stands out of them; all roofs are cut round the chimney
  and turret.

## Fairy houses and thatch (slice 131, Forge3D 0.138.0, Scenery 0.20.0)

- `FairyHouseSpec` (FairyHouseSpec.h; `Body::fairy`), `fairy::` (FairyHouse.h): kinds Stump, Toadstool, Snail,
  Log, Hill; `FairyOpening` {door, shape (Round, Arched, Crooked), angle round the house (degrees from +X),
  bottom, width, height, bars}. File format 74 saves it as "fairy".
- Geometry without booleans where it can (src/core/src/LatheMesh.h): `lathe::turned` (rings of radius and height
  chosen per angle, closed by fans) gives bark, roots, straw, spots and grass as the surface is made;
  `lathe::heightField` a solid under a height field. A log is turned along Z and laid along X; a snail's shell is
  a spiral tube (growing 3 times a turn) in quarter-turn pieces, each closed, merged.
- `Bodies::at(d)`: the house's body grown by d (cached); the inside is its own simpler shape over the floor.
  An opening's hole is its outline run out radially from the house's middle at its angle; its frame that outline
  grown, cut to the body grown by `proud`, less the inside; a door's leaf and a window's bars the outline cut to
  the shell between two inward growths. A hill's and snail's frames are cut into stones by radial slots.
- Clicks: `spotAt` intersects the ray with the (quick) mesh: the angle and height of the hit. `pickedOpening`,
  `openingMarker` for picking and showing.
- Thatch (Thatch.h): `thatch::cone` (a turned profile: eave nose, slope, top knot; courses as a sawtooth along
  the slope, straw as ridges round it), `shingleCone` (scalloped rows), `roof` (a height field: gable along X or
  Y, hip as their min; rounded eave and ridge, courses, straw). `BuildingSpec::roofCovering` (Plain, Thatch)
  uses `roof` for gable and hip roofs and `cone` for towers' Roof tops.

## Floors at the foot; playset fixes (slice 130, Forge3D 0.137.0, Scenery 0.19.0)

- `BuildingSpec::floor`, `floorMaterial` (`FloorMaterial`: Planks, Stone, RoughStone, Fieldstone, Brick, Smooth);
  file format 73 saves "floor" as the material's name when there is one.
- `floorRegion(z0, z1, gap)`: the inside rings offset by T + gap, plus boxes out to where a playset's open walls
  were. The foot's floor is that from 0 to the floor thickness (gap −0.05, into the walls), its joints (`courses`
  of rows and butt joints; fieldstone a jittered grid's edges) engraved, merged into the walls near the end.
- The open walls' cut (`awayCut`) is now taken from the walls' own parts and units before the towers are
  merged, so a tower's skin or courses stay where the wall met it; it's cut again late (towers' columns left)
  for fittings added since. A playset tower's back-half cut spares only the walls still there.
- Playset floors: the main floor is cut by each tower's column and the band straight in front of it
  (y ≤ the tower's centre). The floor in front of a tower (band ∩ floor, y ≤ cy − R − gap) is a piece
  "floorN-fillM", with top-half lips either side over the floor, whose edges are rebated (top half off) under
  them. It goes in by sliding −X (or +X) past the tower and then −Y; left out, with a note, if there's no room.

## Windows' fittings, see-through, placing on playsets (slice 129, Forge3D 0.136.0, Scenery 0.18.0)

- `BuildingOpening::fit` (`WindowFit::FrameAndBars`, `FrameOnly`, `Opening`); file format 72 saves "fit" when
  it's not the first. `Opening` makes no frame, sill or bars; its stones' line is the hole's own top.
- `building::openWall(s, wall)`: a playset's outer wall facing +Y. `make` skips openings on one (they're kept in
  the spec); `spotAt` passes through them, and on a playset also meets a wall's inside face (T in from its
  outside) for a ray going outward; a hollow playset tower's back half (y > its centre) isn't met.
- Scenery's View combo sets the viewport's `Look` (Solid, SeeThrough), saved as "scenery/look".

## Playsets and moving (slice 128, Forge3D 0.135.0, Scenery 0.17.0)

- `BuildingSpec::playset`, `storey`; `BuildingTower::playset` (hollow towers only). File format 71.
- Building: the outer ring's walls whose outside faces +Y are cut away after everything else (a `wallBox` from the
  inside face out past the face's detail, between the corners kept), leaving the towers' columns. Ledges (two
  stepped `wallBox`es) run along every other wall's inside face under each storey's floor; they're merged before
  the openings are cut. Floors ("floorN") are the inside rings offset by T + 0.3, out to where the back walls
  were, less each tower's column and everything in front of it (the floor slides in along −Y past it).
- Tower: the back half (y > its centre) is cut from the walls, but not where the building's walls run; its cone
  is `trimmed` the same way. Hatches sit at ±45° either side of the front; floors are halves on stepped ring
  ledges, and ladders stop under the hatch above. A spiral becomes a switchback: a flight a storey of 8–16 steps
  over the front half, alternately left to right and right to left; floors then stand on legs in its well.
- Scenery: a picked shape gets a Move gizmo (arrows); dragging one previews `setPlacement` on it and its pieces
  (bodies whose `roofOf` is it), and on release records one "Move" macro of `SetPlacementCommand`s. A click in the
  view picks a shape.

## Hollow towers (slice 127, Forge3D 0.134.0, Scenery 0.16.0)

- `BuildingTower`: `hollow`, `floors` (`TowerFloors::Open`, `DropIn`), `stairs` (`TowerStairs::Spiral`,
  `Ladders`, `Hatches`), `storey` (real mm). File format 70.
- A hollow tower's cavity (radius R − wall, from the foot slab up through the top) is cut after the tower is
  joined to the walls, so where it overlaps the building it opens into it. Its openings cut right through, and
  slits keep their inside embrasures (skipped only for a solid tower).
- Levels (DropIn only): each storey from the slab while below walk − storey/2, then the walkway.
- Spiral: 16 steps a turn, each the intersection of a wedge from the middle and the band round the inside wall
  (so round and square towers alike), merged into the walls. Drop-in floors with a spiral are the stair's well
  (radius Ri − sw − 0.3).
- Hatches alternate sides by level (toward the building, then away), so each floor's ladder stands clear of its
  own hatch and goes up through the next. The first ladder is part of the walls; the rest belong to the floor
  they stand on.
- Floors are pieces "towerN-floorM", each on three legs reaching to the level below. Floors can't hang on
  ledges: a ledge would stop every floor above it going down past. A hollow tower's cone is piece
  "towerN-roof".

## Fixes (Scenery 0.15.1)

- `meshkernel::together` only joins solids that don't overlap. Cut lists that can overlap (`holes`, `lateHoles`,
  a solid wall's crenel notches cut from both faces) are now `merged`.
- A separate portcullis's slot runs 1 m past the wall's top. `lateHoles` are cut from the roof too, and
  `Made::cuts` hands them to callers that add more on top (a wall gate block's coping).
- Snap pegs: each socket is the round hole plus a slot (up, out) open at the knuckle's top, 2·pr − 0.3 wide
  just above the hole and widening to 2·pr + 0.5 at its mouth.

## Gateways in walls (slice 126, Forge3D 0.133.0, Scenery 0.15.0)

- `BoundarySpec::gates`: `BoundaryGate` {segment, along (real mm from the run's start), leftSide, gate (a
  `BuildingOpening`)}. File format 69 saves each as its opening's fields plus "segment", "at" and "leftSide".
  `openingToJson` / `openingFromJson` are now shared by buildings and walls.
- `make` splits each run into stretches between its gates' blocks (each stretch overlapping into the blocks). Each
  gate is a solid `BuildingSpec` block, `gateBlockWidth` (gate + 2 × max(thickness, 600)) by 1.2 × thickness by
  `gateBlockHeight` (the wall, or the gate + max(600, ¼ width)). It has its gateway (passage through) on the side
  whose face looks to the line's right (−Y) or left, turned into place like the stretches. Piers skip gate
  blocks. The blocks' `Made::pieces` are collected by role into `make`'s `pieces`.
- `gateAt`: the run whose middle line (half way up) the ray passes nearest, within 1.5 × thickness. `pickedGate`:
  a gate whose block that spot is in. `keptIn` keeps the gate within its run.
- `add` / `update` link pieces by `roofOf` and match them by role, as buildings do. Scenery: a Gateways group in
  the wall panel (labels on top of its combos); placing and picking in the boundary click handler; pieces shown
  in the preview and hidden while being changed.

## Drawbridges (slice 125, Forge3D 0.132.0, Scenery 0.14.0)

- A gateway's `drawbridge`, `hinge` and `chains` (file format 68). The bridge is the gateway's height plus an
  overlap long and its width plus that overlap each side, with plank grooves.
- Fixed: a `wallBox` lying out from the face (down) or standing on it (up), into the jambs, merged into the walls.
- Separate (`Made::pieces` "drawbridge"): the slab is 2·rk thick (rk the knuckle's radius) with its knuckle `rod`
  along the hinge line, at `ax` = rk + 0.3 mm out from the face. Raised, it swings clear of the wall. The wall's
  knuckles are rods on brackets beyond each end. Filament and printed pin: one hole right through (2.1 or 2.8 mm),
  cut from the walls after the fittings (`lateHoles`); a printed pin is its own piece ("pin"). Snap pegs: 1.2 mm
  pegs on the bridge into 1.35 mm sockets. Towers in the strip along the wall's foot narrow the bridge to clear
  them (never narrower than the gateway).
- Chains: holes are a vertical hole in each far corner of the bridge, and square holes through the wall above the
  gateway. Modelled: `chain()` links (stadium rings, a quarter turn each) from the wall to the bridge's corners.

## Gateways (slice 124, Forge3D 0.131.0, Scenery 0.13.0)

- `OpeningKind::Gateway` (`fromFloor`, like a door): a hole of its arch's shape, no frame or leaf, voussoirs by
  default. `passage`: from the opening's middle, the nearest wall face looking back at it (more than 1.5 walls
  away, the ray within its length) gives D; a vault of the arch grown by the wall's thickness runs from −D + T/2
  to −T/2 (trimmed at the roof's level), and the hole goes through to −D.
- `Portcullis`: a grid of spiked vertical bars and cross bars at 0.35 of the wall in. Fixed: intersected with the
  opening grown by a lip into the jambs and arch (raised: lifted until about a quarter shows), merged into the
  walls. Separate: a slot (lip + 0.25 mm clearance) cut up through the wall's top after the fittings
  (`lateHoles`); the grid, with a top rail, becomes `Made::pieces` ("portcullis").
- `Made::pieces` become bodies named "<name> <role>", linked by `roofOf` like the roof. `update` matches old pieces
  to new by the role (the name's last word), changes those, adds new ones and removes the rest.
- `gatehouse()` builds the preset spec. Scenery shows pieces in the preview and hides a building's pieces while
  it's being changed.

## Stone corners (Scenery 0.12.1)

- Rough-hewn stone and fieldstone faces (`faceSkin` height fields) run past an outside corner by `1.5·relief +
  recess`, then `mitred` trims each to its side of the corner's diagonal. `quoined` wraps the face's height
  function: within a quoin's length of a corner, courses of the unit height with long and short stones by turns
  (the parity flipped between a face's start and end, so the next face's alternates). The stones are domed only
  at their joints, so both faces have the same profile on the mitre. Roughness fades in away from the arris.
- `cornerUnderTower`: no `cornerMarker` and no `pickedCorner` for a corner a tower stands over.

## Openings on towers (slice 122, Forge3D 0.130.0, Scenery 0.12.0)

- No new list: `BuildingOpening::wall` from `kTowerWall` (1000) up means tower (wall − 1000), and `along` is
  round its outside in real mm (a round tower: from due east, anticlockwise; a square one: its four sides in turn,
  from the front). File format 66 saves `"tower"` in place of `"wall"`. `withoutTower` drops a tower's openings
  and renumbers the rest; `kept` and `check` accept tower walls. `placeName` names either ("front wall", "tower 2").
- `towerSpot` gives the opening a local `Face`: a square tower's side, or a round tower's tangent plane (`c` 0).
  `spotAt` meets rays with towers too (a cylinder, or the four sides). `keptIn` wraps a round tower's place
  and keeps a square one's within its side. `clashes` and `pickedOpening` measure the shorter way round.
- In `make` a tower opening uses the shared opening code with: the wall's depth = the tower's `wall` (a recess:
  towers are solid), no slit embrasure, its stones trimmed at the tower's top. On a round tower the face is the
  chord plane behind the frame's edges (`ext` = its sag). Frames, sills and stones are built out past the curve,
  then intersected with columns of the tower's radius plus each part's reach, so they wrap the curve. The
  stones reach back by their own larger sag.
- Scenery: an opening on a tower is picked and dragged before the tower itself.

## Arches and slits (slice 121, Forge3D 0.129.0, Scenery 0.11.0)

- `BuildingOpening` gains `ArchShape arch` (flat, round, pointed, segmental) and `voussoirs`; `OpeningKind` gains
  `ArrowSlit` and `CrossSlit`. File format 65. `archRise` is the arch's rise for the width (round w/2, pointed
  w·√3/2, segmental w/6), at most 3/4 of the height (the arch squashed to fit).
- In `make`, an opening is a `faceShape` (a convex outline on a wall's face, along x up, pushed through it):
  `archOutline` is its rectangle up to the springing plus `archTop`. The frame is the outline grown by the frame's
  width less the opening; a door's leaf is the outline. A slit: the narrow outline through the outer 40% of the
  wall (a cross slit's bar too) and a wider embrasure (at least 3x) through the rest.
- `voussoirs`: the arch's line (the frame's outside) resampled evenly, normals outwards, cut into an odd number
  of wedge quads (inner edge a chord pushed out by its sag; ends drawn in by the joint); the keystone deeper and
  prouder; over a flat top the outer ends splay (a jack arch). Merged and trimmed to the walls' top.
- Scenery: Add Slit; the opening's Kind, Top and Arch stones in the panel. `kPlaceTower` moved to 100, clear of
  the opening kinds.

## Walls and fences (slice 119, Forge3D 0.127.0, Scenery 0.9.0)

- `BoundarySpec` (core, BoundarySpec.h): its kind, its line's points (real mm from its own origin) and whether it
  loops, height; a wall's material, units, piers, coping, battlements; a fence's post spacing, rails or strands
  and base strip. Kept as `Body::boundary`; file format 63.
- `boundary::make` (Boundary.cpp). A wall: each straight run is a building wall made `solid` (a new internal
  `BuildingSpec` flag: the footprint filled, faced on every side, the wall's thickness half its depth), so every
  material, mortar and battlements come from the building code; turned and set along the run. Piers (solid
  square buildings, a little taller, capped) at the corners, ends and along; without piers the runs reach half a
  thickness into each other at corners. Coping: a slab along the top. A fence: posts at the corners and between
  (no more than the spacing apart), then per run pickets (pointed prisms on two rails), rails, wattle rods (tubes
  swept in and out round the stakes, alternate rods opposite), a chain-link mesh (two sets of slanting strips cut
  to the panel), or barbed strands with crossed barbs; an optional base strip. Thin parts thickened to
  `thinnest` (2.5 x smallest, 0.8 mm at least). The union's trimmed at Z = 0; `quick` doesn't join.
- Hedge (slice 120): a level set of the distance to the line as a rounded box (width, height), with fbm noise on
  it, light when clipped and heavier when wild; `boundary::colour` gives a kind's colour to the made body and
  the preview alike.
- Scenery: `BoundaryPanel` and a boundary mode: with Adding Points down, clicks on the plate (`onPlate`) put
  points; otherwise a click picks a point's post (`pickedPoint`), a drag moves it, Delete removes it.
