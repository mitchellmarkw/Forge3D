# Forge3D roadmap

The full product spec lives in the project doc "3D Design Software — Product Spec &
Architecture Plan". This file tracks delivery.

## Phase 1: Build (replaces 3D Builder)

Gate to Phase 2: a new user prints a customised part within 10 minutes.

| Slice | Content | Status |
| --- | --- | --- |
| 1 | Project skeleton, Windows CI, OpenGL viewport, box with orbit / pan / zoom | Done (0.1.0) |
| 2 | Document model, command stack, undo/redo, unit tests | Done (0.2.0) |
| 3a | Selection, Objects and Properties panels, Save / Open (`.f3d`), 3-axis rotation | Done (0.3.1) |
| 3b | Gizmo: drag to move, rotate and resize; snapping | Done (0.4.0) |
| 3b+ | Uniform scale; elliptical cylinders | Done (0.4.2) |
| 3c | Multi-select; Merge / Subtract / Intersect as editable results; Separate | Done (0.5.0) |
| 3c+ | Results turn about their visible centre; Align Shapes | Done (0.5.1) |
| 3d | Primitive library (sphere, cone, torus, tube, wedge) replaces the test buttons | Done (0.6.0) |
| 3d+ | Oval sphere / cone / torus / tube; pyramid | Done (0.6.1) |
| 4a | Split by plane (keep one or both halves; move the cut later) | Done (0.7.0) |
| 4a+ | Drag the Split plane in the view; handles right after a split | Done (0.7.1) |
| 4b | Handles on parts inside combined shapes; resize handles for combined shapes | Done (0.8.0) |
| 4c | Mirror, Duplicate (copy / paste), Group, move / turn several shapes at once | Done (0.9.0) |
| 5a | Export STL / 3MF / OBJ; "Send to Slicer" | Done (0.10.0) |
| 5b | STL / 3MF / OBJ import with auto-repair | Done (0.11.0) |
| 5c | Mesh engine: fast Merge / Subtract / Intersect / Split / Mirror / Group on big imported meshes | Done (0.12.0) |
| 5d | Text shape; Emboss words that wrap round the surface; stacked letters | Done (0.13.1) |
| 5e | Rounding / fillet / chamfer / bevel edges, picked in the view; coves | Done (0.14.1) |
| 6 | History (feature tree) with rollback bar, switching steps off, steps added at the bar; Through all | Done (0.15.1) |
| 7 | 2D sketcher with dimensions and rules, on the plate or a flat face; Pad and Pocket | Done (0.16.0) |
| 8 | Revolve / Groove, Hole (plain, counterbored, countersunk, metric sizes), Shell | Done (0.17.0) |
| 9 | Sketch on middle planes (grooves round parts); ribbon with Build / Design / Sculpt / Print tabs | Done (0.18.0) |
| 10 | Follow: grooves and ridges along a path drawn on the surface (flat or curved); round / square / V / drawn cross-sections | Done (0.19.1) |
| 11 | Patterns: linked rows, grids and circles of a shape or its last feature | Done (0.20.2) |
| 12 | Emboss a picture: logos traced to an outline, photos as reliefs; flat and curved surfaces | Done (0.21.0) |
| 13 | Phase 1 polish: Lay on Face, Sit on Plate in the ribbon, a ribbon that fits narrow windows, a first step on an empty plate, double-click fix | Done (0.22.0) |
| 14 | Icons: a picture on every ribbon button (name underneath) and in the menus; shape pictures in Add Shape | Done (0.23.0) |
| 15 | Quick start: an illustrated first-print guide (in the app and on GitHub) and a guided tour the first time Forge3D runs | Done (0.24.1) |
| 16 | First public release (0.25 Beta): installer, portable zip, GitHub releases from a version tag, app icon, Check for Updates | Done (0.25.0, released) |
| 17 | Sculpting prototype: Draw and Smooth brushes on a dense copy of a shape (Phase 2 begins) | Done (0.26.0) |
| 18 | More brushes (Inflate, Flatten, Pinch, Clay, Grab) and mirror symmetry (X / Y / Z) | Done (0.27.0) |
| 19 | Detail where you sculpt (triangles added under the brush) and faster picking | Done (0.28.0) |
| 20 | View cube: which side faces you; click a side, edge or corner to look from there | Done (0.29.0) |
| 21 | Sculpting kept in the history (a Sculpt step on top of the parametric steps) | Done (0.30.0, released) |
| 22 | Mask (paint, clear, invert), Crease and Snake hook brushes | Done (0.31.0) |
| 23 | Remesh (even triangles, in sculpting) and Simplify (a step for any shape) | Done (0.32.0, released) |
| 24 | Pattern brush: built-in patterns or a picture pressed in, repeating | Done (0.33.0) |
| 25 | Measure: faces, edges, corners and points; distances, angles, diameters, centres | Done (0.34.0) |
| 26 | Threads: metric screw threads on pegs and in holes, with a fit for printing | Done (0.35.0) |
| 27 | Loft and sweep: blend between outlines; sweep an outline along a drawn path or a spiral | Done (0.36.0, released) |
| 28 | Sketch tools: Trim, Round corner, Offset (held by Gap dimensions), Mirror | Done (0.37.0) |
| 29 | Taper (draft) on pads and pockets | Done (0.38.0) |
| 30 | Text in sketches: words whose letters are outlines | Done (0.39.0) |
| 31 | Section view: cut the view open to look inside | Done (0.40.0) |
| 31+ | Section view for only the selected shape | Done (0.40.1, released) |
| 32 | Open Recent; build plate size; the ribbon reorganised, with a View tab (Orbit / Pan / Zoom on the left button) | Done (0.41.0) |
| 33 | Printer height, and a warning colour for shapes that don't fit the plate | Done (0.42.0) |
| 34 | Backup copies while you work, offered back after a crash | Done (0.43.0) |
| 35 | Backup settings; clicks respect the section view; measurements shown and kept in the view | Done (0.44.0, released) |
| 36 | Sketch on the section view's cut | Done (0.45.0, released in 0.47.1) |
| 37 | Dark theme (View → Theme: Follow Windows, Light, Dark) | Done (0.46.0, released in 0.47.1) |
| 38 | Split for printing: manual and smart splits to fit the printer, with tapered alignment pegs and matching holes | Done (0.47.0, released in 0.47.1) |

