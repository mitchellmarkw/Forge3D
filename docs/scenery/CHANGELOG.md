# Forge3D Scenery changelog

## 0.59.0 Beta — Polish: kerbs on slopes, date palms, tree colours, road widths (2026-12-10)

- **Kerbs follow a slope**: a road's kerb stones (and its centre-line dashes, and a path's edging stones) now
  slope with the road along their length, instead of each stone sitting level and the kerb stepping up a hill.
- **Date palm trunks**: the old leaf bases now slant up one way and the other round the trunk, every other row
  half a stub along, crossing in the diamond lattice of a real date palm (they read as rings before).
- **The tree's preview in its colours**: with Trunk, foliage and fruit as shapes of their own ticked, the
  preview shows the trunk, foliage and fruit in the colours they'll be added in (it was all one colour).
- **New roads start wider**: two-thirds of the piece's shorter side, up to 7 m (they started at a third, about
  1.6 m on the default piece).
- **Kit Layout** keeps its own settings, apart from Forge3D's.

## 0.58.0 Beta — Kit Layout (2026-12-09)

- **Kit Layout** (under Wall Panels, and Edit > Kit Layout...), as in Forge3D: lays small parts out in rows on a
  frame like a model kit's sprue, each joined to the nearest bar by a thin gate, with its number on a tag beside
  it; the tree's name on a tag under the frame; the parts and frame joined into one shape, or the frame a shape
  of its own. The picked shape or everything; one undo step; the settings are remembered (shared with
  Forge3D).
- A shape's own pieces go with it: a tree's foliage and fruit, a building's roof, stay on it, in its room on the
  frame (joined in with it), and aren't parts of their own.

## 0.57.0 Beta — A peg or a round base under a tree (2026-12-09)

- **What it stands on** (Tree panel): **Foot:** (its label above its list) Flat (as before), **A peg under it**
  or **A round base**.
  - A peg: a round peg under the tree's foot, its tip chamfered, to push into a hole in a base or the terrain.
    Its **Diameter** and **Length** (Auto: from the trunk; 1.5 times its diameter long); the panel gives the
    hole to make for it. **Set on Terrain** pushes the peg into the ground.
  - A round base: a bevelled gaming base under the tree, the tree standing on it, one with its trunk. Auto
    picks 25, 32, 40, 50 or 60 mm, the least that takes a third of its crown; **Thickness** 3 mm.
- Both are as printed (mm on the plate), whatever the scale. With the shapes apart, the base or peg goes with
  the trunk.
- Saved in file format 103 (Forge3D 0.180 or later opens it).

## 0.56.0 Beta — Palms, eyes on stalks, fruit in its own colour (2026-12-09)

- A palm's kind (**Palm:**, its label above its list): **Coconut** (as before: a curved trunk, drooping fronds,
  now with a cluster of coconuts under them), **Date** (a straight trunk rough with old leaf bases, a dense
  crown of stiffer fronds, bunches of dates hanging under it) or **Fan** (a straight trunk, round fan leaves on
  long stalks facing out).
- Alien style **Eyes on stalks**: curving stalks from the ground, an eye on each, its pupil looking out.
- **Fruit in its own colour**: with **Trunk, foliage and fruit as shapes of their own** ticked, a fruit tree's
  fruit, a palm's coconuts or dates and the eyes' pupils are a third shape in a colour of their own (red,
  brown, orange, near-black), with the foliage and the trunk; each clear of the others, to print in several
  colours or paint apart. The fruit tick box shows for every tree that has fruit, named for it (Coconuts under
  the fronds, Dates hanging in bunches, Pupils on the eyes).
- Saved in file format 102 (Forge3D 0.179 or later opens it).

## 0.55.1 Beta — Panels open on smaller screens (2026-12-09)

- Fixed: on a screen narrower than all the buttons along the top (a laptop, or a screen scaled up in Windows),
  New Building, New Terrain and the rest opened their panel off the right-hand side of the screen, until the
  panel's title bar was double-clicked. The buttons along the top now scroll sideways when they don't all fit,
  so the window stays within the screen and the panel opens beside the view.

## 0.55.0 Beta — Set on Terrain; level pads (2026-12-09)

- **Set on Terrain** (under Turn Right 90°, and Edit > Set on Terrain, Ctrl+Shift+T): moves the shape picked in
  Objects onto the terrain piece under it. A building or fairy house (with its roof and pieces) gets a **level
  pad** cut into the hill or built up out of the hollow under it, square to its turn and a little bigger all
  round, its sides sloping off, and stands on it. A rock, tree or anything else goes down onto the ground, at the
  lowest of the ground under it. Set it again after moving it: its old pad goes. Undo puts both back.