| — | Code audit: damaged files, extreme sizes, safety net | Done (0.47.1, released) |
| 39 | Colours: a colour for each shape, kept in the file and exported in 3MF | Done (0.48.0) |
| 40 | Smooth (whole shape), Extrude Down; Solid / See-Through / Wireframe | Done (0.49.0) |
| 41 | Open PLY and GLB/glTF | Done (0.50.0) |
| 42 | Angled smart cuts; drag a cut before it's made | Done (0.51.0) |
| 43 | Lay out split pieces on the plate (or several plates) | Done (0.52.0) |
| 44 | Sculpt-engine prototype: Draw brush on a 1M-triangle mesh at 60 fps | Done (0.53.0) |
| 45 | Custom shape library: save shapes, add them again at their exact size | Done (0.54.0) |
| 46 | Quick Socket: ball and peg sockets cut in at a clicked spot, sized to fit once printed | Done (0.55.0) |
| — | Features tab: Hole, Thread, Quick Socket, Shell, Follow, Edges and Pattern move off the Design tab | Done (0.55.1) |
| 47 | Join Parts: a peg into its socket, a ball into its cup, a face against a face | Done (0.56.0) |
| 48 | Split by Mask: paint where to cut; both pieces closed with the same smooth cap | Done (0.57.0) |
| 49 | Reference images: a picture per side, sized from two points, opacity, active or not | Done (0.58.0) |
| 50 | Quick Hinge: single and double hinges and swivels, with pins, sized to fit once printed | Done (0.59.0) |
| — | Tools menu with a Scale Calculator; mask painted in plain, high-contrast colours you can choose | Done (0.59.1) |
| 51 | Pose test: turn the joints, see where parts hit, find each hinge's range, save poses | Done (0.60.0) |
| 52 | Tolerance test print: holes, cups and pin holes at stepped fits; the best becomes the starting fit | Done (0.61.0) |
| 53 | Clicks (ratchet) on hinges and swivels; ridges in ball sockets for a stiffer hold | Done (0.62.0) |
| 54 | Magnet pockets: standard sizes, open or under a skin, a matching pocket in the part it holds | Done (0.63.0) |
| 55 | Print Check: thin walls and overhangs coloured on the parts, with how much of each | Done (0.64.0) |
| — | Simplify by a number of triangles, with the STL file size | Done (0.64.1) |
| 56 | Rescale Design: to another scale, height or percentage, keeping joint sizes and wall thickness | Done (0.65.0) |
| 57 | Figure Guide: a posable see-through mannequin at a figure line's height and proportions | Done (0.66.0) |
| 58 | Hollow for resin: walls of a set thickness on any shape, drain holes (clicked or placed low), plugs | Done (0.67.0) |
| 59 | Surface stamps: rivets, bolts, screws, studs, vents, scales, stitches and custom shapes, raised or sunk, clicked or in rows | Done (0.68.0) |
| 60 | Panel lines: V, square or round grooves along lines clicked on the surface, open or closed | Done (0.69.0) |
| — | Shift for level, Ctrl for upright lines in Stamp rows and Panel Lines | Done (0.69.1) |
| 61 | Split for painting: alignment keys on Split by Mask's cuts, so pieces glue back one way | Done (0.70.0) |
| 62 | Kit layout: parts in rows on a sprue frame, gated, numbered, joined | Done (0.71.0) |
| — | Kit Layout: the tree's name on a tag under the frame | Done (0.71.1) |
| 63 | Parts list: size, volume, weight and cost per part, copied or saved as CSV or PDF | Done (0.72.0) |
| 64 | Tidy-up towards 1.0: help guide for the figure tools, speed check on a heavy sculpt, release notes | Done (0.73.0) |
| 65 | Pose Figure: a skeleton in one sculpted figure, fitted and posed (ready poses, typed angles, dragged balls), a step in the history | Done (0.74.0) |
| 66 | Paint: colours brushed onto one shape, kept as a step, shown, exported to 3MF for colour printers, split along by colour | Done (0.75.0) |
| 67 | Joint standards: a figure line's joint sizes by name, for Quick Socket, Quick Hinge and the Tolerance Test Print | Done (0.76.0) |
| 68 | Cut into Parts: a one-piece figure cut at its joints (skeleton fitted), ball joints or hinges put in, pieces named | Done (0.77.2) |
| 69 | Make Mould: a mould box round a part, split either way into two to four pieces, with undercut checking, registration keys, a pour spout and air vents | Done (0.78.1) |
| 70 | Hand Ports: wrist pegs for swappable hands, the sockets for them, and grip holes sized to accessories' handles | Done (0.79.0) |
| 71 | Make Hand: fists, gripping, open, relaxed and pointing hands at a figure's scale, with the wrist socket and grip hole | Done (0.80.0) |
| 72 | Make Room: trim just what's in the way for a joint to turn to a chosen angle (a 90° knee) | Done (0.81.0) |
| 73 | Texture stamps: more sculpting textures (chainmail, twill, knit, leather, cracks, wood, pores), pictures pressed once as stamps, turned | Done (0.82.0) |
| 74 | Linked left/right parts: a mirrored copy that keeps up with the original | Done (0.83.0) |
| 75 | Will it stand?: the centre of weight against the feet as posed, and stand peg holes in the soles | Done (0.84.0) |
| 76 | Display bases: a round, oval, square or hexagonal base for the figure as posed, with pegs under the feet | Done (0.85.0) |
| 77 | Design variables: named values and formulas that shapes' sizes and positions follow | Done (0.86.0) |
| 78 | Instruction sheets: an exploded view with numbered balloons, the parts list and notes, as a PDF | Done (0.87.0) |
| 79 | Sewing patterns: a painted garment cut at seams and laid flat at full size, with seam allowance, as PDF or SVG | Done (0.88.0) |
| 80 | Pictures for sharing: a studio-lit PNG of the model, or a turntable GIF | Done (0.89.0) |
| 81 | Joint sizes from the design variables: Quick Socket, Quick Hinge and Hand Ports follow formulas | Done (0.90.0) |
| 82 | Hinge pieces that follow the hinge: tabs, links, pegs and pins remade when its sizes change | Done (0.91.0) |
| 83 | Moving by hand (handles, Align, Sit on Plate) stops a size following the variables | Done (0.92.0) |
| 84 | Faster Make Room: still parts placed once, both sides trimmed to what's in reach, steps on all cores | Done (0.93.0) |
| 85 | Seams you paint for sewing patterns: lines in another colour cut along, pieces meeting down their middles | Done (0.94.0) |
| 86 | Pictures of a pose: the Picture window straight from Pose Test | Done (0.95.0) |
| 87 | Split by Mask cut surfaces: curved, flat, or ball and socket (a dome and a socket with a fit) | Done (0.96.0) |
| 88 | A joint at a split (plane or mask): ball joint, hinge, double hinge, swivel or magnets | Done (0.97.0) |
| 89 | Rotate for Best Print: fastest, best quality or strongest, from the shape's overhangs, height and length | Done (0.98.0) |
| 90 | Flat mask cuts with uneven paint: the main edge only (gaps and specks ignored) | Done (0.98.1) |
| 91 | A tidier ribbon: Figure Design and Tools tabs, Undo alone on every tab, Manage Library, American spelling | Done (0.99.0) |
| 92 | Rotate for Best Print for resin printers, and turned to take the least room on the plate | Done (0.100.0) |
| 93 | Faster Split by Mask: finer only where the paint's edge is, lighter caps | Done (0.101.0) |
| 94 | A joint at a split follows its cut (moving the cut or changing the mask puts it in again) | Done (0.102.0) |
| 95 | Make Part from paint: a part over a painted area (armor, gloves, belts), on top or set in | Done (0.103.0) |
| 96 | Toy joint recipes in Cut into Parts: butterfly shoulder, drop-down hip, ankle rocker, ab crunch; Super Poseable | Done (0.104.0) |
| 97 | Sculpt strength: a 0-150% slider for each sculpt step, toning every stroke in it down or up together | Done (0.105.0) |
| 98 | Show and hide shapes: an eye by each shape in Objects; Show Only This, Show All, Ctrl+H | Done (0.106.0) |
| 99 | Lasso cut and lasso mask: cut straight through inside a drawn loop; lasso in Split by Mask, Make Part and the sculpt mask | Done (0.107.0) |
| 100 | Accessory makers: blade, shield, staff or spear, belt with buckle, holster at the figure's scale; your own accessories library | Done (0.108.0) |
| 101 | Proportions: head, shoulders, torso, arms, hands, legs and feet sliders for a figure; Heroic and Chibi | Done (0.109.0) |
| 102 | Reshape box: drag handles on a box round any shape to bend it smoothly (2, 3 or 4 a side, mirrored) | Done (0.110.0) |
| 103 | Print-in-place joints in Cut into Parts: captive balls, hinges with pins built on, a clearance all round | Done (0.111.0) |
| 104 | Rough edges: names without a needless " 1"; Cut into Parts' joint line shows the print-in-place clearance | Done (0.112.0) |
| 105 | Figure styles: bobblehead (head on a spring), vinyl collectible, caricature, blocky; limb thickness and body width | Done (0.113.0) |
| 106 | Figure styles refined: the bobblehead's cut moved by hand or painted as a mask; no lip under a big head; gentler vinyl and caricature; Blocky dropped | Done (0.114.0) |
| 107 | Brick figure: a new body of blocks, wearing the figure's own head; parts on pegs or one piece | Done (0.115.0) |
| 108 | Brick figure reworked: a brick-compatible body; the head's cut placed by hand and found under the chin; the head centred on the post | Done (0.116.0) |
| 109 | Brick figure: a live preview beside the figure; the head chosen by a painted mask | Done (0.117.0) |
| 110 | Forge3D Scenery groundwork: the companion app (docs/scenery/ROADMAP.md); each app's update check sees only its own releases | Done (0.122.0) |
| 111 | Scenery's building designer (Scenery 0.2.0); Forge3D opens its buildings (file format 55) | Done (0.122.0) |
| 112 | Scenery's rock designer (Scenery 0.3.0); Forge3D opens its rocks (file format 56) | Done (0.122.0) |
| 113 | Scenery's terrain designer (Scenery 0.4.0); Forge3D opens its terrain (file format 57) | Done (0.122.0) |
| 114 | Scenery's tree designer (Scenery 0.5.0); Forge3D opens its trees (file format 58) | Done (0.122.0) |
| 115 | Scenery's building shapes: L, T, U, courtyard (Scenery 0.6.0, file format 59) | Done (0.128.0) |
| 116 | Scenery's rough-hewn stone and fieldstone walls (Scenery 0.7.0, file format 60) | Done (0.128.0) |
| 117 | Scenery's battlements and towers (Scenery 0.8.0, file format 61) | Done (0.128.0) |
| 118 | Scenery: towers in their own material; round towers in rough stone and fieldstone (Scenery 0.8.1, file format 62) | Done (0.128.0) |
| 119 | Scenery's walls and fences (Scenery 0.9.0, file format 63) | Done (0.128.0) |
| 120 | Scenery's more trees (willow, birch, cypress, fruit, bush, alien) and hedges (Scenery 0.10.0, file format 64) | Done (0.128.0) |
| 121 | Scenery's arched doors and windows (round, pointed, segmental), voussoirs, arrow and cross slits (Scenery 0.11.0, file format 65) | Done (0.148.0) |
| 122 | Scenery's doors, windows and slits on towers, round and square (Scenery 0.12.0, file format 66) | Done (0.148.0) |
| 124 | Scenery's gateways (passage through, portcullis fixed or sliding) and gatehouse (Scenery 0.13.0, file format 67) | Done (0.148.0) |
| 125 | Scenery's drawbridges: fixed down or up, or hinged (filament, printed pin, snap pegs); chains (Scenery 0.14.0, file format 68) | Done (0.148.0) |
| 126 | Scenery's gateways in free-standing walls (Scenery 0.15.0, file format 69) | Done (0.148.0) |
| 127 | Scenery's hollow towers: open or drop-in floors; spiral stair, ladders or hatches (Scenery 0.16.0, file format 70) | Done (0.148.0) |
| 128 | Scenery's playsets (open backs, slide-in floors on ledges) and moving shapes in Scenery (Scenery 0.17.0, file format 71) | Done (0.148.0) |
| 129 | Scenery's windows: frame and bars, frame only, or just the opening; a see-through view (Scenery 0.18.0, file format 72) | Done (0.148.0) |
| 130 | Scenery's floors at the foot (six materials); playsets' floors round towers, towers' faces kept (Scenery 0.19.0, file format 73) | Done (0.148.0) |
| 131 | Scenery's fairy houses (stump, toadstool, snail shell, log, hill) and thatched roofs everywhere (Scenery 0.20.0, file format 74) | Done (0.148.0) |
| 132 | Scenery's storybook cottages: rectangle, L or round; fieldstone, stucco or brick; swooping, wavy, mossy or thatched roofs; chimney, turret, steps, shutters (Scenery 0.21.0, file format 75) | Done (0.148.0) |
| 133 | Scenery's moss on roofs (patches, a cover %), in place of the mossy mound; round cottages' stonework fixed (Scenery 0.22.0, file format 76) | Done (0.148.0) |
| 134 | Scenery's moss its own piece, to colour or print apart (Scenery 0.23.0) | Done (0.148.0) |
| 135 | Scenery's lids: every roof lifts off and has a lip; stumps open at the top or with a flat ring top (Scenery 0.24.0, file format 77) | Done (0.148.0) |
| 136 | More fairy houses: teapots, boots, pumpkins, acorns; leaf roofs; chimneys for any kind; ivy as its own piece (Scenery 0.25.0, file format 78) | Done (0.148.0) |
| 137 | Drawn outlines for buildings: corners, curves or freehand; reshaped by dragging corners and bend handles; hipped roofs over any shape (Scenery 0.26.0, file format 79) | Done (0.148.0) |
| 138 | Drawn plans for storybook cottages (corners, curves, freehand; reshaped by handles); their roof styles and thatched drawn buildings over any shape (Scenery 0.27.0, file format 80) | Done (0.148.0) |
| 139 | Flat fairy doors, set into the wall or standing proud; the boot\'s door in its side (Scenery 0.28.0, file format 81) | Done (0.148.0) |
| 140 | Fairy doors joined on sharply curved houses; the snail taken out of the kinds (Scenery 0.29.0) | Done (0.148.0) |
| 141 | Split to Fit shared with Scenery: its panel and planes in the shared window pieces (Scenery 0.30.0) | Done (0.148.0) |
| 142 | Split to Fit hints: stretches to keep whole, or cut evenly (Scenery 0.31.0) | Done (unreleased) |
| 143 | Scenery's wall panels: buildings taken apart into flat, mitred panels (Scenery 0.32.0) | Done (unreleased) |
| 144 | Scenery's terrain tiles that join: clip slots or magnet holes, tile sizes (Scenery 0.33.0, file format 82) | Done (unreleased) |
| 145 | Scenery's figure bases (sizes, hexagons, magnet underneath) and ground surfaces (Scenery 0.34.0, file format 83) | Done (unreleased) |
| 146 | Scenery's printed sizes for terrain and bases; joins on hexagons and bases (Scenery 0.35.0) | Done (unreleased) |
| 147 | Scenery's rivers (water or resin), trenches and shell holes (Scenery 0.36.0, file format 84) | Done (unreleased) |
| 148 | Scenery's tech tiles: deck plates, tread plate, grating; crates, vents, hatches, consoles, pylons, pipes (Scenery 0.37.0, file format 85) | Done (unreleased) |
| 149 | Scenery's curtain walls: towers at the corners, stairs, buttresses (Scenery 0.38.0, file format 86) | Done (unreleased) |
| 150 | Scenery's keeps, machicolations and hoardings (Scenery 0.39.0, file format 87) | Done (unreleased) |
| 151 | Scenery's hoarding corners and roof posts; laid walls' openings no longer covered over (Scenery 0.40.0) | Done (unreleased) |
| 152 | Scenery's timber-framed buildings and jettied storeys (Scenery 0.41.0, file format 88) | Done (unreleased) |
| 153 | Scenery's dormers, porches and framed gables (Scenery 0.42.0, file format 89) | Done (unreleased) |
| 154 | Scenery's roofs in clay tiles, slates and corrugated metal (Scenery 0.43.0, file format 90) | Done (unreleased) |
| 155 | Scenery's lean-to, sawtooth and dome roofs (Scenery 0.44.0, file format 91) | Done (unreleased) |
| 156 | Scenery's ruins: broken tops, missing bricks, shell holes, rubble (Scenery 0.45.0, file format 92) | Done (unreleased) |
| 157 | Scenery's ruined towers broken across; ruined walls and fences (Scenery 0.46.0, file format 93) | Done (unreleased) |
| 158 | Scenery's bamboo, cactus, pine, crystal and coral trees; trunk and foliage as two shapes (Scenery 0.47.0, file format 94) | Done (unreleased) |
| 159 | Brick Figure put where there's room on the plate; the head's cut dragged in the view (Brick Figure, Bobblehead) | Done (unreleased) |
| 160 | Brick Figure: the head moved sideways on its post; the post's height (5.8 mm) | Done (released 0.167.0) |
| 161 | Scenery's turned shapes kept turned when changed (Scenery 0.48.0: turning) | Done (unreleased) |
| 162 | Brick Figure at the toys' size (41 mm, 15 mm hips); the arms' pegs on the arms, longer, into the torso | Done (unreleased) |
| 163 | Brick Figure's head sized across the face by two clicked points (temples or cheeks) | Done (unreleased) |
| 164 | Scenery's gates and gaps in walls, fences and hedges; palisades, ranch fences, iron railings, hurdles (Scenery 0.49.0, file format 95) | Done (unreleased) |
| 165 | Scenery's curved walls, fences and hedges (Scenery 0.50.0, file format 96) | Done (unreleased) |
| 166 | Scenery's plaster or render and concrete-block walls; shop fronts and loading doors (Scenery 0.51.0, file format 97) | Done (unreleased) |
| 167 | Scenery's six- and eight-sided towers; chapels and bell cotes (Scenery 0.52.0, file format 98) | Done (unreleased) |
| 168 | Scenery's moats (stone-lined, with water) and wells (Scenery 0.53.0, file format 99) | Done (unreleased) |
| 169 | Scenery's roads (kerbs, pavements, a centre line); paths' own surfaces and edging (Scenery 0.54.0, file format 100) | Done (unreleased) |
| 170 | Scenery's Set on Terrain: buildings on level pads, rocks and trees on the ground (Scenery 0.55.0, file format 101) | Done (unreleased) |
| 171 | Scenery 0.55.1: its panels open on screens narrower than its buttons | Done (unreleased) |
| 172 | Scenery's coconut, date and fan palms; eyes on stalks; fruit as a shape of its own (Scenery 0.56.0, file format 102) | Done (unreleased) |
| 173 | Scenery's trees on a peg or a round base (Scenery 0.57.0, file format 103) | Done (unreleased) |
| 174 | Kit Layout in Scenery (its dialog shared; a part's pieces go with it) (Scenery 0.58.0) | Done (released) |
| 176 | Brick Figure: busts and heads alone keep the whole head; long hair kept and squared off round the torso; Centre on a Feature | Done (unreleased) |
| 175 | Scenery polish: sloping kerbs, date palm trunks, tree preview colours, road widths; Kit Layout's settings per app (Scenery 0.59.0) | Done (unreleased) |
| 177 | Brick Figure: the toys' 4.9 mm neck stud at any height; the head's collar; a round lug between the legs | Done (unreleased) |
| 178 | Make Solid for hollow and open scans; Brick Figure's long hair kept solid (file format 104) | Done (unreleased) |
| 179 | Lighter and quicker: parts dragged without remaking their shape each move; no zero buffers on the GPU; Smooth's fold fix; tests run 4 at a time | Done (unreleased) |
| 180 | Brick Figure: 5 mm stud holes under the feet and two in the back of each leg, 8 mm apart | Done (unreleased) |
| 181 | Brick Figure: the arms' pegs clip in (a rim and a 0.2 mm slit; the holes wider inside) | Done (unreleased) |
| 182 | Brick Figure: hips their own part (posts into the torso); the toys' proportions at their 41.83 mm | Done (unreleased) |
| 183 | Brick Figure: a standard brick head with the figure's face (round or flat front; painted or eyes-and-chin; how far in and out) | Done (unreleased) |
| 184 | Brick Figure: the face as it is on the brick head (depth in proportion; Face depth, Set into, an optional limit) | Done (unreleased) |
| 185 | Brick Figure: the hair (or a hat) painted and made a piece that goes on the brick head, gripping its stud | Done (unreleased) |
| 186 | Brick Figure: the brick hair piece hanging below the head (long hair), clear of the torso and arms | Done (unreleased) |
| 187 | Brick Figure: long brick hair clear of everywhere the arms turn | Done (unreleased) |
| 188 | Less memory: a big mesh-engine result on its own kept as just its triangles | Done (unreleased) |
| 189 | Mega-Style Figure: heroic and realistic blanks in separate pieces with Mega Construx's joints | Done (unreleased) |
| 190 | Import from LDraw: .ldr / .mpd models (and LeoCAD OBJ exports) at real brick size, parts from the LDraw library | Done (unreleased) |

Slices 39–41 close the gaps found in the [Phase 1 gate review](docs/PHASE1_GATE.md).

Waiting for a place: nothing at the moment. New ideas go in [docs/TODO.md](docs/TODO.md).

## Phase 2: Sculpt · Phase 3: Hybrid · Phase 4: Pro

See the spec doc. Slices will be listed here when Phase 1 nears its gate.