- **Add Level Pad** (Terrain, under Paths and roads): a pad placed by hand; its **Width**, **Length** and **Turn**
  are set (its level is the ground's there).
- Saved in file format 101 (Forge3D 0.177 or later opens it).

## 0.54.0 Beta — Roads; paths laid with cobbles, flags or gravel (2026-12-09)

- **Add Road** (Terrain, under Paths and roads): click where it starts and where it ends. Level across, cut into
  the hills or built up over the hollows, its level eased along it, its banks sloping off. To start with, kerbs
  each side (long stones, their joints between) and paved footways behind them, up at the kerbs' height; tarmac
  between, with a centre line of dashes raised a little to paint. Its **Width** and **Kerb height** are set;
  **Kerbs and pavements** off makes it a plain carriageway its whole width.
- A path or road's **Surface**: as the ground (a path) or tarmac (a road), grass, gravel, cobbles, flagstones,
  mud (rutted along it), or the tech surfaces; laid along it, so rows of slabs and ruts follow its line.
- A path's **Edging stones**: small stones set on edge along both sides.
- The terrain panel's buttons are regrouped: craters, crags and shell holes; rivers and trenches; paths and roads.
- Saved in file format 100 (Forge3D 0.176 or later opens it).

## 0.53.0 Beta — Moats and wells (2026-12-09)

- **Add Moat** (Terrain, under Castle): click where it starts and where it ends, as for a river. A flat-bedded
  channel with level water in it, most of the way up, its sides near upright and lined with stone, laid in
  courses (every other one half a stone along) on a backing, and a coping of slabs along the top standing a
  little out over the water. Its Width and Depth are set as a river's; chain moats round a castle. It may run
  off the piece's edge (the stone stops at the edge, for the next piece), and never cuts through the base: give
  the base enough thickness, or the hills enough height, for its depth.
- **Add Well** (Terrain, under Castle): click where it goes. A round stone well (its courses grooved, a coping on
  top, its shaft open), two posts carrying a little gable roof, a winch drum between them with a crank, and a
  rope down to a bucket. Its Across and Wall height are set, and it turns as a tech part does.
- Saved in file format 99 (Forge3D 0.175 or later opens it).

## 0.52.0 Beta — Six- and eight-sided towers; chapels (2026-12-09)

- **Six-sided** and **Eight-sided** towers, on buildings (a tower's Shape) and castle walls (Towers): laid
  course by course with their corners bonded as square ones are, doors, windows and slits on any side,
  battlements, hollow floors and stairs as before, and a six- or eight-sided spire for a roof.
- **Make a Chapel** (under Doors and windows): a stone nave with its gable end to the front, a pointed doorway,
  three tall pointed windows down each side, a big one at the back, a steep slate roof and a bell cote.
- **A bell cote on the front gable** (Roof): a stone bell cote standing up out of the gable, a bell hung in its
  pointed opening, under a little gable cap. On any gable roof on a rectangular building (else a note says so).
- Saved in file format 98 (Forge3D 0.174 or later opens it).

## 0.51.0 Beta — Render, concrete blocks, shop fronts and loading doors (2026-12-08)

- New wall materials: **Plaster or render** (smooth walls, a plinth along the foot, and **Stone quoins at the
  corners**, long and short in turn, standing out of the render; their length and height set) and **Concrete
  blocks** (440 x 215 mm blocks, laid as bricks are, mortared).
- **Add Shop Front**: a wide shop window from the ground (3 m to start), a stall riser and stall board under it,
  the glass divided by mullions and a transom, pilasters either side and a fascia over it, a raised sign
  panel on it and a cornice on top.
- **Add Loading Door**: double planked doors with ledges up on an upper floor (a storey up to start), and a
  hoist beam out over them with a block hanging from its end, as on a warehouse or mill.
- Fixed: a timber-framed building's preview while designing it was drawn in a wood colour, not its plaster's.
- Saved in file format 97 (Forge3D 0.173 or later opens it).

## 0.50.0 Beta — Curved walls and fences (2026-12-08)

- **Curved: smoothly through its points** (under the line's points): a wall, fence or hedge bends smoothly through
  its points instead of going straight between them. A fence's posts stand along the curve (straight between
  them, as real ones are); a wall is laid in short straight stretches with its piers on their spacing along the
  curve; a castle wall's towers stay at its points, its stairs one flight to a run, its buttresses their
  spacing apart along it; a hedge follows it smoothly.
- Gateways, gates and gaps on a curve: each gets a straight piece of its own, where you click.
- Saved in file format 96 (Forge3D 0.172 or later opens it).

## 0.49.0 Beta — Gates, gaps and more fences (2026-12-08)

- **Gates and gaps** in any wall, fence or hedge: **Add Gate or Gap** (a wall: Add Gateway or Gap; a hedge: Add
  Gap), then click on it. **In the opening** chooses a wall's **Gateway** (as before), a **Gap** (the wall or fence
  just stops, a pier or post either side) or a **Gate** hung in the gap (framed and braced boards; pointed
  boards in a picket fence or palisade; bars with spear points in railings). A hedge's gate stands between two
  posts. Width, height (a gate's, no higher than what it's in) and where along the run, as before.
- New fences: **Palisade** (pointed logs side by side, their tops a little uneven, two rails behind), **Ranch
  fence** (wide boards on the posts' face; Boards sets how many), **Iron railings** (bars with spear points
  between rails, on stout capped posts) and **Hurdles** (woven panels, each with its own uprights, on stakes).
- Saved in file format 95 (Forge3D 0.171 or later opens it).

## 0.48.0 Beta — Turning (2026-12-08)

- **Turn Left 90°** and **Turn Right 90°** (also on the Edit menu, Ctrl+[ and Ctrl+]) turn the shape picked in
  Objects a quarter turn about its middle, with its roof and other pieces; **Turn by** and **Turn** turn it by
  any angle.
- A turned shape stays turned when changed: the designer shows it as it stands, doors and windows go where you
  click on its turned walls, and its roof and pieces stay with it. (Before, the preview showed it unturned, and
  a changed building's roof came back unturned.)

## 0.47.0 Beta — More trees; trunk and foliage in two colours (2026-12-07)

- New kinds: **Bamboo** (a clump of jointed canes with sprays of leaves), **Cactus (saguaro)** (a ribbed column
  with upturned arms, flowers on top) and **Pine (Scots pine)** (a tall bare trunk under a flat-topped crown).
- New alien styles: **Crystal** (pointed six-sided crystals growing from a rock) and **Coral** (branching
  stems with knobbed tips).
- **Trunk and foliage as two shapes (two colours)**: a tree's foliage (a cactus's flowers, a crystal tree's
  crystals, a coral's tips) made as a shape of its own, clear of the trunk, in its own colour, to print in two
  colours or paint apart. On for new trees; picking either shape opens the tree, and it moves and changes
  as one.
- Broadleaf is now listed as **Oak (broadleaf)**, Conifer as **Fir or spruce (conifer)**.
- Saved in file format 94 (Forge3D 0.165 or later opens it).

## 0.46.0 Beta — Ruined towers, walls and fences (2026-12-07)

- **Towers in a ruin** now break the way ruined towers do: across on a slant, lower toward one side (a different
  way for each), terraced course by course, and jagged round the rim block by block. Before, a tower's top came
  out almost level.
- A ruin's walls break from their own height (towers taller than the walls no longer leave them hardly broken),
  their tops varying more along their length.
- Shell holes can land on the towers too; rough stone and fieldstone walls lose stones (**Bricks missing**
  now works for them as well).
- Rubble heaps are smoother, in proportion to the wall (no wider than 0.4 of its height), with smaller,
  more varied fragments.
- **Walls and fences** have a **Ruin** group too: **Broken down** for every kind (a fence's pickets or panels
  broken off), and for walls **Bricks missing**, **Shell holes** and **Rubble at the wall's foot**; a curtain
  wall's towers broken each on its own. Its coping is left off a broken-down wall.
- Saved in file format 93 (Forge3D 0.164 or later opens it).

## 0.45.0 Beta — Ruins (2026-12-06)

- **Ruin**, in the building designer (tick it to start at 50% broken down, 10% missing, 2 shell holes):
  - **Broken down**: the walls' tops (towers' too) broken down by up to this much of their height, jagged
    course by course, deeper in some places than others. A broken-down ruin has no roof.
  - **Bricks missing**: this share of the bricks or stones gone (more of them higher up), a pocket left where
    each was (laid brick or stone walls).
  - **Shell holes**: rough holes blasted into the walls, some partway in, some right through.
  - **Rubble at the foot of the walls**: low heaps of fallen blocks against the walls, outside and in, and one
    under each shell hole.
- Every ruin comes out the same each time; anything left hanging after the damage is dropped.
- Saved in file format 92 (Forge3D 0.163 or later opens it).

## 0.44.0 Beta — Lean-to, sawtooth and dome roofs (2026-12-06)

- Three new **roof** shapes:
  - **Lean-to (one slope)**: falling to the front, its back standing up over the back wall.
  - **Sawtooth (north lights)**: teeth about 4.5 m across the depth, each a slope rising to the back and dropping
    upright there, the upright glazed (set-in glass with bars), the glass facing the back.
  - **Dome**: on a flat roof, round the middle of the biggest wing (or of a drawn outline), a finial on top. The
    pitch sets its shape: 45° a half sphere, steeper taller, shallower flatter.
- Choosing one sets a pitch that suits it (20° for a lean-to, 25° for a sawtooth, 45° for a dome); change it as
  you like.
- Coverings: plain, clay tiles, slates or corrugated metal on all three; thatch on a lean-to only (a sawtooth
  or dome in thatch is plain, with a note).
- A drawn outline's lean-to or sawtooth is hipped all round, with a note.
- Saved in file format 91 (Forge3D 0.162 or later opens it).

## 0.43.0 Beta — Tiles, slates and corrugated metal (2026-12-06)

- Three new roof **coverings**, for gable and hip roofs, a drawn outline's roof and the towers' cones:
  - **Clay tiles**: plain tiles in courses about 100 mm apart, each course lapping the one below, the joints
    between the tiles staggered course to course; half-round ridge tiles along the ridge.
  - **Slates**: bigger and thinner, at a 200 mm gauge, every slate a little different; a ridge capping.
  - **Corrugated metal**: sheets of 76 mm waves running down the slope, each sheet's foot lapping the one below;
    a rolled ridge flashing.
- Each has its own roof colour: terracotta, blue-grey, galvanised grey. "Plain (tiles or slates)" is now
  **Plain (smooth)**.
- Saved in file format 90 (Forge3D 0.161 or later opens it).

## 0.42.0 Beta — Dormers, porches and framed gables (2026-12-06)

- **Add Dormer**: click on a wall the roof slopes up from (a gable or hip roof). A gabled dormer stands out of the
  roof's slope there, its own roof running back into the roof, a window (with glazing bars and a sill) in its
  front. Its width and height are its window's; **Back from the wall** is how far back from the wall's face its
  front stands (0: on the wall's line). On a timber-framed house it has corner posts and a head rail. If it
  can't stand there (on a gable end, in thatch, too tall for the roof), it's left off and a note says why.
- **Porch**, for a door: a lean-to **hood on brackets**, or a **gabled porch on posts** (its roof kept under
  the eaves: no steeper than 35°, shallower if it must be).
- **Framed gables**: a timber-framed house's gable ends are framed walls (posts, a collar, timbers along the
  slopes), the roof running out over them as a thin verge.
- Saved in file format 89 (Forge3D 0.160 or later opens it).

## 0.41.0 Beta — Timber framing and jettied storeys (2026-12-05)

- **Timber framed**, a new wall material: smooth plaster with oak timbers standing proud of it. Each storey has a
  sole plate and a wall plate, posts (corner posts at the ends), a middle rail, and jambs, a head and a sill round
  each door and window, all on a low plinth. Its **Timber frame** settings:
  - **Pattern**: square panels; close studding (upright studs close together); braced (a brace in each end
    panel); crossed (a St Andrew's cross in each lower panel).
  - **Posts apart** (evened out along each wall); the **timber width** is under Timbers.
  - **Storey height**: the walls are framed in storeys as near this high as fit them.
  - **Jetty**: each storey above the first stands out this far past the one below, on the **front**, the
    **front and back**, or **all round**, with a bressumer along the floor and the joists' ends showing under
    it. The roof sits over the top storey, and doors and windows go on the storey they're in (click on the
    jettied face to place them there).
- **New Timber House** (on the ribbon): two storeys, the upper jettied over the front, braced, on a plinth, under
  a steep gable roof, with a door and windows on both storeys.
- A jettied building can't be split into Wall Panels (its storeys stand out over each other).
- Saved in file format 88 (Forge3D 0.159 or later opens it).

## 0.40.0 Beta — Hoarding and arrow-slit fixes (2026-12-05)

- **Hoardings' corners**: round a tower (or a building), the gallery's floor, front and roof now go right round
  in one piece, mitred at the corners: a square tower's roof is hipped, a round one's a cone. Before, each side's
  roof ran on past the corner and crossed the next, leaving open triangles.
- **Hoardings' roofs carried**: posts stand on the wall walk under the roof's high edge, on a plate along it;
  before, it hung in the air over the walk.
- **Hoardings on a curtain wall** are closed off at their ends, against the towers.
- **Arrow slits and other openings in laid stone or brick** (a keep's slits, between its square turrets): no
  longer partly or wholly covered over by stray triangles of the wall's face.

## 0.39.0 Beta — Keeps, machicolations and hoardings (2026-12-04)

- **New Keep** (on the ribbon): a castle's keep in the building designer: a square stone great tower, 13 m to
  its battlements, square turrets at its corners rising above them, arrow slits up its walls, a round-arched door
  at its foot, machicolated. Change anything as for any building.
- **Over the battlements** (buildings, under Battlements and towers; walls, under Castle):
  - **Machicolations**: a corbelled ledge standing out under the parapet, slots in its floor between the corbels.
  - **Hoardings**: a planked timber gallery built out round the parapet, on beams, under a lean-to roof.
  On a building's walls and its battlemented towers; on a curtain wall's outside (between its towers and
  gateways) and its towers.
- Saved in file format 87 (Forge3D 0.157 or later opens it).

## 0.38.0 Beta — Curtain walls (2026-12-04)

- A wall's new **Castle** settings:
  - **Towers at its corners and ends**: round or square, flat-topped, battlemented or roofed, as big as you set
    (automatically three times the wall's thickness, 3 m at least) and rising above the wall as far as you set:
    the curtain wall runs between them (they stand where the piers were).
  - **Stairs up its inside to the walk**: a flight of steps against its inside in each run with room for one.
  - **Buttresses on its outside**: stepped back twice as they rise, evenly along each run, clear of the towers
    and gateways.
  - **Its outside on the left of its line** (the right, as drawn, otherwise): where the buttresses go; the stairs
    go on the other side.
- Saved in file format 86 (Forge3D 0.156 or later opens it).

## 0.37.0 Beta — Tech tiles (2026-12-04)

- **New Tech Tile** (on the ribbon): a sci-fi tile in the terrain designer: 6 inches square, flat, deck-plated,
  grey; it joins like the other tiles (clips or magnets), at any size.
- **Surface**: **Deck plates** (square plates, seams, a rivet at each corner, some a hair higher), **Tread plate**
  (raised diamonds), **Grating** (a grid of slots), for tech tiles or any terrain.
- **Tech parts**, placed with a click like craters (and picked, dragged, sized the same way), each with a
  **Turn**: **Crate** (its panels set in), **Vent** (slots across its top), **Hatch** (round, a wheel on its lid),
  **Console** (a desk sloping up to the back), **Pylon** (a banded column), and **Pipe** (click its start and end:
  on supports, a flange at each end). **Scatter** puts **Tech parts** at random (a tech tile scatters only them).
- Saved in file format 85 (Forge3D 0.155 or later opens it).

## 0.36.0 Beta — Rivers, trenches and shell holes (2026-12-04)

- **Add River** (click where it starts and where it ends): a channel with a rounded bed and sloping banks, and
  water in it, level all along: a flat surface with ripples, to paint. Or tick **Rivers' water left out, for
  resin**: the channel stays open, dammed where it leaves the piece so the resin stays in.
- **Add Trench** (start and end; chain them for a zig-zag): deep, steep-sided, earth thrown up each side as a
  parapet. A trench needs a thick base (its depth and 2 mm more) or high ground to dig into.
- **Add Shell Hole**: a sharp crater, its rim thrown up ragged. **Scatter** puts **Shell holes** too, for a
  battlefield.
- Holes and trenches now dig to within 2 mm of the plate on thick bases (they stopped at 60% of the base before).
- Saved in file format 84 (Forge3D 0.154 or later opens it).

## 0.35.0 Beta — Printed sizes; bases that join (2026-12-04)

- **Printed width** and **Printed depth** in the terrain and base designer: a tile's or base's size as it's
  printed, on the plate. Setting them sets the real-world width and depth to match at the model scale (and the
  other way round), so a custom size is easy.
- **Bases and hexagons join too**: dog-bone clip slots or magnet holes on any piece with straight, plain sides
  (a rectangle, a square or a hexagon), so bases and hex tiles interlock. A side too short for the spacing gets
  one join in its middle; a piece too small for the slots or holes says so. Choosing a join on a round base turns
  it into a rectangle (and a bevelled edge plain).

## 0.34.0 Beta — Bases, and ground surfaces (2026-12-04)

- **New Base** (on the ribbon): a figure's or diorama's base, in the terrain designer: 32 mm round to start,
  bevelled, flat, grassed.
  - **Figure base size**: the usual sizes on the model, whatever the scale: round 25–60 mm, ovals 60 x 35 to
    170 x 105 mm, squares, rectangles, and **hexagons** 25–60 mm across their flats.
  - **Shape: Hexagon** for any terrain (points left and right).
  - **Magnet hole underneath, in the middle** (its size under Tiles).
- **Surface** (under Ground), for bases and terrain alike: **Grass** (close stubbly tufts), **Gravel**
  (pebbles), **Cobbles** (rounded setts), **Flagstones** (slabs in staggered rows), **Mud** (lumps, wheel ruts
  and puddles), each with its piece's size (real-world: as small as prints at the scale, at least). On joined
  tiles the surface fades out right at the edges, so tiles still meet level.
- Saved in file format 83 (Forge3D 0.152 or later opens it).

## 0.33.0 Beta — Terrain tiles that join (2026-12-04)

- **Tiles** in the terrain designer:
  - **Tile size**: 4, 6, 8, 10 or 12 inch squares on the plate (or your own size), the width and depth set to
    match at the model scale.
  - **Join**: **Dog-bone clips** (a slot under each edge, half in each tile; **Make Clips** adds a shape of
    clips to print, pressed into the slot under two tiles where they meet) or **Magnet holes underneath** (your
    magnets' size: to hold tiles to a steel sheet).
  - **Join every** (50.8 mm, 2 inches, to start): the joins are spaced along each edge about its middle, so two
    edges the same length (or whole numbers of the spacing, like 6 and 12 inch tiles) line up whichever way
    round.
  - Joining needs a rectangle base with plain edges and level edges (so the ground meets from tile to tile):
    choosing a join sets them, and makes the base thick enough for the slots (3 mm) or the magnets.
- Saved in file format 82 (Forge3D 0.151 or later opens it).

## 0.32.0 Beta — Wall Panels (2026-12-04)

- **Wall Panels** (on the ribbon under Split to Fit, and Edit > Wall Panels): the building picked (or its roof)
  is taken apart into its walls as flat panels, to print lying down with no supports and glue back together.
  - Each wall is cut from the next along the line where their corners meet (mitred), so the panels glue back
    square, the join on the corner's edge. Every shape works (L, T, U, courtyard, drawn with straight sides).
  - Each panel lies on its inside face, its outside (bricks or stones, frames, sills, arch stones) facing up,
    and is named for its wall ("Building (front wall)"...).
  - Towers, a floor and anything else inside are left as one piece of their own ("Building (inside)"), whole.
  - The panels, the rest and the building's roof and other pieces are laid out on the plates. One Undo puts the
    building back.
  - Not for log walls (their ends cross at the corners) or curved walls.
  - The panels are plain shapes: the building can't be changed once it's in panels (Undo first).

## 0.31.0 Beta — Split to Fit cuts in the right places (2026-12-04)

- **Buildings, fairy houses and walls are cut between their doors, windows, slits and gateways**, not through
  them: each cut keeps a little clear of every opening (its frame and arch stones too), and only goes through
  one when there's no other way to make the pieces fit. Level cuts on tall towers keep clear of them too.
- **Terrain is cut evenly into tiles** the same size, in straight lines, whatever's on it.
- The panel says which it's doing. Plan Again plans this way too; cuts you move are where you put them.

## 0.30.0 Beta — Split to Fit (2026-12-03)

- **Split to Fit** (on the ribbon, and Edit > Split to Fit): a shape too big for your printer is cut into pieces
  that fit, keyed with tapered pegs and matching holes so they glue back one way.
  - The cuts are planned first and shown as planes in the view: drag a plane (or use the panel) to move a cut,
    lean it, or let the cuts lean ("angled cuts"); the panel says whether every piece will fit.
  - A building's or fairy house's own pieces (its roof, a lid, moss, ivy) are cut along the same lines; picking
    the roof splits the house with it.
  - "Then lay the pieces out on plates" turns each piece onto a cut face or its flattest side and sets them out
    on as many plates as it takes (the extra plates are drawn beside the first).
  - The printer's size and the pegs are the ones set in Forge3D (Edit > Build Plate Size; Design > Split), as
    the plate already was. One Undo puts it all back.
  - The pieces are plain shapes: Change doesn't open them in a designer (Undo the split to change the design).

## 0.29.0 Beta — Doors joined on curved houses; no snail (2026-12-03)

- Specks left from cutting doors on curved houses are dropped.
- **Set-in doors are walled in all round.** Set at the wall's deepest point over it, a door on a round house
  (the pumpkin, the acorn, the teapot…) could end up inside the hollow half way up, joined to the wall only at
  its foot. The wall is now carried in round it, a frame's width thick, from the house's face to the door: a
  flat-sided recess with the door at the back of it, joined all round.
- A door set into the wall no longer cuts its recess on through the house: it went on past the wall and cut
  through a window beside it (the log's), leaving that window's frame and bars floating. The recess now stops
  just past the wall's face, and the log's default window is placed clear of its door.
- The snail-shell house is gone from the Kind list (one in an older file still opens as it was).

## 0.28.0 Beta — Flat fairy doors, set in or proud; the boot's door in its side (2026-12-03)

- A fairy house's **doors are flat** now, whatever the shape of the wall (they followed its curve).
- Each door has **Door: Set into the wall** (the default) or **Standing proud**:
  - Set in: its face at the wall's deepest point over the door, the wall cut back flat round it (a flat
    reveal), its frame flat round it.
  - Proud: standing out at the wall's farthest point, the wall built out flat behind it, the way in behind it.
- The **boot house's door** is in the side of its leg now, not the toe; its windows up the other side and at the
  back.

## 0.27.0 Beta — Draw a cottage's plan; thatch on drawn buildings (2026-12-03)

- **Plan: Drawn (your own outline)** for storybook cottages. Choosing it starts from the plan the cottage was
  (a round one becomes four quarter-circle walls), ready to reshape, or press **Draw Outline** to draw a new one.
  The same three ways to draw as buildings (**Corners**, **Corners and curves**, **Freehand**), the same
  reshaping: drag a corner's orange post, drag a wall's round handle to bend it, double-click a wall to put a
  corner in, Delete (or **Remove Corner**) to take one out. **Across** and **Deep** stretch it.
- Its walls follow the plan in any finish (fieldstone, stucco, brick), posts at its corners (not along a curved
  wall), steps to its door, a turret on the corner nearest the front left, its chimney where a wall meets it.
- Its **roof** in any of its styles — **Swooping shingles**, **Wavy thatch**, **Thatch** — over the whole plan,
  its faces meeting in hips and valleys; moss on it, and its lip, as on the others.
- **Thatch on a drawn building**: now thatched all round (it was plain in 0.26).
- Roofs over drawn outlines no longer leave a thin fin standing where three faces meet, and are as high as their
  faces reach (they could be cut flat on a shape with a sharp inside corner).

## 0.26.0 Beta — Draw a building's outline (2026-12-02)

- **Shape: Drawn (your own outline)**: a building in any shape you draw on the plate. Choosing it starts from the
  shape the building was (a rectangle, an L…), ready to reshape, or press **Draw Outline** to draw a new one.
- **Draw with** (your choice is remembered):
  - **Corners (straight walls)**: click each corner. They snap to a 100 mm grid and square with the last wall
    (and line up with the first corner); hold **Shift** to place one freely. Click the first corner again, or
    press **Enter**, to close it. **Esc** stops.
  - **Corners and curves**: the same, and every wall has a round handle in its middle: drag it to bend the wall
    into an arc (drag it back to the middle to straighten it).
  - **Freehand**: hold the left button down and draw round; let go and it's tidied into corners and walls.
- **Reshaping**: drag a corner's orange post to move it; **double-click a wall** to put a corner in there; pick a
  corner and press **Delete** (or **Remove Corner**) to take it out. Doors and windows stay on their walls.
  A change that would make the walls cross, or squeeze them too thin, isn't made.
- **Width** and **Depth** stretch a drawn outline.
- The walls follow it at any angle, in every material: bricks and blocks cut back at sharp corners, stone faces
  mitred, curved walls laid as short straight runs. Floors, playsets, doors, windows and towers work on it.
- Its **roof**: flat, or **hipped all round**, its faces meeting in hips and valleys wherever the walls turn
  (round a curved wall it's a cone). A gable roof on a drawn outline is made hipped (a note says so); thatch on a
  drawn outline is plain for now (it comes with the cottages' drawn outlines next).

## 0.25.0 Beta — Teapots, boots, pumpkins and acorns; leaf roofs, chimneys, ivy (2026-12-02)

- Four new kinds of fairy house (Kind):
  - **Teapot house**: a round-bellied pot with bands, a spout and a handle; its **Teapot lid** (a dome with a
    knob) lifts off.
  - **Boot house**: an old boot, its door in the toe, windows up its leg, laces up the front, a welt round its
    sole; its leg roofed (shingles, thatch, leaves) or left open.
  - **Pumpkin house**: ribbed; **Its own top (with its stalk)** is the lid.
  - **Acorn house**: its **Acorn cup**, scaly, with a stalk, is the lid.
- **Leaves**: a roof of overlapping pointed leaves, each with its midrib, for stumps, toadstools and the new kinds.
- **Extras** (every kind but the snail): **A chimney**, of **Stacked stones (crooked)** or **A pipe with a hat**
  (the cottage's chimney moved here, and has the style too); the lid is cut round it.
- **Add ivy**: vines climbing its walls from the ground, wandering and branching, with three-lobed leaves, kept
  clear of its doors and windows. **Ivy cover** sets how much (5–100 %). The ivy is its own shape ("… ivy",
  dark green), to colour or print apart.
- Every new roof is a lid with a lip, like the others.

## 0.24.0 Beta — Lids with lips; a stump open at the top (2026-12-02)

- A **tree stump** is open at the top now. Its **Roof**: **Flat top (tree rings)** (a lid, its rings of growth
  engraved on it), thatch, a mushroom cap, shingles, or **None (open at the top)**. Every one of them is a lid to
  lift off (unless "The roof its own shape" is unticked).
- A **toadstool** is open at the top too, under its cap.
- **Lips**: every roof that lifts off (a stump's, a toadstool's, a cottage's) has a lip under it, a ring just
  inside the walls' top, so it sits on firmly and can't slide or fall off. On a cottage it's cut round the
  chimney.
- A stump saved before with no roof (its flat top) opens with the flat top as a lid.

## 0.23.0 Beta — Moss its own piece (2026-12-02)

- A roof's **moss** is now its own shape ("… moss", green), sitting on the roof: colour it apart, or print it in
  another filament. The roof under it is as it was without moss.
- Lifting a roof off with its arrows takes its moss with it; moving the house takes both.
- A roof joined to its house still has its moss apart.

## 0.22.0 Beta — Moss on roofs; round fieldstone fixed (2026-12-02)

- **Add moss** (under Roof, for every roof a fairy house can have): rough, tufted patches of moss here and there
  on the roof, standing up from it and feathering out at their edges. **Moss cover** sets about how much of the
  roof they cover (5–100 %); **Variation** moves them about. The roof still lifts off clear.
- The **mossy mound** roof is gone (it looked like a blob, and didn't sit right on a rectangular cottage). A
  cottage saved with one opens with swooping shingles and moss over most of them.
- Fixed: a round cottage's fieldstone (and brick) came out as smeared streaks: its walls were made too coarsely
  round. They're now as fine as the flat walls'.

## 0.21.0 Beta — Storybook cottages (2026-12-01)

- **Storybook cottage**, a new kind in the fairy house designer: built, not grown.
  - **Plan**: a rectangle, an L (a wing at the front right), or round; **Deep** sets it front to back.
  - **Walls**: cobbled fieldstone (rounded stones of mixed sizes, deep joints), smooth stucco (gently bulging),
    or old brick; each wall leaning a little and bulging in its middle. **Timber posts at its corners**, splaying
    at their feet.
  - **Roof**: swooping shingles (thick, curling up at the eaves, sweeping to the ridge, its ends hipped and
    shaggy), wavy tiles (rippling, the ridge sagging, the eaves waving), a mossy mound (lumpy, coming down over
    the walls' tops), or thatch; **Overhang** sets how far the eaves reach. Its own piece to lift off; it lifts
    clear of everything under it.
  - **Extras**: a crooked chimney of stacked stones with a pot (the roof cut round it); a turret at the front
    left with its own pointed roof; curved steps up to the door (the floor inside raised to them); shutters
    either side of each window, with a window box of flowers under it.
  - Doors and windows go straight into the wall clicked on, facing out of it.

## 0.20.0 Beta — Fairy houses and thatched roofs (2026-12-01)

- **New Fairy House**: a designer for fairy and mythical houses, from real sizes at the model scale. **Kind**:
  - **Tree-stump house**: a hollowed stump, bark furrowed up it, roots spreading at its foot.
  - **Toadstool house**: a fat stem for walls, flared at its foot, under a spotted mushroom cap.
  - **Snail-shell house**: a spiral shell on a snail's foot (head and eye stalks), its round door in the
    shell's biggest turn.
  - **Hollow-log house**: a log on its side, bark along it, growth rings on its ends.
  - **Hill house (a gnome's)**: a grassy mound, a round door with stones round it.
- Each is hollow, with a floor. **Roof** (a stump's and a toadstool's): thatch, a mushroom cap (spots or none),
  scalloped shingles, or none (a stump's bare top shows its growth rings); its own piece to lift off, or joined.
- **Doors and windows**: Add Door or Add Window, then click on the house where it goes; click one to pick it,
  drag it to move it round and up. **Shape**: round, arched, or crooked (leaning, coming to a soft peak). A door
  stands on the floor, planked, set in its frame, with a knob; a window has a frame and bars across it (or none).
- **Variation** makes another of the same kind: its roots, bark, spots and grass differ.
- **Thatch** for buildings too: **Covering** (under Roof): Plain or Thatch, for gable and hip roofs and the
  towers' cones. Thick, laid in courses, rounded at the eaves and ridge, the straw running down the slope.

## 0.19.0 Beta — Floors at the foot; playset fixes (2026-12-01)

- **Floor** (under Walls): a floor inside the building at its foot, part of the walls (out to the open back, on a
  playset). **Floor material**: wood planks, stone flags, rough stone, fieldstone (crazy paving), brick, or smooth;
  the joints engraved in its top.
- Fixed: on a playset, a tower standing in a floor's way took a whole strip of the floor with it (everything in
  front of the tower, so the floor could slide past). Now the floor goes round the tower, only the tower's own
  part missing. The part in front of the tower is its own piece (**floorN-fill1**), which goes in first: in from
  behind beside the tower, then across into place. Its lip then rests on the floor's rebated edge when the floor
  slides in. (If there's no room beside the tower to bring it in, it's left out and a note says so.)
- Fixed: a tower standing on a playset's open back wall had a smooth band down it where the wall had joined it.
  The wall now comes off before the tower is joined on, so the tower's own stones show all round. A playset
  tower on the open back is cut cleanly too.

## 0.18.0 Beta — Windows without bars, a see-through view (2026-12-01)

- **Window** (a window's own setting): **Frame and bars (stiles and rails)** as before, **Frame, no bars** (the
  frame and sill), or **Just the opening** (a plain hole; arch stones, if it has them, sit straight round it).
- **View: Solid or See-through**, in the ribbon (and the View menu; Ctrl+T switches). See-through draws every
  shape half clear, to place a door or window by what's inside or behind. It's remembered.
- Fixed: on a playset, clicking where the back wall would be put a window on it, though it isn't there. Clicks now
  go through the open back, onto the inside of the walls left (the front wall's, say), and a playset tower's open
  half can't be clicked either. A door or window already on the back wall stays in the list but isn't made, and
  comes back if the back is closed again.

## 0.17.0 Beta — Playsets, and moving shapes (2026-12-01)

- **Move**: pick a shape (in Objects, or click it in the view) and drag one of its arrows to move it along X, Y or Z.
  A building, wall or fence takes its own pieces with it (roof, floors, portcullis, drawbridge); a piece picked on
  its own moves alone, so a floor can be slid or lifted out to see it fits. Undo puts it back. Changing a building
  puts its pieces back where they belong.
- **Open back (playset)**, for a building (under Walls): the walls facing the back are left off, so it can be played
  with from behind, like a toy castle. A floor at each **Storey height** (3 m to start; the walls need to be at
  least a storey and a half high), each its own piece, slides in from the back onto ledges along the walls left
  (stepped underneath, to print). A tower standing in the way of a floor sliding in keeps that part of the floor
  clear. The roof stays a lid.
- **Open back (playset)**, for each hollow tower: its back half is cut away down the middle (its top too).
  - Drop-in floors become half floors that slide in from behind onto ledges.
  - Its ladders stop just under the hatch above, so the floors can slide past them.
  - A spiral stair can't go round a half tower: it goes back and forth along the front half instead, one flight
    a storey, and the floors stand on legs beside it.
- Building and tower playsets are separate choices; a playset building's towers stay whole unless they're set to
  open too.

## 0.16.0 Beta — Hollow towers (2026-12-01)

- **Hollow** (a tower's own setting, in the building's designer under Towers): the tower is a shell, its wall as
  thick as the building's, open at the top. Its doors, windows and slits go right through, and slits get their
  splayed embrasures inside. Where the tower stands over the building, its inside opens into the building's.
- **Floors**, each tower's choice:
  - **Open to the top**: nothing inside but the way up, if it's a spiral.
  - **Drop-in floors (on legs)**: a planked floor at each storey (**Storey height**, 3 m to start) and one at the
    walkway, each its own piece. A floor stands on legs on the one below (the lowest on the tower's foot), and is
    a little smaller than the inside, so it drops in from the top past everything; stack them in order.
- **Between floors**, each tower's choice:
  - **Spiral stair**: steps up round the inside wall, from the foot to the top, built into the tower. The floors
    sit in the stair's well.
  - **Ladders through hatches**: each floor has a hatch, on one side and the next floor's on the other; the
    ladder up stands on each floor (the first on the foot) and comes with it.
  - **Hatches only**: the hatches without ladders.
- A hollow tower's conical or pyramid **top** is its own piece, to lift off and look in.

## 0.15.1 Beta — Battlements, portcullis slots and snap-in pegs fixed (2026-12-01)

- Fixed: **battlements** on a free-standing wall (and a gate block) were cut badly, leaving slivers and odd
  triangles in the crenels and on the wall's face. The wall is solid: each crenel was cut from both of its faces,
  and the two cuts, overlapping, were joined as if they couldn't. Overlapping cuts are joined properly now,
  everywhere.
- Fixed: a **separate portcullis** couldn't come out of its slot. The slot stopped just above the wall's top: a
  wall gate's coping (or battlements), or a building's roof, closed it over. The slot now runs up through all of
  them, so the portcullis slides up and out of the top.
- Changed: **snap-in pegs** drop in from above now. Each of the wall's sockets is a slot open at the top: funnelled
  in, then 0.3 mm narrower than the peg just above its round hole. Lower the bridge's near edge onto the knuckles
  and press: the pegs click past the narrowing (the knuckle's sides give 0.15 mm each) and turn in the holes.
  Before, they went into closed round sockets end-on, so a knuckle had to be bent aside to fit one.

## 0.15.0 Beta — Gateways in free-standing walls (2026-11-30)

- **Add Gateway** in a wall's designer (New Wall or Fence, Kind: Wall, **Gateways**): click on the wall where it
  goes. It stands in a block of its own, a little thicker than the wall and as high as the gateway needs (taller
  than a garden wall), with the wall's own coping or battlements. The wall's piers stand clear of it.
- Each gateway has everything a building's has: **Top** (flat, round, pointed or segmental arch), **arch stones**,
  **portcullis** (raised, lowered or its own sliding piece), **drawbridge** (down, up or hinged on filament, a
  printed pin or snap-in pegs) and **chains**. **Its front on the line's other side** turns it round: the
  drawbridge lies out on the line's right as you go from point to point, or ticked, its left.
- Width, Height and **Along the run** (its middle, from the run's start) to set it exactly. A gateway stays within
  its run; taking a point out takes away the gateways on the runs that go with it.
- A wall's separate pieces (portcullis, drawbridge, pin) are added and changed with it, as a building's are.

## 0.14.0 Beta — Drawbridges (2026-11-30)

- **Drawbridge** on a gateway (on a building's wall): a planked bridge as long as the gateway is tall and a little
  wider, hinged at its foot.
  - **Down (fixed)**: lying out in front. **Up (fixed)**: closing the gateway, against the wall.
  - **Its own piece (hinged)**, added as "<name> drawbridge", to raise and lower after printing. Its knuckle runs
    along its near edge between two on the wall (on brackets into the jambs). It's as thick as its knuckle, so it
    swings up clear of the wall. **Hinge:**
    - **Hole for 1.75 mm filament (or wire)**: a 2.1 mm hole right through; push a length through as the pin.
    - **Printed pin**: a 2.8 mm hole and a 2.4 mm pin with a head, added as "<name> pin".
    - **Snap-in pegs**: pegs on the bridge's ends that clip into sockets in the wall's knuckles.
  - Between towers (a gatehouse's), the bridge stops just short of them and the pin goes into the towers.
- **Chains:** none; **holes for real chain or thread** (through the bridge's far corners and the wall above the
  gateway); or **modelled links** from the wall to the bridge (fixed bridges only: on a separate one you get
  holes, and a note says so).
- The hinge's and slot's clearances are in printed millimetres (0.3 mm), whatever the scale.

## 0.13.1 Beta — Clear passages through rough stone (2026-11-30)

- Fixed: a gateway's passage right through a rough-hewn stone or fieldstone building left bits of the back wall's
  stone face in the hole at its far end (the stones stand out further than the gateway's hole reached). The
  gateway now cuts well clear of both walls' faces.

## 0.13.0 Beta — Gateways, portcullises and gatehouses (2026-11-30)

- **Add Gateway**: a big way in from the ground (3000 mm wide to start, round-arched with arch stones), on a
  building's wall. Kind: Gateway on any opening too.
- **Passage right through** (a tick box): a vaulted passage straight through the building to the wall
  opposite, which it opens too. Into a courtyard it's just the gateway.
- **Portcullis**: none; **raised** or **lowered**, fixed in the gateway (spiked bars, held in the jambs and
  under the arch); or **its own piece** in a slot cut up through the wall's top, to drop in and slide up and down
  after printing. It's added as "<name> portcullis" beside the building, and goes with it when it's changed.
- **Make a Gatehouse**: starts the building again as a gatehouse: a 6 x 5 m stone block, 4.5 m high, with
  battlements, a gateway right through it (portcullis lowered) and round towers at its front corners. Change
  any of it after.
- A building can have pieces of its own besides its roof (the portcullis now; a drawbridge next).

## 0.12.1 Beta — Stone corners; no corner post through a tower (2026-11-30)

- **Rough-hewn stone and fieldstone corners are stone now.** Each wall's stone face used to end in a flat cut
  where it passed the corner, leaving a smooth, flat strip down every outside corner (buildings and square
  towers). Corners are now built of **quoins**: squared, rock-faced corner stones, long and short by turns on
  each side, as real stone walls are. The two faces meet on a mitre, so the stones and their joints carry round
  the corner.

- Fixed: a corner's orange post (there to drag the footprint by) showed under a tower standing on that corner, and
  stuck up through the tower's top when the roof was pitched. A corner a tower stands on now has no post; drag the
  tower there instead. (The posts were never part of the building that's added.)
- To do: slicing to fit the printer, for buildings and terrain several times the bed's size.

## 0.12.0 Beta — Doors, windows and slits on towers (2026-11-30)

- **Add Door, Add Window and Add Slit work on towers** too: click a tower's outside. Every choice is there (the
  kind, the arched top, the arch stones). The list says which tower ("Window (round), tower 1, ...").
- On a **round tower** the frame, sill and arch stones follow its curve. On a **square tower** an opening stays
  on one side, clear of the corners.
- Towers are solid, so an opening in one is set back into it as deep as the tower's wall (it prints with no
  hollow inside). A slit there has no inside embrasure.
- Drag an opening round its tower. It moves with the tower when you drag the tower. **Remove Tower** takes its
  openings with it.

## 0.11.0 Beta — Arched doors and windows, arrow slits (2026-11-29)

- **Top** for every door, window and slit: **flat** (a lintel), a **round arch**, a **pointed (Gothic) arch** or a
  **segmental (shallow) arch**. Its height is to the top of the arch; a squat opening's arch is flattened to fit.
  The frame (and a door's leaf) follows the arch.
- **Arch stones** (a tick box on each opening): wedge stones (voussoirs) fanned round its top with a keystone in
  the middle, standing a little proud of the wall, their joints as wide as the mortar (or the smallest detail).
  Over a flat top they splay out like a jack arch. Kept under the wall's top.
- **Add Slit** puts an **arrow slit** in a wall: narrow outside, splayed wide inside (an embrasure to shoot from).
  **Kind** (each opening) turns it into a **cross slit** (a bar across it), a window or a door, and back.
- Fixed: the arrow slit's placing no longer gets mixed up with Add Tower.

## 0.10.0 Beta — More trees, alien ones, and hedges (2026-11-29)

- **New tree kinds:** **weeping willow** (arching branches with long hanging strands), **birch** (a slender
  trunk, light open crown), **cypress** (a tall narrow column), **fruit tree** (a short trunk, broad round crown,
  with **fruit hanging from it** — untick for none) and **bush** (stems from the ground, foliage heaped over them;
  no roots).
- **Alien trees**, in four styles (Alien style, its label just above it): **Pods** (stalks with bulbs),
  **Spiral** (a corkscrew trunk with discs), **Tendrils** (curling arms ending in beads) and **Giant mushroom**
  (a cap on a stem, little ones round its foot). Shown purple (the mushroom reddish-brown).
- **Hedges** (New Wall or Fence, Kind: Hedge): foliage along the line you click, its width and height;
  **clipped neat** (flat sides and top) or, unticked, **grown wild**. Shown green.
- A wall or fence's preview is now in its own colour (the wall's material, the fence's wood or wire, the hedge's
  green), as it is once added.

## 0.9.0 Beta — Walls and fences (2026-11-28)

- **New Wall or Fence** (Scenery tab): click on the plate where it starts and at each corner; drag a corner's
  post to move it; click one and press Delete to take it out; Remove Last Point, Clear Points; join the last
  point back to the first for a loop.
- **Wall**: a free-standing wall in brick, stone blocks, rough-hewn stone or fieldstone (laid on both faces),
  its thickness, stone or brick sizes and mortar; **piers** at the corners and ends and along it (how far apart),
  **coping** along its top, or **battlements** for a castle's curtain wall.
- **Fences**: **picket** (pointed pickets on two rails), **post and rail** (rails: 1 to 8), **wattle** (rods
  woven round stakes), **chain-link** (a diamond mesh on round posts, under a top rail) and **barbed wire**
  (strands with barbs; 1 to 8). Posts no further apart than you set; a thin strip under it to stand it up and print
  it flat (optional).
- Parts too thin to print (rails, pickets, rods, wire) are thickened to 2.5 x the smallest detail (at least
  0.8 mm), and a chain-link mesh too fine to print is drawn coarser; the panel says so.
- **Change** (or double-click in Objects) changes walls and fences too; changing the model scale remakes them.

## 0.8.2 Beta — Crenels stop at towers (2026-11-28)

- Fixed: with battlements on the building, its crenels were cut right through any tower standing on the walls,
  leaving holes in the tower at the battlements' height. They now stop at the tower's face.

## 0.8.1 Beta — Towers in their own material (2026-11-27)

- **Tower material** (a picked tower's settings): **Same as the building**, or any wall material of its own
  (brick, stone blocks, logs, planks, rough-hewn stone, fieldstone), in that material's usual sizes. A brick hall
  can have a fieldstone tower. (The tower is still part of the building's shape, so one colour on screen.)
- Fixed: a round tower on a rough-hewn stone or fieldstone building was laid in plain blocks. Its stones now go
  round it like the walls': irregular fieldstones, or rough courses, meeting all the way round.

## 0.8.0 Beta — Battlements and towers (2026-11-27)

- **Battlements** (Building, "Battlements and towers"): the walls carried up past the roof as a parapet,
  notched with crenels between merlons, a merlon at every corner. Parapet height, merlon and crenel widths
  (the crenels stretched a little to fit each wall). The roof sits inside the parapet (a walkway), on any
  building shape and in any material.
- **Towers**: **Add Tower**, then click a corner's post or a wall: the tower goes there, astride the wall or on
  the corner (near enough snaps). Drag a tower to move it (it snaps again; away from the building it stands on
  its own). Click one to pick it: **Round** or **Square**, how wide across, how high, and its **Top**: flat,
  battlements, or a roof (a cone on a round tower, a pyramid on a square one). Remove Tower, or Delete.
  - Laid in the building's material: bricks and blocks round a round tower course by course; rough stone and
    fieldstone too; log and plank buildings get plain towers.
  - The building's roof is cut round the towers; their roofs go with the building's roof (and lift off with it).

## 0.7.1 Beta — The model scale, followed (2026-11-27)

- Fixed: changing the **Model scale** while designing a building, rock, terrain piece or tree did nothing to it.
  Now it's made again at the new scale at once (sizes are real-world, so it gets bigger or smaller on the plate),
  with any notes for that scale (bricks too small to print, and so on); the status bar says so.
- Changing the scale with scenery already made at another scale asks whether to remake it at the new one: Yes
  remakes each piece where it stands (one Undo takes it all back; any that can't be made at that scale are
  listed and stay as they were); No leaves them as they are, and only new scenery uses the new scale.

## 0.7.0 Beta — Rough stone walls (2026-11-27)

- Two new wall materials:
  - **Rough-hewn stone**: roughly squared, rock-faced stones in courses of varying height, each stone a different
    length, standing out of the mortar with a rough, domed face.
  - **Fieldstone (irregular)**: rounded stones of every shape in wide mortar lines, like a "giraffe" stone house.
    One size sets them (the average stone's).
  - Both with mortar (set back) or laid dry; another stone pattern with each building's number; any building
    shape; doors and windows cut through as usual. Mortar lines too fine to print are widened; stones too small
    to print at the scale give plain walls (with a note).
- The building's preview shows its material's colour (it was always brick red).

## 0.6.0 Beta — Building shapes (2026-11-26)

- **Shape** (Building, under Walls): **Rectangle**, **L-shape**, **T-shape**, **U-shape** or **Courtyard** (wings
  all round an open middle). The walls follow the shape, joined at every corner: bricks bonded round outside
  corners, logs crossing, planks with corner boards.
  - Each shape's wings have their own sizes (an L's front wing depth and side wing width, a T's stem, a U's arms, a
    courtyard's wings), kept buildable: each wing at least 2.5 walls thick, an open middle at least 500 mm.
  - **Drag the orange posts** at the footprint's corners in the view: the outside ones size the building, the
    inside ones its wings.
  - Each wing gets its own roof (flat, gable or hip), joined where they meet.
  - Doors and windows go on any wall, a courtyard's inner walls too; the list names the wall ("left (6)",
    "inner front (7)"). Changing the shape takes the doors and windows off (its walls are others).

## 0.5.0 Beta — Trees (2026-11-26)

- **New Tree** (Scenery tab): a tree from real-world sizes, made at the model scale.
  - Kinds: **Broadleaf** (spreading branches, a rounded crown), **Conifer** (a straight trunk, tiers of drooping
    branches, a cone), **Dead tree** (bare, gnarled branches, some broken off) and **Palm** (a curved trunk,
    arching fronds).
  - Height, crown width, trunk diameter; **Branches** (how many; a conifer's tiers, a palm's fronds); **Lean**.
  - **Leaves**: lumpy foliage clumps, made to print (untick for a bare tree); **Foliage** sets how full they are.
  - It stands on flared roots, cut flat. Branches too thin to print are thickened to 2.5 times the smallest
    detail (at least 0.8 mm), so the thinnest twigs are a little heavy at small scales.
  - A new tree (or another kind) is sized to fit under your printer.
  - **New Shape**: another of the same kind and size; its **Number** makes the same one again.
- **Change** (or double-click in Objects) now changes trees too.

## 0.4.0 Beta — Terrain (2026-11-26)

- **New Terrain** (Scenery tab): a terrain piece from real-world sizes, made at the model scale.
  - **Base**: a rectangle, or round or oval; width and depth; base thickness; a plain edge or a bevelled one (a
    sloped plinth, how far it slopes in).
  - **Ground**: rolling hills (height and size), roughness; **Level at the edges** so pieces put side by side meet
    at the same height. **New Hills** for others; their **Number** makes the same ones again.
  - **Craters** (a bowl with a raised rim), **crags** (rock outcrops pushed up through the ground) and **paths**
    (a flattened track, sunk a little, its banks sloping off). **Add Crater** or **Add Crag**, then click on the
    ground; **Add Path**, then click where it starts and where it ends. Click one to pick it; drag it to move it
    (a path's end, near it); set its size on the right; Remove (or Delete).
  - **Scatter**: so many craters, crags and paths at random (again for other places); the ones you placed or
    changed stay. **Clear Scattered** takes the scattered ones out.
  - It shows at once roughly, then in full a moment later.
- **Change** (or double-click in Objects) now changes terrain too.

## 0.3.0 Beta — Rocks and boulders (2026-11-26)

- **New Rock** (Scenery tab): design a rock from real-world sizes, made at the model scale.
  - Kinds: **Boulder** (rounded and worn), **Crag** (broken rock: flat faces, sharp edges), **Slab** (a flat stone)
    and **Pile of rocks** (2 to 40 rocks heaped together, the big ones lower and in the middle).
  - Length, width and height; **Roughness** (from smooth to lumpy and pitted); **Layers** (bedding lines across
    it, as in sandstone or shale) and how far apart they are.
  - **Sunk into the ground**: its base cut flat that far up, so it sits on the ground (and prints flat).
  - **New Shape**: another rock of the same kind and size. Its **Number** makes the same one again.
  - **Smallest detail**: no finer surface is made than your printer can print.
  - It shows at once roughly, then in full a moment later.
- **Change** (was Change Building), or double-click in Objects: changes the picked building or rock, made again
  where it is. Undo takes it back.
- Fixed: changing a building kept its old settings in the file, so changing it a second time (or after opening the
  file) started from the first ones.

## 0.2.0 Beta — Building designer (2026-11-26)

- **New Building** (Scenery tab): design a building from real-world sizes, made at the model scale.
  - **Walls** of **Brick** (a standard 194 x 92 x 57 mm brick, running bond, the corners bonded), **Stone blocks**
    (courses of blocks of varied lengths), **Logs** (stacked round logs, their ends crossing past the corners) or
    **Wood planks** (clapboard on a plain wall, with corner boards). Width, depth, wall height and thickness.
  - **Mortar** (bricks and blocks): the units spaced by the joint, the mortar set back from the face; or laid
    without, the joints shown as fine lines.
  - **Roof**: none, flat, gable (the ridge along the longer side) or hip; pitch and overhang; its own shape (it
    lifts off) or joined to the walls.
  - **Doors and windows**: Add Door or Add Window, then click on a wall; drag one to move it (even round a corner);
    set its width, height and sill on the right; Remove (or Delete). Frames, a window's sill and glazing bars, a
    door's leaf. They're kept clear of the corners and of each other.
  - **Smallest detail** your printer makes: mortar finer than it is widened (and you're told); bricks, blocks, logs
    or planks too small to print leave the walls plain.
  - It shows at once in a plain version, then in full a moment later.
- **Change Building** (or double-click it in Objects): every setting, doors and windows included, can be changed
  and the building made again where it is. Undo takes it back.
- Objects: click a shape to pick it; Edit → Delete removes it.

## 0.1.0 Beta — Groundwork (not released on its own)

- The companion app to Forge3D, for scenery: buildings, trees, rocks and terrain (coming next).
- Opens, shows, saves and exports Forge3D's .f3d models (they open in either app), with the same 3D view and
  view cube, and the printer plate set in Forge3D.
- **Model scale** on the Scenery tab: the scale the scenery tools will build to (1:6 to 1:220, 1:60 among them, or
  your own, like 1:76 or 1:87.1). Remembered.
- Light and dark themes (shared with Forge3D), Check for Updates (Scenery's own releases only).
