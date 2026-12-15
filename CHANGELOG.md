# Changelog

## 0.197.0 Beta — Slice 190: Import from LDraw (2026-12-15)

- **Import from LDraw** (Build → File, the File menu, or drop the file on the window): brick models from LeoCAD,
  BrickLink Studio, LDCad, MLCad and the like, **at real brick size**. LDraw measures in LDraw units, studs 20
  units apart; they come in as millimetres (1 unit = 0.4 mm: a stud 8 mm from the next, a brick 9.6 mm tall),
  standing up the right way and facing front.
  - **.ldr** and **.dat** models, and **.mpd** files with their submodels (each placed and turned as in the model).
  - An LDraw model names its parts rather than holding their shapes: they're taken from the **LDraw parts library**,
    a folder (ldraw.org's complete.zip, unzipped), the zip itself, or **LeoCAD's library.bin**. Forge3D looks for it
    (LDRAWDIR, the usual folders, LeoCAD's), and remembers the one you choose.
  - **Make:** each part its own shape, named and coloured as in the model (LDraw's colours), or the whole model as
    one shape.
  - Parts the library doesn't have are listed and left out.
  - An **OBJ exported from LeoCAD**: its units (LDraw units, or millimetres) and which way is up.
- LDraw parts are made to be drawn, not printed: before printing a model of several parts, Merge them, and Make
  Solid if it has gaps.

## 0.196.0 Beta — Slice 189: Mega-Style Figure (2026-12-15)

- **Mega-Style Figure** (Figure Design → Figure): a new blank figure (a buck) to sculpt on, in the build of Mega
  Construx's 50 mm figures and taking their joints, so its pieces and theirs mix. Pick **Heroic** (muscular, like
  the Masters of the Universe line) or **Realistic** (like the Halo and Call of Duty figures), and the height.
  It's made standing on the plate, put together, as 18 separate pieces:
  - **Head**, with a socket that snaps onto the neck's ball.
  - **Torso**: the neck's ball up on a stalk, a round cup in each shoulder with the arm connector's hole in its
    middle, a hole in the back for accessories, and a flat bottom with a hole for the T connector's peg.
  - **T connector** (shaped like Mega's): a ribbed peg up into the torso, a collar, a stem down between the
    thighs, and the hips' balls out to each side at its foot.
  - **Waist**: sits on the T connector's collar and is free on its peg, so the torso and the legs move freely.
  - **Thighs**, that snap onto the hips' balls from the inside, round on top so they swing under the waist, with
    a hole through the knee for the lower leg's peg (a hinge).
  - **Lower legs**, each with its half of the knee on the outside and a peg from it in through the
    thigh (the two legs' pegs face each other on the inside), and a hole under the foot for a brick stud.
  - **Arms** of five pieces each: an upper arm, a lower arm, a hand (like Mega's: the fingers curled round into a
    C, grooved between them, open underneath a little narrower than the grip so a brick weapon snaps in), and
    a shoulder and an elbow connector like Mega's (a domed button with a ribbed peg on its face and one from its
    edge). At the shoulder the connector's edge peg goes into the torso's cup and its face peg forward into the
    upper arm's round top, its dome at the back of the arm: the arm swings forward and back and out to the side.
    At the elbow the connector is on the inside of the arm: the elbow bends and the forearm turns. The wrist
    turns.
- The joints are measured off a real Mega Construx figure, and each is a setting:
  - **Neck**: a 4.0 mm ball (4.2 mm socket in the head).
  - **T connector**: 14.3 mm long; 4.18 mm hip balls, 11.16 mm across their outsides, on a 2.65 mm bar; a 3.1 mm
    peg with a 3.5 mm collar 2.6 mm below its tip, which clicks into a groove in the torso's hole.
  - **Arm connectors** (the same piece at the shoulder and the elbow): 2.1 mm pegs. The one into the torso (or
    forearm) is 4.5 mm long with a 2.5 mm collar 2.8 mm from its tip; the one into the upper arm is 3.2 mm long
    with a 2.6 mm collar right at its tip. Each hole has a groove for its collar.
  - A 3.18 mm hand grip and back hole (a standard 3 mm brick peg), a 5 mm stud hole under each foot, and an extra
    fit for your printer. **Mega's Sizes** puts them back. They stay these sizes at any height.
- Its look follows a real figure: a big chest and back, a belt over briefs at the front and a seat at the back,
  cuffs at the wrists, the shoulder cup centred on the connector with a rim so the upper arm swings clear.

## 0.195.0 Beta — Slice 188: less memory for big shapes (2026-12-13)

- **A big combined shape on its own takes much less memory**: a shape made with a large scan (more than 250,000
  triangles) that isn't part of anything else is now kept as just its triangles, about a tenth of the memory of
  the mesh engine's working copy. It's drawn, measured, saved and exported straight from them. With a
  2.7 million triangle scan merged with a box, that's about 400–450 MB less (Forge3D used about 2.2 GB with it
  open, now about 1.9 GB on the test machine).
- Moving or changing its parts is no slower: the parts keep their working copies, so it's made again as quickly
  as before.
- Combining it with something else, posing it, or similar makes its working copy again the first time (a few
  seconds for a very big scan), and keeps it while it's needed.

## 0.194.0 Beta — Slice 187: Brick Figure: long hair clear of the arms (2026-12-13)

- **Long brick hair keeps clear of the arms all the way round**: with Let it hang below the head, there's no hair
  anywhere an arm goes as it turns (with the fit), so the arms swing freely past hair hanging over the
  shoulders. It only kept clear of the arms' tops before, so hair hanging beside an arm could stop it, or even
  go into it.

## 0.193.0 Beta — Slice 186: Brick Figure: long hair on the brick head (2026-12-13)

- **Let it hang below the head (long hair)**, in Hair or headgear: the hair piece keeps the hair painted below the
  head, past the shoulders, as on the figure (as the own head's long hair does). It's clear of the torso and the
  tops of the arms by the fit, and never goes through the plate. Off, the hair stops at the head as before.
- The hair piece is meshed only as big as it is (long hair made it a much bigger box), as fine as the head's
  unless it's very long.

## 0.192.0 Beta — Slice 185: Brick Figure: the hair as a piece for the brick head (2026-12-13)

- **Hair or headgear** (with a standard brick head): tick **Make the hair (or hat) a piece that fits on the head**,
  then **Paint the Hair...** over the figure's hair or hat. It's made as a piece of its own, **Hair**, sitting on the
  brick head as the toys' hair does:
  - its shape as on the figure, scaled up evenly (the same every way, so it keeps its shape) until it covers
    the brick head, even if that makes it bigger than the face's scale;
  - at least 0.8 mm thick over the head (thicker where the figure's hair was thin over it);
  - hollow inside to the head's shape with the fit all round, and gripping the head's stud snugly;
  - nothing below the head (hair hanging past the neck is cut off there).
- The hair goes where the face says the head is, so a fringe sits over the brows as on the figure.

## 0.191.0 Beta — Slice 184: Brick Figure: the face as it is (2026-12-12)

- **The face goes on the brick head as it is**: its depth in proportion to its size (the nose as proud as it
  really is), not pressed flat to its features, which changed who it was. On the round head the face's own
  curve across goes round the head's, so the head stays a cylinder and the face stands out of it; on the flat
  front it's on the flat as it is, standing out past the round if it's that proud (it was cut off flat there),
  and made up to a quarter wider to reach the flat's edges.
- Its edge meets the head's surface by itself; then: **Face depth** (100%: as it is; less or more), **Set into the
  head by** (0: the whole face sunk in that much) and **Stands out at most** (No limit at first; set it and what
  would stand out further is pressed in, not cut off).

## 0.190.0 Beta — Slice 183: Brick Figure: a standard brick head with the figure's face (2026-12-12)

- **Head:** the figure's own head (as before), or **a standard brick head with the face transplanted**: the toys'
  head (10.11 across, 9.74 tall, its edges R1.75, a hollow stud on top, 2.00 tall, its wall 0.90, for the toys'
  hair and hats; the collar 6.52 × 1.21 under it, its socket on the neck's post), with the figure's face either
  **wrapped round its front** or **on a flat front**. Pick per figure.
- **The face**, chosen by **painting over it** (eyes, nose, mouth, chin: made as wide as the head's face) or by
  **clicking its eyes and chin** (an oval from over the brows to under the chin, the eyes set the toys' apart).
- Its features are kept, its curve round the head left to the head's own roundness: what rises (nose, brows,
  lips) **stands out of the head at most** so far (0.8 mm at first: the toys' hair and hats fit over that), what
  sinks (eye sockets, the mouth's corners) goes **into the head** so far (0.6 mm); the deepest are pressed most,
  so they're kept, not cut flat. It's eased into the head at its edge. Both are set per figure.

## 0.189.0 Beta — Slice 182: Brick Figure: the toys' own proportions, hips their own part (2026-12-12)

- **The hips are their own part**, as the toys': a band under the torso (14.60 wide, 7.85 deep, 2.15 tall) with
  two 8-sided posts on top (4.80 across, 4.75 tall, 8 mm apart, hollow) that push up into sockets in the
  torso's underside, and under it the web and the axle (2.32 across) the legs turn on. The legs are cut back at
  their tops round the web (1.35 wide, wider than the gap between them), as the toys'.
- **The toys' own proportions**, from their drawing, at their own size: **41.83 mm** to the top of the head's
  stud (it was 41 mm, with legs 3 mm too long and the head 2 mm too short). Legs 13.96 tall, 15.15 wide, 7.83
  deep, 0.81 apart, their tops round (R3.54) about the axle; the torso 12.77 tall, 15.44 wide at the waist and
  11 at the shoulders, 8 deep; the arms' holes the toys' R1.96 (the arms' clips sized from them); the head's
  collar 6.52 × 1.21 and the face 10.11 across; the rest of the height (12.95) the head's. A figure last made
  at the old standard 41 mm opens at 41.83. Standard Size is 41.83 mm; the height has two decimals.
- The stud holes in the backs of the legs go from the hips: the upper one just under them, the lower 8 mm down.

## 0.188.0 Beta — Slice 181: Brick Figure: the arms clip in (2026-12-11)

- **The arms clip into the torso** so they stay in: each arm's peg has a rim at its tip, 0.1 mm bigger all round
  than the hole's mouth (sloped up to, so it goes in), and is split along its length by a 0.2 mm upright slit,
  so its two halves squeeze together through the mouth. Inside, the hole is 0.2 mm wider than its mouth, so the
  rim springs out behind it. Sized from the hole (the peg and the Fit), so it clips at any Fit. Made exactly,
  finer than the rest of the body.

## 0.187.0 Beta — Slice 180: Brick Figure: stud holes in the legs (2026-12-11)

- **Stud holes, as the toys' legs have**: one up into each foot from underneath, and two in the back of each
  leg, one over the other (the lower one's middle 4.2 mm up, the upper one just under the hips), all a stud's
  pitch (8 mm) apart, so the figure stands on bricks and against a wall of studs. The backs of the legs are flat
  with them (no step above the heel). 5 mm across and 1.9 mm deep (the toys' studs are 4.8 across, 1.7 tall),
  at any height, as the neck's post.
  **Stud holes (feet, backs of legs)** under Body sets their size; None leaves them out. Below about 38 mm tall
  the legs are too narrow for 5 mm holes: you're told so.

## 0.186.0 Beta — Slice 179: lighter and quicker (2026-12-11)

- **Moving a part inside a combined shape** no longer works the whole shape out again at every move of the
  mouse (with a big scan in it, a second or more and up to 2 GB each time): while it's dragged, the part is
  shown see-through in orange where it's going, and the shape's made again once, when it's let go. Resizing a
  part waits until the mouse rests.
- **Less memory for every shape shown**: shapes that aren't painted or masked no longer carry two buffers of
  zeros as big as the shape on the graphics card (20 bytes a point, and as much again while they were made).
- **Smooth is much quicker** on shapes made of parts that touch (a sphere Extruded Down took nearly two
  minutes; now under a second): the points where they meet were joined into a fold that the evening-out piled
  triangles up at. Evening out triangles (Smooth, sculpting) finds its way back to the surface faster too.
- The Windows build runs its tests four at a time.

## 0.185.0 Beta — Slice 178: Make Solid; long hair kept solid (2026-12-11)

- **Make Solid** (Sculpt tab, Whole Shape): fills in a hollow scan, whether the inside's closed or open underneath
  like a bust's, or a scan that's just an open surface, so it's solid all through for cutting into parts and
  slicing. A shape that was already a solid keeps its own surface exactly, with the inside filled right up to
  its inner walls; an open surface is made again, closed (at about 0.5% of its size). In Properties: **Seal gaps
  up to** (holes and gaps up to that wide are closed first; Automatic: only fine cracks) and **Fill what's open
  underneath** (on: a hollow that's closed all round and above, open only at the bottom, is filled; a cup the
  right way up never is). It's a step in the shape's history: "Make it hollow again" takes it off.
- **Brick Figure's long hair is solid**: the hair painted below the cut is now all of the figure that's nearer
  the paint than the rest, as deep as it goes, instead of just the painted skin with a cap across it, which
  came out paper thin and showed as a speckled "point cloud" (worst on a hollow scan). On a hollow scan, Make
  Solid first, as the panel now says.
- File format 104 (the Make Solid step).

## 0.184.0 Beta — Slice 177: Brick Figure: the toys' neck stud, a collar, a round lug (2026-12-11)

- **The neck stud is 4.9 mm across**, as the toys', and there's a new **Head post diameter** (Body) that keeps
  it that size whatever height the figure is: heads and bodies fit other brick lines' when printed at other
  heights. "In proportion" (0) scales it with the height as before (4.9 mm at 41 mm; it was 5.0).
- **The head stands on a collar**, as the toys' heads do: 6.52 mm across and 1.2 mm tall at 41 mm, centred over
  the post on the torso's top in the preview, and made as part of the head, so the head goes on any brick body.
  The head's height is measured over the collar.
- **The lug between the legs is round**, the same circle as the legs' tops, so the hips don't look notched in
  the middle.

## 0.183.0 Beta — Slice 176: Brick Figure: busts, long hair, centring on a feature (2026-12-10)

- **Busts and heads on their own**: the flat cut at the neck now keeps everything above it that the cut goes
  through by the neck, however big the head or hair, so a bust or a head sculpt on its own keeps its whole head
  wherever the cut is put (it kept only what the figure's skeleton reached, which a bust's doesn't fit). A hand
  raised over the head still isn't kept. A mask over a bust's head works too.
- **Long hair**: "Choose the head by" has a third way, **The flat cut, and long hair painted below it**: the
  disc sets where the head comes off and how it sits; paint the hair that hangs below the cut (**Paint the
  Hair...**) and it's kept too. Whatever of the head is then where the torso goes is cut away, squared off round
  the torso's sides, front and back (with the fit), so it goes on over the post.
- **Centre on a Feature** (under Head sideways by): turns the view to the front; click a feature in the middle
  of the face (the nose, say) and the head's moved left or right to put it over the middle of the torso.

## 0.182.0 Beta — Slice 175: Kit Layout remembers its own settings (2026-12-10)

- Kit Layout's settings are Forge3D's own again: Scenery's Kit Layout (0.59) keeps its own, so a tree name
  used in one app doesn't turn up in the other. (Forge3D's remembered settings are kept.)

## 0.181.0 Beta — Slice 174: Kit Layout shared with Scenery (2026-12-09)

- Kit Layout's dialog now lives with the pieces both apps share; Scenery 0.58 has it too. Its Tree Name's
  example now reads "e.g. Kit A". Nothing else changes in Forge3D.

## 0.180.0 Beta — Slice 173: opens Scenery's trees on pegs and bases (2026-12-09)

- Forge3D opens Scenery 0.57's trees standing on a peg or a round base.
- File format 103 (a tree's "foot", "footSize", "footHeight").

## 0.179.0 Beta — Slice 172: opens Scenery's new palms and eyestalk trees (2026-12-09)

- Forge3D opens Scenery 0.56's trees: date and fan palms, eyes on stalks, fruit as a shape of its own.
- File format 102 (a tree's "palm"; its alien "eyestalks").

## 0.178.0 Beta — Slice 171: Scenery 0.55.1, its panels open on smaller screens (2026-12-09)

- Scenery only (see its changelog); Forge3D unchanged.

## 0.177.0 Beta — Slice 170: opens Scenery's terrain with level pads (2026-12-09)

- Forge3D opens Scenery 0.55's terrain with level pads (as Set on Terrain makes under a building).
- File format 101 (a terrain feature's kind "pad").

## 0.176.0 Beta — Slice 169: opens Scenery's roads and laid paths (2026-12-09)

- Forge3D opens Scenery 0.54's terrain with roads, and paths with their own surfaces and edging stones.
- File format 100 (a terrain feature's kind "road"; a path's or road's "surface" and "edged").

## 0.175.0 Beta — Slice 168: opens Scenery's moats and wells (2026-12-09)

- Forge3D opens Scenery 0.53's terrain with moats and wells.
- File format 99 (a terrain feature's kind "moat" or "well").

## 0.174.0 Beta — Slice 167: opens Scenery's six- and eight-sided towers and chapels (2026-12-09)

- Forge3D opens Scenery 0.52's six- and eight-sided towers (on buildings and walls) and bell cotes.
- File format 98 (a tower's shape "hexagonal" or "octagonal"; a building's "bellCote").

## 0.173.0 Beta — Slice 166: opens Scenery's rendered and concrete-block buildings, shop fronts, loading doors (2026-12-08)

- Forge3D opens Scenery 0.51's buildings in plaster or render and in concrete blocks, and their shop fronts and
  loading doors.
- File format 97 (a building's material "rendered" and its "quoins", or "concrete"; an opening's kind
  "shopFront" or "loadingDoor").

## 0.172.0 Beta — Slice 165: opens Scenery's curved walls and fences (2026-12-08)

- Forge3D opens Scenery 0.50's curved walls, fences and hedges.
- File format 96 (a wall's or fence's "curved").

## 0.171.0 Beta — Slice 164: opens Scenery's new fences, gates and gaps (2026-12-08)

- Forge3D opens Scenery 0.49's palisades, ranch fences, iron railings and hurdles, and gates and gaps in walls,
  fences and hedges.
- File format 95 (a wall's or fence's kind "palisade", "ranch", "railings" or "hurdles"; a gate's "style").

## 0.170.0 Beta — Slice 163: Brick Figure's head sized across the face (2026-12-08)

- **Brick Figure: Pick Two Points** sizes the head across the face instead of by its height, so hair or a hat
  doesn't make it too small. The view turns to the front; click the face's left and right temple (or its cheeks),
  and the head is sized so those points are as far apart as the toys' face (10 mm at 41 mm), or **Between the
  points**. Head size still makes it bigger or smaller; **Size by Height** goes back. The points show as 1 and 2.

## 0.169.0 Beta — Slice 162: Brick Figure at the toys' size; pegs on the arms (2026-12-08)

From the first test print:
- **The toys' size and proportions**: Brick Figure starts at 41 mm tall, as the brick-compatible toys are, and
  **Standard Size (41 mm)** sets it back. The body follows the toys' own drawing (at 41 mm): legs 15 mm tall
  with 2.5 mm feet, hips 14 mm wide, a torso 13 mm tall, 15 mm wide at the waist and 11 mm at the shoulders,
  7.5 mm deep, the arms 25 mm across, the head 11 mm over the torso, and the neck post 5 mm across (it was
  3.3 mm); other heights scale it all.
- **The arms' pegs are on the arms**, going into holes in the torso's sides, and longer: 60% of the way to the
  torso's middle (3.8 mm at 41 mm; before, a peg through the torso went only 2 mm into each arm), so the arms
  stay on.
- The hands are a little bigger (6.2% of the height), so a 3 mm handle still fits at 41 mm.

## 0.168.0 Beta — Slice 161: Scenery's turned shapes kept turned (2026-12-08)

- A Scenery shape turned in Forge3D (or in Scenery 0.48) stays turned, and where it was, when Scenery changes it:
  its roof and other pieces too (before, a changed building's roof came back unturned).

## 0.167.0 Beta — Slice 160: Brick Figure's head moved sideways; its post 5.8 mm (2026-12-07)

- **Brick Figure**: **Head sideways by** moves the head left or right on its post (as Head forward by moves it
  forward or back), to centre the face over the post.
- **Head post height**: how tall the post the head sits on is, 5.8 mm to start with (before: 5% of the height,
  3 mm on a 60 mm figure). The head's socket follows it.

## 0.166.0 Beta — Slice 159: Brick Figure on the plate; drag the head's cut (2026-12-07)

- **Brick Figure** puts what it makes where there's room on plate 1: beside the figure if it fits there, else its
  parts apart wherever they fit, clear of the figure and everything else. Before, it always went to the figure's
  right, often off the plate. What doesn't fit at all stays beside the figure, and the status bar says so.
- **The head's cut can be dragged in the view** (Brick Figure, and a Bobblehead's cut in Figure Style): grab the
  orange disc by its middle or sides to slide it up or down the neck, or by its front or back edge to tip it.
  Cut higher by and Tip forward follow.

## 0.165.0 Beta — Slice 158: opens Scenery's new trees (2026-12-07)

- Forge3D opens Scenery 0.47's bamboo, cactus, pine, crystal and coral trees, and trees made as a trunk and its
  foliage in two shapes (the foliage its own shape, in its own colour).
- File format 94 (a tree's kind "bamboo", "cactus" or "pine"; its alien style "crystal" or "coral"; "twoShapes").

## 0.164.0 Beta — Slice 157: opens Scenery's ruined walls and fences (2026-12-07)

- Forge3D opens Scenery 0.46's ruined walls and fences.
- File format 93 (a boundary's "ruin").

## 0.163.0 Beta — Slice 156: opens Scenery's ruins (2026-12-06)

- Forge3D opens Scenery 0.45's ruined buildings.
- File format 92 (a building's "ruin").

## 0.162.0 Beta — Slice 155: opens Scenery's lean-to, sawtooth and dome roofs (2026-12-06)

- Forge3D opens Scenery 0.44's lean-to, sawtooth and dome roofs.
- File format 91 (a building's "roof" may be "leanTo", "sawtooth" or "dome").

## 0.161.0 Beta — Slice 154: opens Scenery's tiled, slated and metal roofs (2026-12-06)

- Forge3D opens Scenery 0.43's roofs in clay tiles, slates and corrugated metal.
- File format 90 (a building's "roofCovering" may be "tiles", "slates" or "metal").

## 0.160.0 Beta — Slice 153: opens Scenery's dormers and porches (2026-12-06)

- Forge3D opens Scenery 0.42's buildings with dormers, porches and framed gables.
- File format 89 (an opening's kind "dormer"; a door's "porch").

## 0.159.0 Beta — Slice 152: opens Scenery's timber-framed buildings (2026-12-05)

- Forge3D opens Scenery 0.41's timber-framed buildings (their framing pattern, posts' spacing, storeys and
  jetties).
- File format 88 (a building's material "timbered", its "timber" and "storey").

## 0.158.0 Beta — Slice 151: (Scenery's hoarding and arrow-slit fixes) (2026-12-05)

- Laid brick and stone walls (and towers) with openings cut in them no longer come out with parts of their face
  wrongly covering an opening: the face behind the bricks is cut into small faces first, so the mesh engine
  never has to triangulate one huge face full of holes (which could fail, laying triangles over a slit).
- No change to the file format.

## 0.157.0 Beta — Slice 150: opens Scenery's keeps, machicolations and hoardings (2026-12-04)

- Forge3D opens Scenery 0.39's buildings and walls with machicolations or hoardings.
- File format 87 (a building's and a boundary's "gallery").

## 0.156.0 Beta — Slice 149: opens Scenery's curtain walls (2026-12-04)

- Forge3D opens Scenery 0.38's curtain walls (towers at their corners, stairs, buttresses).
- File format 86 (a boundary's "outsideLeft", "towers", "tower", "stairs", "buttresses", "buttressSpacing").

## 0.155.0 Beta — Slice 148: opens Scenery's tech tiles (2026-12-04)

- Forge3D opens Scenery 0.37's tech tiles (deck plates, tread plate, grating; crates, vents, hatches, consoles,
  pylons and pipes).
- File format 85 (terrain features "crate", "vent", "hatch", "console", "pylon", "pipe" and "angle"; textures
  "deckPlates", "treadPlate", "grating").

## 0.154.0 Beta — Slice 147: opens Scenery's rivers, trenches and shell holes (2026-12-04)

- Forge3D opens Scenery 0.36's terrain with rivers, trenches and shell holes.
- File format 84 (terrain features "river", "trench", "shellHole"; "waterForResin").

## 0.153.0 Beta — Slice 146: (Scenery's printed sizes, joining bases) (2026-12-04)

- No change to Forge3D itself beyond the version (Scenery 0.35's joining hexagons and bases are saved as before).

## 0.152.0 Beta — Slice 145: opens Scenery's bases and ground surfaces (2026-12-04)

- Forge3D opens Scenery 0.34's figure bases (hexagons, a magnet hole under the middle) and terrain with grass,
  gravel, cobbles, flagstones or mud on it.
- File format 83 (terrain's base "hexagon", "magnetUnder", "texture", "textureSize").

## 0.151.0 Beta — Slice 144: opens Scenery's joining tiles (2026-12-04)

- Forge3D opens Scenery 0.33's terrain tiles with clip slots or magnet holes.
- File format 82 (terrain's "join", "joinSpacing", "magnet").

## 0.150.0 Beta — Slice 143: (Scenery's wall panels) (2026-12-04)

- No change to Forge3D itself beyond the version (Scenery 0.32 takes buildings apart into flat wall panels; the
  panels are plain shapes, which Forge3D already opens).

## 0.149.0 Beta — Slice 142: Split to Fit told where to cut (2026-12-04)

- The Split to Fit planner can be told what to keep whole and whether to cut evenly; Scenery uses it (Scenery
  0.31). Forge3D's own Split to Fit plans as before.

## 0.148.0 Beta — Slice 141: Split to Fit shared with Scenery (2026-12-03)

- Split to Fit's panel and its planes in the view moved into the parts both apps share, so Forge3D Scenery has
  Split to Fit too (Scenery 0.30). Forge3D's own Split to Fit works as before.

## 0.147.0 Beta — Slice 140: (Scenery's door fix) (2026-12-03)

- No change to Forge3D itself beyond the version (Scenery 0.29's fairy doors stay joined to their houses).

## 0.146.0 Beta — Slice 139: opens Scenery's flat fairy doors (2026-12-03)

- Forge3D opens Scenery 0.28's fairy houses (flat doors, set in or proud).
- File format 81 (a fairy house door's "proud").

## 0.145.0 Beta — Slice 138: opens Scenery's drawn cottages (2026-12-03)

- Forge3D opens Scenery 0.27's storybook cottages with a drawn plan.
- File format 80 (a cottage's plan "drawn" and its "outline").

## 0.144.0 Beta — Slice 137: opens Scenery's drawn buildings (2026-12-02)

- Forge3D opens Scenery 0.26's buildings with a drawn outline (any shape, curved walls, hipped roofs).
- File format 79 (a building's shape "drawn" and its "outline").

## 0.143.0 Beta — Slice 136: opens Scenery's teapots, boots, pumpkins and acorns (2026-12-02)

- Forge3D opens Scenery 0.25's fairy houses: teapots, boots, pumpkins and acorns, leaf roofs, chimneys on any kind,
  and ivy as its own body.
- File format 78 (fairy kinds "teapot", "boot", "pumpkin", "acorn"; roofs "leaves", "potlid", "pumpkintop",
  "acorncap"; a fairy house's "chimney" style and "ivy" cover).

## 0.142.0 Beta — Slice 135: opens Scenery's lids (2026-12-02)

- Forge3D opens Scenery 0.24's fairy houses: lids with lips, stumps open at the top or with a flat ring top.
- File format 77 (a fairy roof "flat"; a stump's "open").

## 0.141.0 Beta — Slice 134: Scenery's moss as its own piece (2026-12-02)

- Forge3D opens Scenery 0.23's fairy houses, their moss its own body (file format unchanged, 76).

## 0.140.0 Beta — Slice 133: opens Scenery's mossy roofs (2026-12-02)

- Forge3D opens Scenery 0.22's fairy houses with moss on their roofs.
- File format 76 (a fairy house's "moss"; an old "moss" roof read as swooping shingles with moss).

## 0.139.0 Beta — Slice 132: opens Scenery's storybook cottages (2026-12-01)

- Forge3D opens Scenery 0.21's storybook cottages.
- File format 75 (a fairy house's "cottage": plan, walls, extras; roofs "swoop", "wavy", "moss").

## 0.138.0 Beta — Slice 131: opens Scenery's fairy houses and thatch (2026-12-01)

- Forge3D opens Scenery 0.20's fairy houses (and their roofs, as their own bodies) and thatched buildings.
- File format 74 (a "fairy" house; a building's "roofCovering").

## 0.137.0 Beta — Slice 130: opens Scenery's floors (2026-12-01)

- Forge3D opens Scenery 0.19's buildings with a floor at the foot, and playset floors' infill pieces.
- File format 73 (a building's "floor", its material).

## 0.136.0 Beta — Slice 129: opens Scenery's windows without bars (2026-12-01)

- Forge3D opens Scenery 0.18's windows with a frame only, or just the opening.
- File format 72 (a window's "fit").

## 0.135.0 Beta — Slice 128: opens Scenery's playsets (2026-12-01)

- Forge3D opens Scenery 0.17's playset buildings and towers, and their slide-in floors.
- File format 71 (a building's "playset" and "storey"; a tower's "playset").

## 0.134.0 Beta — Slice 127: opens Scenery's hollow towers (2026-12-01)

- Forge3D opens Scenery 0.16's hollow towers, and their floor and top pieces.
- File format 70 (a tower's "hollow", "floors", "stairs" and "storey").

## 0.133.0 Beta — Slice 126: opens Scenery's walls with gateways (2026-11-30)

- Forge3D opens Scenery 0.15's free-standing walls with gateways, and their separate pieces.
- File format 69 (a wall's "gates").

## 0.132.0 Beta — Slice 125: opens Scenery's drawbridges (2026-11-30)

- Forge3D opens Scenery 0.14's gateways with drawbridges, and their separate bridge and pin pieces.
- File format 68 (a gateway's "drawbridge", "hinge" and "chains").

## 0.131.0 Beta — Slice 124: opens Scenery's gateways and gatehouses (2026-11-30)

- Forge3D opens Scenery 0.13's buildings with gateways, passages and portcullises, and their separate portcullis
  pieces.
- File format 67 (the "gateway" kind, "passage", "portcullis"; separate pieces linked to their building by
  "roofOf", like its roof).

## 0.130.0 Beta — Slice 122: opens Scenery's towers with doors and windows (2026-11-30)

- Forge3D opens Scenery 0.12's buildings with doors, windows and slits on their towers.
- File format 66 (an opening's "tower" in place of its "wall").

## 0.129.0 Beta — Slice 121: opens Scenery's arches and slits (2026-11-29)

- Forge3D opens Scenery 0.11's buildings with arched doors and windows, voussoirs and arrow or cross slits.
- File format 65 (an opening's arch, voussoirs and the slit kinds).

## 0.128.0 Beta — Slice 120: opens Scenery's new trees and hedges (2026-11-29)

- Forge3D opens Scenery 0.10's willow, birch, cypress, fruit, bush and alien trees, and its hedges.
- File format 64 (the new tree kinds, an alien tree's style, a fruit tree's fruit; the hedge kind, clipped or wild).

## 0.127.0 Beta — Slice 119: opens Scenery's walls and fences (2026-11-28)

- Forge3D opens models with walls and fences made in Forge3D Scenery (0.9).
- File format 63 (a wall or fence's line and description).

## 0.126.0 Beta — Slice 118: opens Scenery's towers in their own material (2026-11-27)

- Forge3D opens Scenery 0.8.1's buildings whose towers have their own material.
- File format 62 (a tower's material).

## 0.125.0 Beta — Slice 117: opens Scenery's battlements and towers (2026-11-27)

- Forge3D opens Scenery 0.8's battlemented buildings and towers.
- File format 61 (a building's battlements and towers).

## 0.124.0 Beta — Slice 116: opens Scenery's rough stone walls (2026-11-27)

- Forge3D opens Scenery 0.7's rough-hewn stone and fieldstone buildings.
- File format 60 (the two new wall materials).

## 0.123.0 Beta — Slice 115: Scenery's building shapes (2026-11-26)

- Forge3D opens Scenery 0.6's L, T, U and courtyard buildings like its other scenery.
- File format 59 (a building's shape and wings).

## 0.122.0 Beta — Slice 114: opens Scenery's trees (2026-11-26)

- Forge3D opens models with trees made in Forge3D Scenery (0.5): shapes like any other here; their description
  comes along when saved, so Scenery can still change them.
- File format 58 (a tree's description).

## 0.121.0 Beta — Slice 113: opens Scenery's terrain (2026-11-26)

- Forge3D opens models with terrain made in Forge3D Scenery (0.4): shapes like any other here; their description
  comes along when saved, so Scenery can still change them.
- File format 57 (a terrain piece's description).

## 0.120.0 Beta — Slice 112: opens Scenery's rocks (2026-11-26)

- Forge3D opens models with rocks made in Forge3D Scenery (0.3): shapes like any other here; their description
  comes along when saved, so Scenery can still change them.
- File format 56 (a rock's description).

## 0.119.0 Beta — Slice 111: opens Scenery's buildings (2026-11-26)

- Forge3D opens models with buildings made in Forge3D Scenery (0.2): they're shapes like any other here (move,
  cut, combine, print them); their description comes along when saved, so Scenery can still change them.
- File format 55 (a building's description, and which building a roof belongs to).

## 0.118.0 Beta — Slice 110: Forge3D Scenery groundwork (2026-11-26)

- **Forge3D Scenery**, a companion app for scenery (buildings, trees, rocks, terrain), starts here: it shares
  Forge3D's engine, 3D view and .f3d files, and has its own download, version and changelog
  (docs/scenery/CHANGELOG.md). Forge3D itself is unchanged to use.
- Check for Updates looks only at Forge3D's own releases, so it never offers a Scenery release.
- Under the hood: the 3D view, themes, log and crash handler moved into a library both apps use.

## 0.117.0 Beta — Slice 109: Brick figure preview and head mask (2026-11-25)

- **See the brick figure while you set it up**: Brick Figure shows the brick figure beside your figure, where it
  will be made, and it follows every change (the cut, head size, head forward, height, build). It's a quicker,
  rougher version of what's made (the head's socket isn't shown). Untick **Show the brick figure beside the
  figure** to hide it.
- **Choose the head with a mask**: under **Choose the head by**, pick **A mask painted over the head**, then
  **Paint the Head...**. Paint the head (or click Lasso and draw round it from the front) and click **Use This
  Mask**: you're back in Brick Figure, the preview showing the painted head. Paint the Head again to change it;
  Esc while painting goes back without changing it. The cut goes flat through the paint's edge.

## 0.116.0 Beta — Slice 108: Brick figure, reworked (2026-11-25)

- **A brick-compatible body**: in the build of the generic brick figures. A torso narrower at the shoulders than
  at the waist, hips with a lug and axle the square legs hang from (their tops round, so they turn), flat-fronted
  legs with a step at the back, arms angled out and bent forward, and C-shaped hands (Grip holes sets their hole;
  None gives solid hands).
- **You place the head's cut**: Brick Figure opens a panel with the figure see-through and an orange disc where
  the head comes off. **Cut higher by** and **Tip forward** move it before anything is made.
- **The cut is found under the chin**: it now follows the surface from the top of the head down: through the
  head's widest, then the narrowest point below it (the neck), stopping at the shoulders. A big head no longer
  gets cut through the face. (Bobblehead's flat cut uses the same.)
- **The head is centred**: the middle of its neck sits on the post's middle. **Head forward by** nudges it
  forward or back.
- A neck too thin round the post's socket gets a collar instead of an error.

## 0.115.0 Beta — Slice 107: Brick figure (2026-11-25)

- **Brick Figure** (Figure Design tab → Figure): puts the selected figure's own head on a new toy body of blocks:
  square legs with feet, hips, a torso with rounded shoulders, arms with round hands, and a post the head sits on.
  The figure stays as it is; the brick figure is made beside it.
  - **Build as**: **Parts that go together** (head, torso, two arms, two legs: the arms and legs turn on pegs, the
    head on its post) or **One piece**.
  - **Height** (the whole figure, head included), **Head size** (100% is the top 30% of the height), **Fit** (room
    round the pegs and post) and **Grip holes** (a hole down through each hand; Accessories' handles are 3 mm).
  - The head comes off where the neck is narrowest, stood upright and sized to the body.
- File format unchanged (the parts are plain shapes).

## 0.114.0 Beta — Slice 106: Figure styles, refined (2026-11-25)

- **Bobblehead: you choose where the head comes off.** Under **Where the head comes off**:
  - **A flat cut at the neck**: an orange disc in the view shows the cut. **Cut higher by** moves it up or down the
    neck; **Tip forward** tilts it (lower at the front, or back). It starts where the neck's narrowest, and warns
    if the neck's too thin there for the spring.
  - **Paint a mask over the head after Apply**: the styled figure opens in mask painting; paint the head (or click
    Lasso and draw round it from the front) and click **Cut Off Head**. The cut goes flat through the paint's edge.
  - Either way the pieces are named **Head** and **Body**.
- **No more lip under a big head**: a bigger (or smaller) head now changes size right at the neck's ball, so the
  neck under it keeps its own thickness instead of flaring out into the bottom of the head.
- **Vinyl collectible and Caricature are gentler**: 100% is what 50% was. Strength now goes to 200% for more.
- **Blocky is gone**: it didn't look good squaring off a sculpt. The brick figure (next) builds a proper body of
  blocks instead.

## 0.113.0 Beta — Slice 105: Figure styles (2026-11-25)

- **Figure Style** (Figure Design tab → Position): turn a figure sculpted in one piece into a toy style in one go.
  It opens Pose Figure on a new **4. Style** stage; pick a style and how strong, and the preview changes at once.
  - **Bobblehead**: a big head on a smaller body. Tick **Cut the head off to sit on a spring** and Apply cuts the
    head off where the neck is narrowest, with a socket in it for the spring and a post on the neck for the
    spring's other end. Set the **Spring diameter**, **Wire thickness** and **Fit** to match the spring you'll use.
  - **Vinyl collectible**: a huge head on a short, chunky body with stubby arms and legs.
  - **Caricature**: what's already big on the figure made bigger, what's small smaller, and a bigger head.
  - **Blocky**: squared off all over, like a toy built from blocks.
  - **Strength** takes the style less far (towards the figure as made) or further (up to 150%).
  - **Blocky** squares off any style, 0 to 100%.
- A style only sets numbers: fine-tune them in 3. Proportions, and pose the figure in the same step. Double-click
  the step later and it opens on its style.
- **Proportions** gain **Limb thickness** (arms and legs thicker or thinner) and **Body width** (the torso and hips
  wider all round).
- Pose Figure's stage buttons sit two to a row, so their names fit.
- File format 54 (posed steps' limb thickness, body width and blockiness).

## 0.112.0 Beta — Slice 104: Rough edges (2026-11-25)

- **Names without a needless number**: a new shape or step is called just "Box", "Posed", "Reshaped", "Sword"...
  while no other shape has that name; the next is "Box 2", then "Box 3". Shapes already in files keep their names.
- **Cut into Parts with Print in place**: the joint's line now shows what will be built: the clearance (not the
  usual fit), and that the ball is held in or the pin is part of the fork. It changes as you change the clearance.

## 0.111.0 Beta — Slice 103: Print-in-place joints (2026-11-24)

- **Print in place** in Cut into Parts: tick **Print in place (filament)** and every joint is built captive with a
  **Clearance** all round (0.35 mm to start), so the figure prints already put together on a filament printer and
  moves once it's off the plate.
  - Ball joints: the ball held in a socket whose opening is narrower than the ball.
  - Hinges: the pin is part of the fork, the tab's hole the clearance wider; a double hinge's link stays a piece
    of its own, held on both pins. Swivels keep their lip in its groove.
  - No clicks, ridges or relief cuts (they'd print joined), and the printer is set to filament.
- The pieces stay put together where they were cut. If the joints print stuck, try a bigger clearance; if
  they're loose, a smaller one (the Tolerance Test Print helps find your printer's).
- Fixed: on some figures the skeleton's balls in Cut into Parts and Pose Figure wouldn't move with "Move both
  sides together" off. The skeleton was placed with two balls on top of each other (an arm not found), and every
  move was refused for it. Now every bone is given some length when it's placed, and a move is only refused if it
  puts two balls together itself.

## 0.110.0 Beta — Slice 102: Reshape box (2026-11-24)

- **Reshape** (Sculpt tab → Whole Shape): a box of gold handles round the selected shape, any shape at all. Drag a
  handle and the shape bends smoothly with it, like pulling on a cage round it: stretch it, lean it, bulge or pinch
  it. A handle moves across the screen, so turn the view to move it the other way.
- **Handles**: corners only (2 × 2 × 2) to stretch and lean, 3 × 3 × 3 to bulge, pinch and bend, or 4 × 4 × 4 for
  finer shaping. **Move left and right together** (on at first) moves each handle's partner the mirror way, for
  figures. **Put the Handles Back** starts again.
- It's a step in the history: double-click it to move the handles again; sizes and other steps before it can
  still change. Resizing the design stretches the box with it. File format 53.

## 0.109.0 Beta — Slice 101: Proportions (2026-11-24)

- **Proportions** (Figure Design tab): select a figure sculpted in one piece and change its **head size**,
  **shoulder width**, **torso length**, **arm length**, **hand size**, **leg length** and **foot size** with
  sliders (30% to 300%), or pick **Heroic** (long legs, broad shoulders, a smaller head) or **Chibi** (a big head on
  a small body). The figure updates as you go; the joints stay joined.
- It uses Pose Figure's skeleton, placed for you: if a part comes out wrong, click 1. Fit the Skeleton and drag
  its balls onto the joints. Proportions are now stage 3 of Pose Figure too, so a figure can be resized and posed
  in one step (the pose goes on from the new proportions). A figure already posed gets them in its pose step.
- A step that only resizes is named "Proportions"; its history line says "new proportions". File format 52.

## 0.108.0 Beta — Slice 100: Accessory makers (2026-11-24)

- **Accessories** (Figure Design tab): make an accessory at your figure's scale (1:6, 1:10, 1:12 or 1:18). Sizes
  are typed life size, as for a person, and made that much smaller, never thinner than will print:
  - **Blade**: blade length, width and thickness, guard, grip, a pointed, rounded or angled tip, and a pommel. Under
    40 cm it's a dagger.
  - **Shield**: round, heater or kite; width, height, thickness and how much it bows; a boss; and a grip bar on the
    back for a gripping hand.
  - **Staff or spear**: plain, with a spear point, or with an orb on top.
  - **Belt with buckle**: round the figure's waist (measured as printed), with a fit, open at the back to clip on.
  - **Holster**: a pouch with a loop on the back that takes the belt.
- Grips, staffs and shield bars are the **Handle** size, the same one Make Hand and Hand Ports use for grip holes,
  so a gripping hand holds them.
- A see-through preview shows what Make adds and its printed size. Each comes in lying ready to print, in front of
  the selected shape.
- **Your accessories**: save a shape as one of yours (select it, open Accessories, Save Selected), then add it again
  any time at the size it was saved. Manage renames or deletes them or moves their folder (Documents\Forge3D\
  Accessories), like custom shapes.

## 0.107.0 Beta — Slice 99: Lasso cut and lasso mask (2026-11-24)

- **Lasso Cut** (Figure Design tab): select a shape, drag a loop round part of it as you see it, and cut straight
  through the way you're looking. **What to keep**: cut away inside the loop (a hole or notch right through), keep
  only inside it, or both pieces. Turn the view first (right-drag) to look from the best side; drag again for a new
  loop. The loop is kept as a sketch in the cut step, so double-clicking the step changes its outline later.
- **Lasso in Split by Mask and Make Part**: "Lasso: draw a loop instead" paints everything inside a loop, right
  through the shape (front and back), so a loop round a hand paints all of the hand. Ctrl rubs out inside a loop.
  Loops and brush strokes mix, and Undo Stroke takes back a loop.
- **Lasso mask** when sculpting: masks everything inside a loop, right through; Ctrl takes the mask off inside it.
  Mirror applies to it too.
- File format 51 (lassos in masks and sculpt steps).

## 0.106.0 Beta — Slice 98: Show and hide shapes (2026-11-24)

- **An eye by every shape in Objects**: click it to hide the shape from the view, click again to show it. Hidden
  shapes are greyed in the list with a crossed-out eye and can't be clicked in the view. Picking a hidden shape in
  Objects shows it see-through, so you can still move or change it.
- **Right-click a shape in Objects**: Hide / Show, **Show Only This** (hides everything else), and **Show All**.
- **View → Hide Selected** (Ctrl+H) and **View → Show All** (Ctrl+Shift+H).
- Hiding only changes what you see: a hidden shape is still saved, exported and printed, nothing goes on the undo
  list, and everything shows again when a file is opened. A tool opened on a hidden shape shows it while it works.

## 0.105.0 Beta — Slice 97: Sculpt strength (2026-11-24)

- **Sculpt strength**: click a sculpt step (in the Objects list or its history) and a **Sculpt strength** slider in
  Properties tones the whole step down or pushes it further: 100% is as sculpted, 50% is halfway between the shape
  before the step and after it, 0% is as before the step, and up to 150% takes it further the same way.
- Every stroke in the step changes together, the detail added where the brush went stays, and the step's strokes
  are kept, so going back to 100% gives exactly what was sculpted. Each change is one undo.
- Changing the strength doesn't play the strokes again, so it's quick even on a heavy sculpt. A step that isn't at
  100% says so in its history ("3 strokes, at 60%"). Opening the step to sculpt more keeps its strength.

## 0.104.0 Beta — Slice 96: Toy joint recipes (2026-11-24)

- **Cut into Parts** has the joints toy figures use, as joint types for the joints they're for. Each puts a small
  **block** in, cut from the piece nearer the middle just inside the cut, with a joint on each side of it:
  - **Butterfly shoulder** (shoulders): the block hinges in the chest on an upright pin, carrying the shoulder's
    ball, so the arm swings forward for crossed arms and two-handed poses.
  - **Drop-down hip** (hips): the hip's ball on a block that hinges down, so the leg kicks higher and sits wider.
  - **Ankle rocker** (ankles): a hinge for the foot up and down, then one for it to rock side to side, so it stays
    flat in a wide stance.
  - **Ab crunch** (waist): a swivel at the waist, then a hinge so the chest bends forward.
- **Super Poseable**: one click for a toy's full set: a ball at the neck, butterfly shoulders, an ab crunch,
  drop-down hips, double elbows and knees, and ankle rockers.
- Recipes not meant for a joint are greyed out in its list. The blocks are named for their joint ("Left shoulder
  block") and sized to the limb.

## 0.103.0 Beta — Slice 95: Make Part from paint (2026-11-24)

- **Make Part** (Figure Design tab): paint where armor, a glove, a boot or a belt goes on a shape, and a new
  separate part is made there that follows the body's surface and the edge of the paint.
  - **Sits on top of the body** (the default): the part lies over the body with a **Fit** gap, like real armor.
  - **Set into the body (flush)**: the body is cut back under the part, so the outline stays the same and the
    part sits flush, with the fit at its sides and underneath (a removable plate or chest piece).
  - **Thickness** sets how thick it is (about 1 mm for clothes, 1.5 to 2 for armor).
- The new part is a shape of its own: sculpt it, paint it, or hold it on with magnets or a peg. One undo takes it
  away. (To pull an existing detail off as its own piece, use Split by Mask.)

## 0.102.0 Beta — Slice 94: A joint at a split follows its cut (2026-11-23)

- A **joint at the cut** (ball joint, hinge, double hinge, swivel or magnets, put in by Split or Split by Mask) now
  follows the cut. **Move the cut** or **change the mask**, and the joint is taken out and put in again in the middle
  of the new cut, sized to fit it again if it was "Fit the cut". One undo puts it all back.
- With a plane split, moving either piece's cut moves the other's with it (a joint only works where the pieces meet).
  **Move the cut...** now works on a split inside a shape's history when it has a joint at it.
- Changing the mask of a jointed split now changes both pieces (before, the piece wrapped in the joint was left as it
  was).
- A joint you've taken out by hand isn't put back when the cut moves.
- Files are now format 49.

## 0.101.0 Beta — Slice 93: Faster Split by Mask (2026-11-23)

- **Split by Mask** is much quicker on painted figures, and makes far lighter pieces:
  - The surface is only made finer where the paint actually starts or stops, not all over the painted area wherever
    strokes overlap.
  - The middle of each cut's cap is no finer than it needs to be (it was as fine as the cut's edge all the way in).
  - In a test with many overlapping 1 mm strokes it went from 7.3 s and 2.7 million triangles to 0.4 s and 77,000,
    with the same pieces. Ball and socket, flat cuts and joints at the cut all gain from it.
- Saving, undo and exports are lighter too, since the pieces have far fewer triangles.

## 0.100.0 Beta — Slice 92: Rotate for Best Print, for resin too (2026-11-23)

- **Rotate for Best Print** has a **Printer** choice: **Filament (FDM)** as before, or **Resin (SLA / MSLA)**:
  - **Fastest Print** on resin is the lowest height only (every layer takes the same time, however big).
  - **Best Quality** on resin keeps supports off the surface and the layers small, since a big layer pulls hard on
    the film as it peels. That usually means tipped, not lying flat. A flat bottom counts as supported (resin parts
    stand on supports).
  - **Strongest Print** still lays it along its length.
- **Turn it to take the least room on the plate** (on unless you untick it): after turning it the best way up, it's
  turned about upright so the box round it is as small as can be, its long side left to right.
- The table has a **Biggest layer** row.
- Both choices are remembered.

## 0.99.0 Beta — Slice 91: A tidier ribbon (2026-11-23)

- Two new tabs, **Figure Design** and **Tools**, and the others thinned out so each tool is in one sensible place:
  - **Build**: File, Add, Handles, Remove.
  - **Design**: Combine, Arrange, Sketch, Change, **Look** (Paint, Color, Stamp, Panel Lines), Place (Lay on Face, Sit on
    Plate, Extrude Down).
  - **Figure Design** (new): Figure (Cut into Parts, Make Hand), Position (Pose Figure, Figure Guide).
  - **Features**: Holes and Joints (Hole, Thread, Quick Socket, Quick Hinge, Hand Ports), Surface (Shell, Hollow,
    Follow, Edges), Repeat.
  - **Sculpt**: Sculpt, Whole Shape (Smooth, Simplify).
  - **Tools** (new): Variables, Check (Measure, Print Check, Will It Stand?, Pose Test), Place (Rotate for Best Print),
    Library (**Manage Library**: rename or delete your saved custom shapes, or choose their folder).
  - **View**: Workspace, Look, Objects, Pictures (Reference Images, **Show Images**), Plate.
  - **Print/Save**: Prepare (Rotate for Best Print, Split to Fit, Lay Out, **Make Mold**), Out, Library, Kit, Share.
- Only **Undo** and **Redo** are on every tab now (the Check tools moved to Tools).
- American spelling throughout: **Color**, **Make Mold**, and the like in every window and the help.

## 0.98.1 Beta — Slice 90: Flat cuts with uneven paint (2026-11-23)

- **Split by Mask, Flat** (and **Ball and socket**, and a **joint at the cut**) no longer refuses a mask like a
  shoulder's, saying the edge "goes round 8 times". Little gaps left in the paint, and specks of paint elsewhere, each
  made an edge of their own and were counted. Now the cut follows the mask's main edge and the little ones are left out:
  the flat cut goes through the main edge, and the painted piece is the main painted area (a speck on the body doesn't
  take any of the body with it).
- A real band painted round the middle (two long edges) is still refused, as before.
- The ball and socket's dome and a joint at a curved cut go on the main cut, not on a speck's.

## 0.98.0 Beta — Slice 89: Rotate for Best Print (2026-11-23)

- **Rotate for Best Print** (Print/Save tab, and Design → Place): turns the selected shapes the best way up to print
  and rests them on the plate. Choose what matters:
  - **Fastest Print**: the fewest layers (lowest height) and the least support, standing steady.
  - **Best Quality**: the least surface marked by supports and the least gently sloping surface (where layer lines
    show most), even if it's taller.
  - **Strongest Print**: lying along its length, so the layers run along it (a limb or blade printed standing up
    snaps between layers), then on a steady base with little support.
- It tries the shape's flat faces, its sides and the turns between, and directions all round, and shows how the best
  compares with how it sits now: height, support needed, surface supports touch, flat area on the plate, sloping
  surface and how much of its length stands up. One undo step; the choice is remembered.

## 0.97.0 Beta — Slice 88: A joint at a split (2026-11-23)

- **Split** and **Split by Mask** have **Joint at the cut**, as well as alignment pegs: put a joint in where the two
  pieces meet.
  - **Ball joint**: a snap-in socket in one piece, the ball on a neck on the other; that piece is cut back a little so
    the ball can tilt.
  - **Hinge** and **Double hinge**: the fork in one piece, the other's end made into the tab (or a link between two
    forks), with the pin.
  - **Swivel**: a peg turning in a bore. **Magnets**: a magnet pocket in each face.
- It goes at the middle of the cut (the spot farthest from its edges), sized to fit the cut unless you give a size;
  **Joint fit** is the room round the moving parts. Too big a joint for the cut is refused, saying how much room it needs.
- With a plane split the socket goes in the side the arrow points to; with a mask, in the painted piece. Alignment
  pegs aren't used with a joint, and a ball-and-socket mask cut doesn't take one (it's already a joint).

## 0.96.0 Beta — Slice 87: Cut surfaces for Split by Mask (2026-11-23)

- **Split by Mask** has a **Cut surface** choice:
  - **Curved (follows the mask)**: as before, the cut follows the paint's edge, a gently curved surface.
  - **Flat**: a flat cut through the middle of the paint's edge, flat on both pieces.
  - **Ball and socket**: the flat cut with a dome on the painted piece and a matching socket in the rest, so the
    pieces sit together in one place and can turn on it. **Socket fit** sets how much bigger the socket is, all round.
    Alignment keys aren't used with it (the dome lines the pieces up).
- Flat and ball and socket need the paint's edge to go round the shape once (a hand, a head); a band painted round
  the middle has two edges, so it says so and the curved cut is the one to use.
- Changing the mask of a split keeps its cut surface, and you can change it there. Files are format 48.

## 0.95.0 Beta — Slice 86: Pictures of a pose (2026-11-23)

- **Picture of This Pose...** (Pose Test, under Will it stand?): the Picture window with the figure as it's posed
  now, in its own colours and paint (not Pose Test's), for a still PNG or a turntable GIF of the pose. The pose
  doesn't need keeping first; everything on the plate is in it (a display base too).

## 0.94.0 Beta — Slice 85: Seams you paint, for sewing patterns (2026-11-23)

- **Sewing Pattern** can cut where you want the seams: paint thin lines across the clothes in another colour (under
  each arm, down the back, round a sleeve), tick **Also cut along lines painted** and choose that colour.
  - The pattern is cut along each line, the pieces meeting down its middle, so no cloth goes missing.
  - With "One piece" it's cut only along your lines (a sleeve with one seam line unrolls into one piece); with the
    side seams or the middle seam, along those too.
  - A line only needs to be a brush stroke wide; one that doesn't touch the clothes changes nothing.

## 0.93.0 Beta — Slice 84: Faster Make Room (2026-11-23)

- **Make Room** (Pose Test) is several times quicker on detailed parts: the same cut, worked out with less work.
  - The parts that stay still are placed once rather than at every step of the turn, and only the bit of them the
    turning parts can reach is looked at; likewise only the bit of the turning parts that comes near them.
  - The steps of the turn are shared among all the computer's cores.
  - On a test leg with about 80,000 triangles a part it went from 6.3 s to 1.3 s on two cores, the cut exactly the
    same.

## 0.92.0 Beta — Slice 83: Moving by hand stops following the variables (2026-11-23)

- A size or position that follows the design variables (a blue box) now stops following them when you change it by
  hand any way, not only by typing a number: dragging a handle (move, turn or resize), **Align**, or **Sit on
  Plate**. The status bar says which ("Z position no longer follows the design variables"), and Undo puts the
  formula back with the old value. Before, the next change to the variables snapped it back.

## 0.91.0 Beta — Slice 82: Hinge pieces that follow the hinge (2026-11-23)

- The **tab, link, swivel peg and printed pins** Quick Hinge makes as shapes now go with their hinge: when its sizes
  change (from the design variables, or when you change the joint in its panel), they're remade to match, in the
  same one undo step.
  - A piece left where it was made moves with the joint; one you've moved (laid out to print, say) stays where you
    put it, at its new size.
  - Its name follows too ("Hinge tab 3 × Ø5" becomes "Hinge tab 4 × Ø5"), unless you've renamed it.
  - Add Joint Pieces while changing a joint makes pieces that follow it as well.
- Saved files are now format 47.

## 0.90.0 Beta — Slice 81: Joint sizes from the design variables (2026-11-23)

- **Quick Socket, Quick Hinge and Hand Ports** sizes can follow the design variables, as sizes in Properties can:
  press **=** in a box (or right-click it → Use a Variable...) and give a variable or a formula. The box turns blue;
  Apply keeps the formula with the joint. Change the variable and every joint using it changes, in the same one
  undo step as the shapes.
  - Quick Socket: the ball, peg or magnet size, the peg depth or magnet thickness, the fit, the skin over a magnet.
  - Quick Hinge: the tab width and end, the pin, the gap (double hinges), the lip (swivels), the fit. Both halves
    of a hinge follow, and a double hinge's second fork moves out with a bigger gap.
  - Hand Ports: the peg size and length, the ball end, the handle and its fit; a socket cut for a peg takes the
    peg's size and length.
  - **Add Matching Part** (the ball or peg for a socket) follows too: its radius half the socket's size, its length
    the depth.
  - A value a joint can't have (a pin wider than its tab) is refused, naming it, and nothing changes.
  - Typing a number in a blue box, or right-click → Stop Following the Variables, makes it a plain size again.
- Not yet: tabs, links, pegs and pins made as separate shapes by Quick Hinge keep their size (Add Joint Pieces again
  after a change). (They follow from 0.91.0.)

## 0.89.0 Beta — Slice 80: Pictures for sharing (2026-11-23)

- **Picture** (Print/Save tab, Share; also in the Tools menu): a picture of the model for posts or a shop listing.
  - Lit like a studio photo (smooth shading, a key light, a fill light and a rim light), in the shapes' colours and
    their paint, with a soft shadow on the ground.
  - Seen from any way round and from above or level, filling as much of the picture as you like.
  - Backgrounds: white, light grey, dark, or clear (no background) to put it on your own.
  - **PNG**: 1080 × 1080 for posts, 2000 × 2000 for a shop listing, 1080 × 1350 tall, 1920 × 1080 wide, or 800
    square.
  - **Turntable GIF**: going once round, 24 to 72 pictures in the turn, as long as you like (6 seconds to start
    with), looping. One set of colours for every picture, so nothing flickers. "Turn the preview" spins it first.
  - Made in the background with a progress bar (Stop to give up). The selected shapes, or everything.

## 0.88.0 Beta — Slice 79: Sewing patterns (2026-11-22)

- **Sewing Pattern** (Print/Save tab, Kit; also in the Tools menu): cloth clothes for a figure. Paint the garment on
  in one colour (Paint), select the figure, and it's turned into flat pattern pieces at full size.
  - Seams: front and back (side seams), left and right (a seam down the middle), or one piece (a cape, a panel).
    Two sleeves or two legs on one side are two pieces ("Front 1", "Front 2").
  - Each piece is laid flat so lengths stay as they are on the figure (it says how close: "most lengths are within
    2%"), turned so the figure's up is up the page, with a grain arrow.
  - A place that can't lie flat (a tight corner) is pointed out, and so is a piece that goes all the way round.
    Little unpainted gaps inside the painted area count as painted.
  - The cutting line (with a seam allowance you set) solid, the stitching line dashed, each piece named.
  - **Save as PDF** at full size on Letter or A4, over as many pages as it needs, with a 50 mm square to check the
    printer's scale. **Save as SVG** in millimetres, for a cutting machine.

## 0.87.0 Beta — Slice 78: Instruction sheets (2026-11-22)

- **Instruction Sheet** (Print/Save tab, Kit; also in the Tools menu): a PDF to go with a kit.
  - An exploded view: each part pulled out from the middle of them all (how far is up to you), drawn flat-shaded with
    dark outlines like a kit's instructions, seen from the front, at three-quarters, from either side, the back or
    the top.
  - A numbered balloon on each part, its leader to a spot that can be seen, set clear of the parts and the other
    balloons.
  - The parts list under it (number, name and size) and your notes for putting it together, onto more pages if
    needed. Letter or A4.
  - The selected shapes, or everything. Tick "The parts inside joined shapes" for a kit or a merged shape, to number
    each part in it.
- **Parts List**: a **#** column, each piece's number (the same on an instruction sheet), also in the CSV and PDF. A
  joined shape listed with its parts after it has no number; its parts do.

## 0.86.0 Beta — Slice 77: Design variables (2026-11-22)

- **Variables** (Build tab; also Tools → Variables): a table of named values used across many shapes, like FreeCAD's
  spreadsheet. Each has a name, a value or a formula of the others, what it works out to, how many shapes use it
  (directly or through other variables), and a note.
  - Formulas: + - * / ^, brackets, pi, min( ), max( ), abs( ), sqrt( ), round( ), floor( ), ceil( ). A variable may
    use others in any order. A mistake, a missing name or one that uses itself is shown in red, and OK waits until
    it's put right.
  - Change a value and every shape that uses it changes, in one undo step. A value that would make a shape impossible
    (a negative radius) is refused, naming the shape.
  - Renaming a variable carries over to everything that uses it. Deleting one that's in use asks first; those shapes
    keep their sizes as they are, and stop following it.
- **Using a variable** (Properties): press **=** in any size or position box of a shape (or right-click it → Use a
  Variable...) and give a variable or a formula (PegDia / 2, Wall * 3). It shows what it works out to as you type.
  The box turns blue and its tooltip shows the formula.
  - With Round ticked, both radii follow it.
  - Typing a number in a blue box, or right-click → Stop Following the Variables, makes it a plain size again.
  - Moving or resizing with the handles doesn't change the formula: the variable puts it back next time it changes.
    (From 0.92.0 it stops following instead.)
- Variables are saved in the file. Saved files are now format 46.

## 0.85.0 Beta — Slice 76: Display bases (2026-11-22)

- **Make a Display Base...** (Pose Test, under Will it stand?): a base for the figure in the pose it's in now, made
  under its feet with its top where the feet touch the ground.
  - Round, oval, square or hexagonal. It reaches beyond the feet (and the centre of weight) by the margin you set;
    round and hexagonal bases are the same size every way, oval and square ones follow the stance. Set its thickness
    and the bevel taken off its top edge.
  - A peg stands up right under each foot that touches the ground (its diameter and height set in the window), or
    choose holes going down, for feet that have pegs (with your printer's fit).
  - With pegs, it can make the holes in the feet at the same time (as Peg Hole in Each Foot does), skipping any foot
    that has its hole already. Undo takes the base and the holes away together.
  - The base is made below the plate, under the figure. Sit it on the plate before printing.
- Fixed: **Peg Hole in Each Foot** on a one-piece figure stopped after the first foot ("already part of another
  shape"). The second hole now goes into the step the first one made.

## 0.84.0 Beta — Slice 75: Will it stand? (2026-11-22)

- **Will It Stand?** (Design tab, Check; also in Pose Test as **Show the balance**): the centre of weight (gold, with
  a line down to the ground) against where the figure touches the ground (green if it stands, red if it tips), for
  the pose it's in, kept up to date as you pose it.
  - It says how far it can lean before it tips (and how far inside the edge the centre of weight is), or how far
    outside it is when it would tip. A lean under 3° is shown as a warning.
  - Every part counts, solid and equally heavy; the ground is the lowest point, and anything within 0.4 mm of it
    touches. Each separate patch counts (a one-piece figure's two feet are two).
- **Peg Hole in Each Foot**: a hole for a stand's peg (its diameter and depth set there) straight up into the middle
  of each patch that touches the ground, made as Quick Socket steps with your printer's fit (from Hand Ports). It
  works in the pose shown: the holes go where those soles are as built.

## 0.83.0 Beta — Slice 74: Linked left/right parts (2026-11-22)

- **Mirror → Linked Copy on the Other Side...** (Design tab): a mirrored copy of the selected shape that keeps up
  with it. Make the left arm, link a right arm, then keep working on the left: change its size, sculpt it, add a
  peg or a socket, and the right arm changes too.
  - Mirror left / right or front / back, at the middle of the other shapes (the body, for an arm or a leg) or where
    you say.
  - It's named for the other side ("Left arm" → "Right arm") and takes the same colour. It can be moved from where it
    starts, and steps can be added on top of it (for something only that side has).
  - Steps on the original carry over as long as it's the first part of each (a Sculpt, a Paint, a socket, a peg, a
    cut...). Merging it into something bigger mirrors the whole of that.
  - Double-click it in the list to move the mirror. **Unlink** (Mirror menu, or the button in Properties) makes it a
    shape of its own as it is now. Delete the original and it goes empty (with a warning) until you Undo.
- Saved files are now format 45.

## 0.82.0 Beta — Slice 73: Texture stamps (2026-11-22)

- The sculpting **Pattern** brush has seven more textures: **chainmail**, **twill (denim)**, **knitting**,
  **leather**, **cracked stone**, **wood grain** and **skin pores** (with scales, hexagons, woven cloth, skin and
  bricks as before).
- **Press it: once, as a stamp**: the picture is pressed once, centred where you click, **Stamp size** wide, nothing
  outside it, only on the surface facing you. Good for an emblem, a logo or a scar from your own picture, or a patch
  of one of the textures. A stamp goes in shallower for its size than a repeating pattern (Strength sets it; Ctrl
  engraves it).
- **Turned**: the picture or pattern turned round, flat on the surface.
- Saved files are now format 44.

## 0.81.0 Beta — Slice 72: Make Room (2026-11-22)

- **Make Room** (Pose Test, under the chosen joint): cuts away just what's in the way so the joint turns as far as
  you want, a 90° knee say. Give the angle to turn to (from straight; − the other way), the clearance to spare where
  the parts meet, and which part loses the material: the part it hits, or the part that turns. For a ball joint,
  choose which way: bend, bend sideways or twist.
  - The turning parts are swept from where the joint is now to that angle (in steps small enough to leave a smooth
    cut) and a little past it for the clearance. Pins and balls already in their sockets are left alone.
  - Each cut is a shape of its own taken away from the part ("minus Room for Hinge in Thigh to 90°"), in one undo
    step, so it shows in the part's history and Undo puts it back.
  - It works out in the background; on big figure parts it can take a little while.

## 0.80.0 Beta — Slice 71: Make Hand (2026-11-22)

- **Make Hand** (Sculpt tab): a hand at your figure's scale, standing on its wrist, ready to print or sculpt further.
  - Poses: **fist**, **gripping** (the fingers wrap round a handle of the diameter you give, with the hole for it
    cut through at the angle you set), **open**, **relaxed** and **pointing**.
  - Right, left, or a pair. Scale 1:6, 1:10, 1:12 or 1:18 (from a person's 189 mm hand), or set the length;
    **Fullness** makes it chunkier and sturdier, as toy hands are.
  - **The wrist socket** for the arm's wrist peg (Hand Ports) is cut straight in: a peg socket or a snap-in ball
    socket, with sizes from your joint standard or the ones Hand Ports used last. The wrist grows to hold it with a
    wall round it.
  - It's one undo step; the socket and grip hole are steps of their own, so Quick Socket and Hand Ports change them.

## 0.79.0 Beta — Slice 70: Hand Ports (2026-11-22)

- **Hand Ports** (Features tab, beside Quick Hinge): swappable hands and accessories.
  - **A peg** on an arm (or an accessory, as its handle): click where it goes and it stands straight out of the
    surface, joined to it. Round, square, hexagon or octagon (turned to line up its flats); a flat end, a chamfered
    end that pushes in easily, or a ball on the end for a ball-jointed wrist.
  - **The socket for the peg** in a hand: the same sizes, cut with room for your printer (a snap-in ball socket for
    a ball end). It's a Quick Socket step, so it changes like one.
  - **A grip hole** through a hand for a weapon's or a prop's handle: click where the handle goes in; it goes
    straight through, or set the way out to aim it. Sized to the handle with room all round.
- Sizes come from the joint standard in use (its peg and ball joints), so every hand, arm and accessory in a line
  fits; **Save to Standard** keeps a peg or a grip size in it.
- Double-click a peg or grip hole in the history to change it; scaling with "keep joint sizes" keeps their sizes.
- Saved files are now format 43.

## 0.78.1 Beta — Make Mould: split either way, undercuts, more pieces (2026-11-21)

- **Split direction**: horizontal (top and bottom halves, as before) or vertical (left and right, or front and
  back). The cut starts where the part is widest that way; "Cut at" sets where.
- **Undercuts** are found as you go: the places a piece would catch on the part as it's pulled straight off show red
  on the part, with how much of the surface that is. **Find Best Split** tries each direction at several places and
  picks the one with the least undercut (of those about as good, the widest). A standing figure usually splits
  front and back.
- **Three- and four-part moulds**: a second cut, another way, through one half or both. Each piece can come away
  along either of its cuts, which frees more undercuts. Keys go on the second cut too (two in each half it cuts).
  The pieces are named by where they are ("… mould (top, left)"); changing one changes them all. The number of
  pieces and the cuts' directions are set when the mould is made.
- The spout and vents still run straight up; with a vertical cut they're split between the pieces. A mould with
  more than two pieces takes a few seconds longer to make.
- Saved files are now format 42.

## 0.78.0 Beta — Slice 69: Make Mould (2026-11-21)

- **Make Mould** (Print/Save tab): a two-part mould box round the selected shape, for casting resin copies of a
  printed master, as one undo step.
  - The box is the part's box with a wall all round (8 mm to start), the part taken out, parted level where the
    part is widest (**Where It's Widest**), or at any height you set. The parting face shows yellow, the box
    see-through round the part.
  - **Registration keys** in the box's corners: pegs on the bottom half, holes (bigger by the key fit) in the top.
  - A **pour spout** with a funnel runs from the part's top up out of the mould. **Air vents** go up from the other
    high spots where air would be trapped: placed for you, or click the part to add one (or to move the spout).
  - Two shapes come out, "… mould (top)" and "… mould (bottom)", closed round the part where it was, lifted if need
    be so the bottom half stands on the plate. Double-click either to change the mould: both halves change together.
- Saved files are now format 41 (Mould steps); older Forge3D versions can't open files with a mould in them.

## 0.77.2 Beta — Cut into Parts: turn each cut by hand (2026-11-21)

- **Turn a cut by hand**: under Joint type, **Tip forward** tips the chosen joint's cut towards the front or back,
  and **Tilt sideways** turns it round the line from front to back (at a shoulder: more for an arm hanging down,
  less for one raised), −80° to 80°. The red disc follows as you change it, and Apply cuts that way.
- With **Both sides together**, the other side gets the same numbers and turns as its mirror image.
- **Straighten** puts the cut back the way Forge3D placed it. The summary shows each turned joint's angles.
- A hinge in a turned cut turns with it (its pin stays across the cut).

## 0.77.1 Beta — Cut into Parts: cuts the body's way (2026-11-21)

- **Shoulder cuts are upright** (square to the body's side), whichever way the arm hangs: an arm angled down no
  longer takes a slice of the chest with it. The neck and waist are cut level, the hips level at the crotch.
  Elbows, knees, wrists and ankles are still cut square to the limb.
- **The skeleton is placed better**: each shoulder ball where its arm meets the body (following the arm's line in),
  the hips at the crotch, and the knees, elbows and wrists in the middle of the limb (a leg close by no longer
  pulls a knee off-centre). Pose Figure gets the better placing too.
- **A limb's reach stops at the limb**: where a limb is cut off the body, its reach is no fatter than the limb is
  there, and only the limb's side of the cut counts when sizing it.
- The limb's thickness (for sizing joints) is measured across the limb, not along a slanted cut.

## 0.77.0 Beta — Slice 68: Cut into Parts (2026-11-20)

- **Cut into Parts** (Sculpt tab): a figure sculpted in one piece cut at its joints, with the joints put in, as one
  undo step.
  - A skeleton is placed in the figure (as in Pose Figure); drag its balls into the middle of each joint, both sides
    together if you like. Each cut goes through its ball, square to the limb, shown as a red disc.
  - Choose where to cut (**Usual Figure**: ball joints at the neck, shoulders and hips, hinges at the elbows and
    knees; or a joint at a time; the neck, waist, shoulders, elbows, wrists, hips, knees and ankles) and what goes
    in: a ball joint (the ball on its neck on the piece nearer the middle, the snap-in socket in the limb), a hinge,
    a double hinge, a swivel, one of your joint standard's joints, or just a cut.
  - Sized to the limb (the panel says how thick it is at each cut) or from the joint standard, with your printer's
    fit (Resin or FDM).
  - The pieces are named for what they hold (Torso, Head, Left upper arm, Left lower leg...); hinge pins and links
    come out beside them. Each cut is a step in the piece's history; Pose Test turns the pieces at their joints.
- **File format 40**: files with Cut into Parts steps need this version to open.

## 0.76.0 Beta — Slice 67: Joint Standards (2026-11-20)

- **Joint standards** (Tools → Joint Standards): a figure line's joint sizes, kept by name ("5-inch line": 6 mm
  shoulder balls, 3 mm wrist pegs, a knee hinge...), so every figure in the line takes the same joints.
  - Choose the standard in use; make, rename and delete standards, with notes; rename, remove and reorder their
    joints.
  - Export a standard to a file to share or back it up; Import adds standards from one.
  - Kept in Documents/Forge3D/Joint Standards.json, beside the custom shapes.
- **Quick Socket and Quick Hinge**: a row at the top lists the standard's sockets (or hinges) to start from (its
  sizes come over; the printer and fit stay), and **Save to Standard...** keeps the settings as a named joint
  (making a standard first if there's none).
- **Tolerance Test Print**: "Use the Sizes of '…'" sizes the test to the standard's first ball, round peg and
  hinge pin.
- Help → Figure, Toy and Kit Tools has a Joint Standards section.
- No change to the file format.

## 0.75.0 Beta — Slice 66: Paint (2026-11-20)

- **Paint** (Sculpt tab): brush colours onto one shape (skin, clothes, eyes) for colour printing.
  - Sixteen ready colours for figures (three skin tones, black, white, metals...), Other Colour for any, and the
    colours already on the shape to pick again.
  - Brush size ([ and ]), Ctrl rubs out (back to the shape's own colour), Mirror left-right, Fill All for a base
    colour, Undo Stroke (Ctrl+Z) and Clear.
  - A step in the history ("Painted · 3 colours"): double-click it, or Paint again, to carry on painting. The
    colours show in the view, move with the shape and grow with it in Rescale Design.
  - A shape with few triangles (a box, a ball) is divided finer, so the paint's edges are where you painted.
  - Paint after posing: the paint stays where it was put on the plate's shape, so a pose added afterwards
    bends the figure away from it.
- **3MF export with the colours**: each triangle's colour as a standard 3MF material, and as painted filaments
  for Bambu Studio, OrcaSlicer and PrusaSlicer (the shape's own colour is filament 1, then each painted colour in
  turn, up to 16).
- **Split by Mask**: "Mask from a painted colour" masks wherever one colour is, to cut it off as its own piece
  (for printing or painting it separately).
- **File format 39**: files with a Paint step need this version to open.

## 0.74.0 Beta — Slice 65: Pose Figure (2026-11-20)

- **Pose Figure** (Sculpt tab): bend a figure sculpted in one piece, or an imported one, at its joints, the
  surface following smoothly.
  - **1. Fit the Skeleton**: a skeleton is placed in the figure for you (arms out or down, legs, feet); drag its
    balls onto the joints. "Move both sides together" mirrors the other side; Place It Again starts over;
    "Bends spread" sets how far a bend reaches either side of a joint.
  - **2. Pose**: choose a ready pose (the Figure Guide's: Standing, A-pose, T-pose, Walking, Action, or the guide's
    own pose), type a joint's angles, or drag a ball and the joint above it turns to follow. Neck, waist, shoulders,
    elbows, wrists, hips, knees and ankles.
  - Feet flat on the ground (on by default) and Keep it standing on the plate (bent legs bring it down).
  - Elbows and knees keep their thickness as they bend.
  - A step in the history ("Posed"): double-click it to change the pose, or sculpt on from the posed figure.
    Rescale Design moves and grows the skeleton with the figure.
- Help → Figure, Toy and Kit Tools has a Pose Figure section.
- **File format 38**: files with a Pose Figure step need this version to open.

## 0.73.0 Beta — Slice 64: Tidy-up towards 1.0 (2026-11-20)

- **Help → Figure, Toy and Kit Tools**: a new guide to every tool added since 0.47
  (Figure Guide, Reference Images, Scale Calculator, Quick Socket, Quick Hinge,
  Tolerance Test Print, Pose Test, Stamp, Panel Lines, Print Check, Hollow, Simplify,
  Split by Mask, Rescale Design, Kit Layout, Parts List): what each does and where it
  is. The Quick Start points to it.
- The help pages are readable in the dark theme (their text was dark on dark).
- Release notes for 0.73 (docs/release-notes/v0.73.0.md), ready to publish: everything
  new since 0.47.
- Speed checked on a heavy sculpt (1.3 million triangles): Print Check, Hollow, Stamp
  and Panel Lines each finish in a few seconds. The timings are a hidden test
  (`forge_tests "[.heavy]"`), so they don't slow the normal run.
- No change to the file format.

## 0.72.0 Beta — Slice 63: Parts list (2026-11-20)

- **Tools → Parts List**: a table of the selected shapes (or everything on the plate):
  each part's **size**, **volume**, estimated **print weight** and **material cost**,
  and the totals.
  - **Material**: PLA, PETG, ABS, ASA, TPU, standard, ABS-like or tough resin (each
    fills in its density and how solid it prints), or your own **density**, **fill**
    (100 % for resin; about 40 % for filament at 20 % infill, walls included), **extra
    for supports** (10 %), and **price** per kg with your currency sign.
  - **List the parts inside joined shapes**: a kit's or merged shape's parts under it
    (the total counts each shape once).
  - **Copy** (pastes into a spreadsheet as cells), **Save as Spreadsheet** (CSV), or
    **Save as PDF** to print or send.
  - The settings are remembered.
- 322 unit tests (1 new: sizes, volumes, weights and costs; filament fill; a joined
  shape's parts; the CSV and the page).
- That's the last of the figure, toy and scale-model features asked for.

## 0.71.1 Beta — Kit Layout: the tree's name (2026-11-20)

- **Kit Layout** has a **Tree Name** box and an **Include Name** tick box: the name is
  raised on a tag hanging under the frame's bottom bar, centred, as on a model kit's
  tree (made smaller if it would be wider than the frame). The joined kit is named
  after it. Both are remembered.

## 0.71.0 Beta — Slice 62: Kit layout (sprue) (2026-11-20)

- **Tools → Kit Layout**: lays small parts (hands, accessories, weapons) out in rows on
  a frame like a model kit's sprue.
  - The selected shapes, or everything on the plate.
  - Biggest parts first, in rows about as wide as the kit is deep, with a bar between
    rows and round the outside; a **gap** (4 mm to start) keeps parts clear of the bars
    and each other.
  - Each part joined to the nearer bar by a thin round **gate** (0.8 mm) at its lowest
    nearest point, reaching a little into it.
  - **Number the parts**: a raised number on a tag beside each gate, and the part
    renamed to match ("1 Hand").
  - **Join** the parts and frame into one shape ("Kit"; the parts stay in its history,
    and Separate into parts takes it apart), or keep the frame as its own shape.
  - One undo step; the settings are remembered.
- Changing a shape's whole state back and forth (Undo of edits like this one) now puts
  its name back too.
- 321 unit tests (1 new: parts laid out clear of each other inside the frame, numbered,
  joined and undone).

## 0.70.0 Beta — Slice 61: Split for painting (alignment keys) (2026-11-20)

- **Split by Mask** (Design tab) can add **alignment keys** on each cut, so pieces split
  off for painting glue back only one way:
  - A three-sided peg (its point aims one way, so it can't go in turned) stands on the
    painted piece's cut, half sunk in; the rest gets the matching hole, bigger by the
    **Key fit** all round (0.1 mm to start: resin; about 0.2 mm for filament).
  - Each key is sized to its cut (a third of the way to the edge, at most 3 mm, reaching
    1.5 times that into the other piece); cuts too small for one are left plain.
  - On by default and remembered. Changing the mask later (double-click either piece)
    can turn the keys on or off, or change the fit; both pieces change together.
  - The history says so: "the masked part (24 dabs, keyed)".
- Files saved now need Forge3D 0.70 or later to open (format 37).
- 320 unit tests (1 new: an arm's hand end cut off with a key: where it goes, the peg
  and the hole's sizes, saving, and turning the keys off).

## 0.69.1 Beta — Straight lines for stamps and panel lines (2026-11-20)

- **Shift** keeps a line **level** and **Ctrl** keeps it **upright**:
  - Panel Lines: hold it as you click the next point; the piece from the last point
    stays level with it (the same height all the way), or goes straight up or down
    from it as seen from where you're looking.
  - Stamp: hold it while dragging a row.
  - Either way the line stays in one flat plane and follows the surface across it, so
    on a round shape a level line runs round it like a hoop.

## 0.69.0 Beta — Slice 60: Panel lines (2026-11-20)

- **Panel Lines** (Features tab, Surface group): click points along the selected
  shape's surface to cut a thin groove that follows it, for armour plates, vehicle
  panels and scale models. Works on any shape (sculpts and imported meshes too).
  - Between clicks the line keeps to the surface, round curves and over edges.
  - **End Line** starts another; **Close Loop** joins it back to its first point (round
    a panel). **Undo Point**, **Remove Line** and **Clear**.
  - **Groove shape**: V (sharp, like a scribed line), Square or Round; **Width**
    (0.6 mm to start) and **Depth** (0.5 mm); remembered.
  - The grooves show red, seen through the shape, until Apply.
  - A step in the history ("3 panel lines, V 0.6 × 0.5 mm"): double-click to add lines
    or change the groove; Remove the panel lines gives the shape back. Rescale Design
    moves the lines and, evenly scaled, grows the groove.
- Files saved now need Forge3D 0.69 or later to open (format 36).
- 319 unit tests (3 new: each groove shape's size; a corner, a closed loop and a groove
  round a ball; saving and checks).

## 0.68.0 Beta — Slice 59: Surface stamps (2026-11-20)

- **Stamp** (Features tab, Surface group): small details on the selected shape's
  surface, any shape (sculpts and imported meshes too).
  - **Stamps**: Rivet, Hex bolt, Screw (slotted), Stud, Vent (three slots), Scale,
    Stitch, and **your own custom shapes** (the ones saved with Add → Custom Shapes,
    fitted to the size and height).
  - **Raised** (standing out) or **Sunk** (cut in). Size, Height (each kind starts at
    its usual height), Turn, and Row spacing.
  - **Click** the shape for one stamp; **drag** across it for a row, spaced evenly so
    the last lands where you let go, each one set onto the surface and lined up along
    the row (stitches turned 30° look sewn). Remove Last takes away the last click or
    row; Clear takes them all.
  - Gold previews show raised stamps, red ones sunk stamps, until Apply.
  - Each stamp has a stem the other way, so it meets a curved surface without a gap.
  - A step in the history ("12 rivets Ø3, raised"): double-click to add more, move
    them, or change the size; Remove the stamps gives the shape back.
- Files saved now need Forge3D 0.68 or later to open (format 35).
- 316 unit tests (4 new: every kind's shape and size; rivets raised and sunk; rows,
  turning and a custom shape; saving and checks).

## 0.67.0 Beta — Slice 58: Hollow with drain holes (2026-11-19)

- **Hollow** (Features tab, beside Shell): for resin printing, takes the inside out of
  the selected shape, leaving walls of a set thickness (2 mm to start). Unlike Shell it
  works on **any** shape: sculpts, imported meshes, everything.
  - **Drain holes**: click the shape where each goes, or **Place Them for Me** (two at
    the lowest points as it sits, apart from each other). They show as red rods until
    Apply. **Remove Last** and **Clear**; hole size 3 mm to start.
  - **Make plugs to close the holes**: a short peg per hole, beside the model, the
    hole's size less your resin peg fit (from the tolerance test), as long as the wall
    is thick. They're joint parts (Rescale keeps their size).
  - A step in the history ("2 mm walls, 2 drain holes Ø3"): double-click it to change
    the walls or the holes; Remove the hollowing gives the solid back.
  - Parts nowhere thicker than two walls stay solid. Accurate to about a third of the
    wall thickness; a big part takes a few seconds.
  - Rescale Design keeps the walls (Keep wall thickness) and the holes (Keep joint
    sizes) if asked.
- Files saved now need Forge3D 0.67 or later to open (format 34).
- 312 unit tests (4 new: a box's walls and a drain hole; a sphere, and a slab too thin
  to hollow; holes placed low, plugs and checks; saving and rescaling).

## 0.66.0 Beta — Slice 57: Figure Guide (2026-11-19)

- **Figure Guide** (View tab, Pictures; and the View menu): a see-through mannequin on
  the plate to build a figure to, like a 3D reference image. Never printed or exported.
  - **Figure size**: a figure line's height (3.75, 5, 6, 7 or 12 inches) or any height
    typed in mm.
  - **Proportions**: Stylised (6 heads), Realistic (7.5), Heroic (8), Fashion (9) or
    any number of heads; the panel says how tall a head is.
  - **Where it stands**: X, Y and a turn. A new guide stands beside the model, and the
    view moves to show all of it.
  - **Pose**: ready poses (Standing, A-pose, T-pose, Walking, Action), then any joint:
    neck (nod, turn), waist (bend, twist), shoulders and hips (forward, out), elbows
    and knees (bend). It stays standing on the plate as the legs bend.
  - Show or hide it, or remove it. Every change can be undone (a run of changes to one
    setting is one step). Kept in the file: files saved now need Forge3D 0.66 or
    later to open (format 33).
- 308 unit tests (3 new: proportions from heads; posing, standing on the plate, turning
  and ranges; undo, merging and the file).

## 0.65.0 Beta — Slice 56: Rescale Design, keeping joint sizes (2026-11-19)

- **Tools → Rescale Design**: move a design to another scale.
  - Everything on the plate, or just the selected shapes.
  - **From one scale to another** (1:12 to 1:18, say), **to a new height**, or **by a
    percentage**. The parts grow or shrink together about the middle of their
    footprint, so what stands on the plate stays there. One undo step.
  - **Keep joint sizes**: joint parts move with the design but keep their size, and
    the joints cut into the shapes keep theirs (their spots move with the shape):
    ball and peg sockets, magnet pockets, Quick Hinge hinges and swivels, threads. The
    dialog says how many it found, and warns to check they still fit when shrinking.
  - **Keep wall thickness**: shapes hollowed with Shell keep their walls.
- **Joint parts**: a new tick box in Properties, **Joint part (keeps its size when
  rescaled)**, for any ball, peg or pin you make yourself. Already ticked for the
  balls, pegs and stand-in magnets from Quick Socket, Quick Hinge's tab, link and pin
  pieces, and Split's pegs, key holes and loose pins (made from now on).
  Saved in the file; older versions ignore it.
- 305 unit tests (4 new: a design shrinking together; a joint part kept and moved; a
  peg inside a combined shape and a socket step kept; Shell walls kept, and the joint
  part saved and undone).

## 0.64.1 Beta — Simplify by a number of triangles (2026-11-19)

- **Simplify** (Sculpt tab) was already there; its Properties now also take a number
  of **Triangles** to aim for, alongside Keep (%), and show how big an STL file it
  would make, then and before. Keep can now go down to 0.1 %, for very heavy sculpts.
- The to-do item "Simplify a mesh" is done by this.

## 0.64.0 Beta — Slice 55: Print Check (2026-11-19)

- **Print Check** (the Check group, next to Measure, on every tab): colours every part
  on the plate by what may not print well, the way it sits now. Nothing is changed.
  - **Thin walls** (red): places thinner than a set thickness (0.8 mm to start, up to
    5 mm), measured straight in from each face to the other side: fingers, cape edges,
    weapon tips.
  - **Overhangs** (blue): faces that lean out past a set angle from upright (45° to
    start), so they'll need supports. Faces resting on the part's bottom don't count.
  - Each can be turned off; the settings are remembered.
  - The panel lists each part with a problem: how much of it is too thin (and the
    thinnest place) and how much needs supports. Big meshes are measured in the
    background, on every core; overhangs show at once.
  - Done or Esc closes it. To try another way up, turn the part and check again.
- Esc now closes an open tool even when nothing is selected.
- 301 unit tests (4 new: a thin slab; a hollow box's walls; overhangs on and off the
  plate, tipped and at two angles; two thousand parts measured over the cores).

## 0.63.0 Beta — Slice 54: Magnet pockets (2026-11-19)

- **Quick Socket → Socket for: A magnet**: a round pocket for a magnet, for swappable
  heads, hands and accessories.
  - Standard sizes to pick (6×2, 5×1, 5×2, 4×2, 3×1, 3×2, 8×3, 10×2 mm) or **Other
    size**. The pocket is the magnet plus the fit, deep enough for the magnet to sit
    flush.
  - **Hidden under a skin**: a closed pocket under a thin skin (0.6 mm to start), for
    dropping the magnet in during a pause in the print.
  - **A matching pocket in the part it holds**: pick the part against the face (a head
    on a neck) and it gets its own pocket, lined up, in the same undo step. A reminder
    about the poles comes after.
  - **Add a Stand-in Magnet** adds a magnet-sized cylinder to see it in place.
  - The fit starts from the peg fit recorded with the tolerance test. No relief cuts.
- Pose Test lists magnets as joints that hold a part on without turning.
- Files with magnet pockets need Forge3D 0.63 or later to open (format 32).
- 297 unit tests (3 new: an open pocket's size; a buried pocket's skin left whole; the
  matching pocket found on the part against the face, Pose Test's joint, and the file).

## 0.62.0 Beta — Slice 53: Clicks and ridges (2026-11-19)

- **Clicks** (a ratchet) in Quick Hinge: **Clicks a turn** and **Click depth**.
  - Hinges: V-shaped ridges on both faces of the tab (or a double hinge's link), round
    the pin, and matching grooves in the fork's arms. Straight, and at every click, the
    ridges sit in the grooves with the fit all round; in between they press on the arms
    by the click depth less the fit, so the joint clicks round and holds a pose.
  - Swivels: ridges along the peg and grooves along the bore (the slit across the peg
    lets it squeeze round).
  - The click depth must be more than the fit; a tab or peg too small for that many
    clicks says so. Remembered for next time.
- **Ridges** in Quick Socket's ball sockets: **Ridges** and **Ridge height**. Ridges are
  left standing inside the cup, between any relief cuts, pressing on the ball by their
  height less the fit, for a stiffer hold.
- **Pose Test** rests a joint with clicks on its clicks (dragging or typing snaps to the
  nearest), and Find Range counts in clicks.
- The history says "8 clicks" or "6 ridges". Files with clicks or ridges need Forge3D
  0.62 or later to open (format 31).
- 294 unit tests (6 new: a hinge's ridges clear at every click and pressing between;
  a swivel's likewise; the settings checked; a ball socket's ridges pressing on the
  ball; clicks and ridges kept in the file; Pose Test's clicks).

## 0.61.0 Beta — Slice 52: Tolerance Test Print (2026-11-19)

- **Tools → Tolerance Test Print...**: find the fit that suits your printer, once.
  - **1. Make the test**: bars of holes for a round peg, snap-in cups for a ball, and
    holes for a hinge pin, at stepped fits (0.10 to 0.30 mm every 0.05 to start;
    from, to and step can be changed, up to 12), each labelled with raised digits
    (".15" is 0.15 mm of room all round), plus two test pegs, a ball on a stalk and two
    pins. The holes and cups are cut exactly as Quick Socket cuts them. Sizes can be set
    to the ones you use, and **Add to the Plate** puts it all beside what's there.
  - **2. Record what fit best**: for each printer (resin, FDM), the peg, ball and hinge
    pin fits that worked. **Use These Fits**: Quick Socket and Quick Hinge start from
    them whenever that printer is chosen (and when the socket's kind changes), and
    Split for Printing's pegs use the peg fit. The fit can still be changed each time.
- 288 unit tests (3 new: the fits and labels; the bars and pieces, closed, on the plate
  and apart; a test peg clearing each hole by its labelled fit, and a fatter one not).

## 0.60.0 Beta — Slice 51: Pose Test (2026-11-19)

- **Pose Test** (Features → Holes and Joints): turn a figure's joints to see how far
  they go before parts hit, without changing the parts.
  - The joints are found from the document: every Quick Hinge fork (each fork of a
    double hinge, with the link between them) and every Quick Socket (a ball turns any
    way; a round peg turns round its axis; a keyed peg just holds). The part that turns
    in each is the tab's part, or else the biggest part round the pin or ball (so not
    the pin itself).
  - **Drag a part** in the view to turn its joint (a hinge round its pin; a ball round
    your line of sight), or choose a joint in the list and type its angle (a ball:
    Bend, Bend sideways and Twist). Parts further out move with it; pins move with the
    part they're held in.
  - **Parts that hit** are tinted red, with the overlap shown bright red, and named in
    the panel. It's checked as soon as you stop moving, in the background, so dragging
    stays smooth on big meshes.
  - **Find Range**: turns a hinge or swivel each way from straight until parts hit and
    says how far it went (to the degree). If it hits straight away, it says why.
  - **Hold Still**: the biggest part is held still to start (a figure's body); click a
    part and Hold Still to hold another.
  - **Saved poses**: Save Pose... keeps the joints' angles by name, in the file (undo
    works); choose one to show it again; Delete forgets it. **Back to the Build Pose**
    straightens everything; **Done** shows the parts as built again.
- Files with saved poses need Forge3D 0.60 or later to open (format 30).
- 285 unit tests (5 new: a hinge's joint and its parts, the pin riding along; parts that
  hit, and the range to just before they do; a ball's three angles; a double hinge's
  link between two forks; saved poses kept, undone and saved in the file).

## 0.59.1 Beta — Scale Calculator, mask colours (2026-11-19)

- **Tools menu → Scale Calculator**: a real-world size in mm, cm, m, inches, feet or
  yards, at a scale of 1 : X, gives the size on the model in the unit you choose (a 6 ft
  person at 1:60 is 30.48 mm). It stays open beside the window while you work,
  remembers what you typed, and **Copy** puts the answer on the clipboard to paste
  into a size box. No ribbon tab.
- **Mask colours**: while painting a mask (Split by Mask, and sculpting's Mask brush)
  the shape is shown in two plain colours, black paint on yellow, evenly lit, so a
  shadow never looks like paint. Change either colour (or **Swap** or **Reset**) under
  **Colours while painting** in the Split by Mask panel; they're kept between runs.
- Reference Images' "Size from two points" takes yards too.
- 280 unit tests (the scale sums checked: 6 ft at 1:60 is 30.48 mm; yards).

## 0.59.0 Beta — Slice 50: Quick Hinge (2026-11-19)

- **Quick Hinge** (Features → Holes and Joints): a joint at the spot you click on the
  selected shape, sized to fit once printed.
  - **Single hinge**: a fork (a slot with a pin hole across it) cut into this part, and
    a tab with a rounded end that turns in it on a pin.
  - **Double hinge**: a fork in each part and a link between them with a pin at each
    end, so it bends further (knees, elbows).
  - **Swivel**: a bore with a groove at the bottom, and a peg with a lip that snaps into
    the groove (a slit across its end lets the lip squeeze through), for waists and
    wrists.
  - **The other half**, chosen each time: a **new shape in place** (the tab or peg, to
    Merge onto the other part or keep apart), or **made from another part** (pick it:
    its end is trimmed into the tab, or the peg goes on it, standing just clear of the
    fork's face). For a double hinge the link is always a shape of its own; the other
    part can get its fork too, lined up with the link.
  - **Pin**: printed (the default; a pin shape is added, cut to the part's width there),
    1.75 mm filament, or a wire or rod of a typed size. The holes are made bigger by the
    fit: snug in the fork's arms; in the tab, snug when **Stiff** (holds a pose) or with
    room to turn freely.
  - **Bends** both ways or one way only (the slot is cut deep on that side), **Turn**
    (which way the pin lies; +90° turns it a quarter), **Reach** (how far the slot and
    pin hole go out), **Center on the face**, and the printer and fit, remembered for
    next time.
  - One undo step for the lot. Double-click either half to change it: the other half
    changes with it. Big shapes show the cut in red while you set it up.
- Files with Quick Hinge need Forge3D 0.59 or later to open (format 29).
- 280 unit tests (6 new: the settings checked; the tab and pin clear of the fork and
  bending 90° both ways, or stopped one way; another part made into the tab, saved and
  opened again as a pair; a double hinge's link clear of both forks; a swivel's peg
  seated clear and caught by its lip; scaling keeps a filament pin's size).

## 0.58.0 Beta — Slice 49: Reference Images (2026-11-18)

- **Reference Images** (View → Pictures, or the View menu): a photo, drawing or model
  sheet for each side (front, back, top, bottom, left, right), standing behind the
  model to build to.
  - **Add Picture…** places it on the plate behind the model, a bit bigger than it,
    and turns the view to that side. **Replace Picture…** keeps its size and place.
  - **Size from two points**: type a length you know, click its two ends on the
    picture, and the picture is sized so they are that far apart. The length can be
    real with the model's scale (4.5 m at 1:48 is 93.75 mm on the model) or already to
    scale (91.2 mm, scale 1); mm, cm, m, inches or feet.
  - **Opacity**, **Show**, and a width, slide, distance behind and turn for each.
    Drag a picture in the view to move it.
  - **Active**: an active picture can be clicked (that opens the panel on it) and
    dragged like a shape. An inactive one is never in the way: clicks go straight
    through it to the shapes and the plate.
  - **Show Pictures** hides or shows them all at once.
  - A picture is seen from its own side only, and fades out as the view turns edge-on.
- Pictures are kept in the `.f3d` file (as they were, so nothing is lost), with every
  change undoable, but they are never exported, sent to the slicer or added to the
  custom shape library. Files with pictures need Forge3D 0.58 or later to open
  (format 28).
- 274 unit tests (7 new: each side's picture faces its own view; sizing from two points
  keeps the first one still; clicks go through inactive and hidden pictures; a new
  picture's place; one picture per side, undo; saved and opened again, and a broken
  picture left out).

## 0.57.0 Beta — Slice 48: Split by Mask (2026-11-18)

- **Split by Mask** (Design → Change): select a shape and paint over the part to cut
  off by dragging on it (the ring shows the brush; **[** and **]** change its size;
  hold **Ctrl** to rub paint out). **Apply** cuts the shape along the edge of the paint:
  - **Both pieces** (or just the painted piece, or just the rest), named "… (masked)"
    and "… (rest)", made as one undo step.
  - Each cut is closed with a **smooth cap**: a surface stretched across the edge like
    a membrane. Both pieces get the very same cap, facing opposite ways, so they fit
    back together exactly. A band painted round a part gives two cuts, each capped.
  - The cut follows the paint's edge closely: the surface is divided finely near it
    first, so even a box's big flat faces are cut along the curve.
  - **Undo Stroke** (or Ctrl+Z) and **Clear** while painting.
- The cut is a step in the shape's history: double-click it to paint more or rub some
  out, and both pieces change together (the other piece is hidden while you do).
  **Remove the cut** gives the whole shape back. The paint moves and grows with the
  shape when it's scaled.
- Files with Split by Mask need Forge3D 0.57 or later to open (format 27).
- 267 unit tests (4 new: which dab wins where they overlap; a box's corner cut off,
  the two pieces closed and adding up to the whole box; a band round a cylinder, two
  caps; Split by Mask on the plate: both pieces, changed together, saved, scaled,
  undone).

## 0.56.0 Beta — Slice 47: Join Parts (2026-11-18)

- **Join Parts** (Design → Arrange): moves one part so it joins another. Click the
  place on the part that moves, then where it goes on the other part, and it's shown
  there straight away; Apply moves it (one Undo puts it back).
  - What a click picks is worked out from where you click:
    - a **flat face**: its middle, facing out (faces go flat together, centred);
    - a **peg** (a round side sticking out): its tip, pointing along it (on meshes too);
    - a **hole**: its bottom, pointing out of the opening (a peg goes in to the bottom),
      also in shapes that have become meshes (with a Quick Socket, sculpting, an
      import...): the round side is found from the smooth patch of surface round the
      click;
    - a **ball**: its middle, on shapes made in Forge3D and on imported or sculpted
      meshes too (a mesh is checked for a ball round the spot clicked);
    - a **round cup**, or a **Quick Socket** in the part's history: where the ball's
      middle or the peg's end goes;
    - anywhere else on a mesh: the **spot** clicked, facing out.
  - **Gap** leaves room along the join. Into a Quick Socket peg socket it starts at
    the socket's fit, so the peg's end stops short of the bottom by that much and its
    shoulder meets the surface. **Across** slides it either way, **Turn** spins it
    round the line of the join (to face it the right way or line up a peg's flats),
    and **Flip** turns it end for end if it was worked out pointing the wrong way.
  - **Pick Again** changes either pick; clicking once both are picked changes where it
    goes.
  - **Keep them together (group them)**: once joined, the two are grouped, so moving
    or turning one moves the other. Joining onto a group adds to that group (it keeps
    its name), so a figure can be built up part by part. Separate takes them apart.
- **Quick Socket: Center on the face** (All, Top-Bottom, Left-Right) moves the socket
  to the exact middle of the face it's on.
- 263 unit tests (8 new: the move itself (gap, across, turn, flip); a face against a
  face; a peg into a drilled hole, touching nothing; a ball into a Quick Socket and a
  peg seated flush in its socket; a ball found on a mesh, and just the spot on a mesh
  box; a hole found in a shape that has become a mesh, and a peg on a mesh; grouping
  when kept together, and joining onto a group; a socket centred on its face).

## 0.55.1 Beta — Features tab (2026-11-18)

- **A Features tab**, after Design, so the Design tab isn't crowded: **Holes and
  Joints** (Hole, Thread, Quick Socket), **Surface** (Shell, Follow, Edges) and
  **Repeat** (Pattern). Design keeps Combine, Arrange, Sketch, Change and Place.
- The ribbon remembers the tab you were on by its name, so new tabs don't move you
  (the first time, it works out where you were from before).
- The tour points to the Features tab for holes, threads, sockets, shells and edges.
- Added to the to-do list: Split by Mask.

## 0.55.0 Beta — Slice 46: Quick Socket (2026-11-18)

- **Quick Socket** (Design tab → Features): select a shape, click the spot where the
  opening goes, and a socket is cut in there, square to the surface, sized to fit once
  printed. It works on imported and sculpted meshes as well as shapes made in
  Forge3D, and becomes a step in the shape's history (double-click it to change it, or
  click elsewhere to move it).
  - **Ball socket**: give the ball's diameter. **Snap-in** makes the opening narrower
    than the ball by the **grip** (10% to start), so it pops in and stays; **Open**
    lets the ball drop in, its top level with the surface.
  - **Peg socket**: round, square, hexagon or octagon (flats stop it turning), with its
    size and how far it goes in. **Turn** sets which way the flats face.
  - **Printer**: Resin or FDM sets the **fit** (0.1 or 0.2 mm to start), the room left
    all round and at the bottom of a peg socket. The ball or peg keeps its true size.
  - **Relief cuts**: 2 to 8 slots from the opening down through the socket's side, so
    it can open as the ball or peg goes in. Their width and depth can be set (depth on
    Auto: to the ball's middle, or half way down a peg).
  - **Add the Matching Ball / Peg** adds the ball or peg the socket takes, at its true
    size, beside the shapes.
  - The settings used last come back next time, so a figure's joints come out alike.
  - On shapes of over 300,000 triangles, the panel shows what will be cut away in red
    instead of the finished result, so changing the settings stays quick.
- Scaling a shape evenly scales its sockets too (so they still take a ball scaled with
  it); the fit stays as it is.
- Files with sockets need Forge3D 0.55 or later to open (format 26).
- 255 unit tests (7 new: how a ball sits; a ball and a hexagon peg seated in their
  sockets without touching, and the peg no longer fitting when the socket is turned;
  round and square pegs and relief cuts; a socket on the side of a moved and turned
  shape, saved and changed; scaling; a socket in an imported mesh at a clicked spot).

## 0.54.0 Beta — Slice 45: Custom shape library (2026-11-18)

- **Save Custom Shape** (Print/Save tab → Library, and the File menu): keeps the
  selected shapes in your library under a name you give. Saving under a name that's
  already there asks before replacing it.
- **Add Shape → Custom** (and Add → Custom) lists them. One comes in **at exactly the
  size it was saved**, beside what's on the plate, so a 3 mm ball and its 3.2 mm socket
  always come in at 3 and 3.2. One Undo takes it away again.
  - Each keeps its whole history (Subtract, Smooth, Sculpt...) and colour, so it can
    still be changed after it's added.
  - Several shapes saved together come in as they sat, keeping their own names; a
    single shape takes the name it has in the library.
  - Slow results (sculpting, Smooth, big imported meshes) are saved with the shape, so
    it comes in without being worked out again.
- **Manage Custom Shapes...** (at the bottom of the Custom menu): add, rename or delete
  (to the Recycle Bin) your shapes, open their folder, or keep them in another folder,
  such as one that's backed up or synced between computers. They're kept in
  Documents\Forge3D\Custom Shapes to start with, one .f3d file per shape, so they can
  also be copied in and out by hand.
- 248 unit tests (5 new: file names; a shape back at its saved size, beside the others,
  renamed and undone; history and how shapes sit together kept; saved results come
  with the shape; rename).

## 0.53.0 Beta — Slice 44: Faster sculpting on big meshes (2026-11-18)

- **Sculpting keeps up on meshes of a million triangles and more.** Each dab of the
  brush now changes only the part of the mesh under it, and only that part is sent to
  the graphics card:
  - The points of a mesh are numbered in order through space when sculpting starts, so
    a brush's points sit close together, in memory and on the graphics card.
  - Only the blocks of points and triangles a dab changed are sent (a few thousand
    points, not the whole mesh). The card keeps a quarter more room than the mesh
    needs, so detail added under the brush is sent on its own too.
  - Finding the surface under the cursor no longer re-files every moved triangle on
    every dab; they're found on their own list meanwhile and filed when you let go
    (a share on each dab in a very long stroke).
  - Big brushes work on several processor cores at once.
- Measured with a 10 mm Draw brush on 2 processor cores: on 1.8 million triangles a
  dab takes about 2 ms (about 5 ms while adding detail) and sends about 15,000 of the
  920,000 points; on 5.2 million triangles about 6.5 ms, the slowest under 20 ms.
  Before, each dab sent the whole stretch of points between the lowest and highest
  numbered point it touched: often most of the mesh.
- Files with sculpting from 0.52 open as before; their saved results are worked out
  again once (the points are numbered differently now), so the first open after
  updating takes a little longer.
- Fixed (Linux builds with Qt 6.4 only; Windows uses a newer Qt): the app could crash
  some time after sculpting, from a fault in that Qt version's form layout. The
  Properties panel no longer uses the part that triggers it.
- 243 unit tests (1 new: every point and triangle a dab changes is among those sent,
  and a small brush sends a small part of the mesh), plus a benchmark
  (`forge_tests "[.bench]"`, not run by default).

## 0.52.0 Beta — Slice 43: Lay out pieces on plates (2026-11-17)

- **Lay Out** (Print/Save → Prepare, and the Edit menu): sets the selected shapes (all
  of them if none are selected) side by side on the build plate, ready to print, in
  rows, biggest first. When they don't all fit, the rest go onto plate 2, 3... drawn
  beside plate 1. Two ways:
  - **Flattest Side Down** turns each shape onto the side with the most of it touching
    the plate first (it keeps the way it stands unless another side is clearly better).
  - **As They Stand** only moves them.
  Shapes turn a quarter on the plate when that fits better. Anything too big for the
  printer is left where it is, and the status bar says so. One Undo puts everything
  back.
- **Split to Fit → "Then lay the pieces out on plates"** (on by default, remembered):
  after cutting, each piece is laid on a cut face where it can be (pegs up, holes down,
  so they print round), or else its flattest side, and set out on the plates. Cutting
  and laying out are one undo step.
- **Plates 2, 3...** are drawn while something sits on them. A shape wholly on any
  plate isn't counted as off the plate.
- **Export** of shapes on more than one plate asks: **One File per Plate** ("Model -
  plate 1.3mf", "Model - plate 2.3mf"..., each plate's shapes where they'd sit on the
  printer) or **One File**.
- Fixed: a step made of several parts that failed half way (Split, Split to Fit,
  Duplicate, Import...) could undo the step before it as well when it tidied up. It
  now undoes only what it had done itself.
- 242 unit tests (4 new: flattest side; split pieces never on their pegs, standing on
  the cut when it's favoured; several plates with nothing too big moved; a failed step
  undone without touching the one before).

## 0.51.0 Beta — Slice 42: Split to Fit shows its cuts first; angled cuts (2026-11-17)

- **Split to Fit shows its cuts before making them.** Instead of a question box, a
  panel lists the planned cuts, and each one is drawn through the model in the view
  (the picked one yellow, with an arrow; the others blue).
  - **Move a cut**: drag its plane in the view, or pick it in the list and type its
    **Position**. **Lean** tilts it (up to 45°), **Lean around** says which way.
  - The panel says straight away whether every piece will still fit the printer, or
    which piece could be too long, which cuts cross, or which cut misses the model.
    Split still works if you want it anyway (it asks first).
  - **Let cuts lean (angled cuts)** plans again, letting each cut lean up to 30°
    where that cuts through less (along a leaning arm or neck, say). It's remembered.
    **Plan Again** forgets your changes.
  - **Split** makes the cuts as one undo step; **Cancel** or Esc leaves the model as it
    was.
- Cuts now go right through the model (each one splits every piece it passes through),
  so what you see is what you get. Before, each piece was cut on its own.
- **Pegs keep clear of the other cuts**, so a later cut no longer slices through the
  pegs and holes of an earlier one.
- Fixed: the arrow on the Split plane counted as a shape off the plate in the status
  bar.
- 238 unit tests (a new Split to Fit test covers planning, leaning, checking, moving,
  making, a grid of cuts and pegs kept clear of other cuts).

## 0.50.0 Beta — Slice 41: Open PLY and glTF / GLB (2026-11-17)

- **Import PLY** (what most 3D scanners and scanning apps save): text or binary, with
  any of the usual kinds of numbers. Faces with more than three corners are split into
  triangles. A scan coloured point by point comes in with its average colour. A PLY
  that's only points (a point cloud, no surface) is refused with a message saying to
  turn it into a mesh first. PLY has no units, so a tiny import offers to scale it, as
  STL does.
- **Import glTF and GLB** (models from the web, Blender, game tools): each part of the
  model comes in as its own shape, named as in the file, placed as the file places it,
  turned upright (glTF's "up" is Y, Forge3D's is Z) and converted from metres to
  millimetres, with no question about scale. A material's base colour becomes the
  shape's colour. A `.gltf` can keep its data inside it or in a `.bin` file beside it.
  Compressed (Draco / meshopt) and old version 1 files get a message saying to export
  them again.
- Import (Ctrl+I) and dragging files onto the window both take `.ply`, `.glb` and `.gltf`.
- Damaged PLY and glTF files are refused with a plain message (cut short, numbers that
  aren't numbers, points that don't exist, data running past the end).
- 237 unit tests (3 new: PLY text and binary, both byte orders; glTF / GLB embedded,
  separate and mirrored; a GLB import in millimetres with its colour).

## 0.49.0 Beta — Slice 40: Smooth, Extrude Down, Solid / See-Through / Wireframe (2026-11-17)

- **View → Look** (and the View tab): **Solid**, **See-Through** or **Wireframe**,
  remembered between sessions.
  - **Fixed:** shapes were drawn with their far faces in front of their near ones
    after the first moment, so they looked hollow, as if you could see into them. The
    view-cube and label drawing switched off depth testing, and it wasn't switched back
    on. **Solid** now draws shapes as they will print.
  - **See-Through** draws every shape half clear (far side first, then the near side),
    so you can see into it and what's behind it.
  - **Wireframe** draws the edges of every triangle.
- **Smooth** (Sculpt tab → Whole Shape): rounds off the whole surface of the selected
  shape, edges and corners included, keeping its volume. The triangles are evened out
  again every few rounds, so strong smoothing stays even (no lumps along the edges). It's a step: set **Strength**
  (1 takes the edge off, 10 rounds the shape right off) in Properties, or remove it
  with **Remove the smoothing**. Plain shapes are first evened out into small triangles.
- **Extrude Down** (Design tab → Place): stretches the underside of the selected shape
  straight down to the plate, filling everything below it (under a ball, a ledge, a
  figure's arms), so it prints without supports. It's a step too (**Remove the
  extrusion**); move the shape afterwards and the added part moves with it.
- On very big meshes (over a million triangles) Smooth and Extrude Down take several
  seconds.
- **Opening files is quick again with slow steps in them.** Saving now also keeps the
  finished triangles of every shape the mesh engine works out (Smooth, Extrude Down,
  sculpting, merges of imported meshes...), with a fingerprint of what they were made
  from. Opening the file uses them instead of working everything out again, unless the
  shape was changed since. Files get bigger by about the size of those shapes.
  Listing a shape's steps in Objects no longer works them all out either.
- File format 25 (for the two new steps): Forge3D 0.48 and older can't open files saved
  by this version.
- 234 unit tests (4 new: Smooth, and an even result at strength 10; Extrude Down on a
  lifted box, a ball, a T and a ring; results saved with the file and used on opening).

## 0.48.0 Beta — Slice 39: Colours (2026-11-17)

- **Colour** (Build tab, and right-click a shape in Objects): pick one of 14 filament
  colours (white, greys, black, red, orange, yellow, green, teal, blue, purple, pink,
  brown, gold), **More Colours…** for any colour, or **Automatic** to go back to the
  colour Forge3D gave it. It colours every selected object (a part picked inside a
  combined shape colours the whole object). One Undo puts the old colours back.
- Colours are **saved with your model**, and **written to 3MF** files (one standard 3MF
  material per colour, each object pointing at its own), for slicers and printers that
  print in more than one colour. 3MF files with colours keep them when imported.
- A combined shape, and every step on a shape (edges, holes, split, emboss…), now
  shows the colour of its first part instead of a new colour each time, until you
  give it one of its own.
- Older versions of Forge3D open these files too; they just don't show the colours.
- 230 unit tests (2 new: colours chosen, inherited, undone and saved; colours through
  3MF and back).

## 0.47.1 Beta — Code audit: damaged files and edge cases (2026-11-17)

No new features: a sweep for crashes, hangs and wrong behaviour at the edges.

- **Damaged project files can't crash Forge3D.** A sketch in a file that refers to a
  point, curve or radius that isn't there (or a rule on the wrong kind of curve) now
  stops the file opening with "The file is damaged…", where before it could crash.
  Numbers no Forge3D file would hold (over 10 km, or not a number) are refused the
  same way, where before they could make Forge3D work for ever.
- **Damaged STL / OBJ / 3MF files** give a plain message instead of a technical one
  (words where numbers should be, impossible point numbers, points that are not a
  number or absurdly far away), and a 3MF whose parts hold copies of copies past
  30 million triangles is refused instead of filling the memory.
- **Sizes that can't work are refused at once** instead of leaving Forge3D busy:
  shape sizes under 0.0001 mm or over 1 km; an edge rounding or chamfer bigger than
  the whole shape; a thread with more than 2000 turns (too fine a pitch for its
  length); more than 120 letters in one piece of text (the text boxes stop typing a
  little past that).
- **One shape that can't be built no longer hides the others**: it is left out of the
  view, the status bar names it, and every other shape still shows.
- **A last safety net**: an unexpected error in any step now shows "Something went
  wrong… Forge3D is still running" (with advice to save under a new name) instead of
  closing the app.
- **Backups**: deleting everything and leaving it now removes the backup copy, so an
  old version isn't offered back after a crash.
- Tests: a random Undo / Redo test (every state must match exactly), a damaged-file
  test for sketches and imports, and an optional file fuzzer (`[.fuzz]`) that changes
  every kind of value in saved documents. 228 unit tests.

## 0.47.0 Beta — Slice 38: Split for printing (2026-11-16)

- **Alignment pegs on Split** (Design → Split, keeping both halves): the cut is keyed so
  the pieces only go together one way when you glue them. On by default.
  - **Pegs on one piece**: tapered pegs stand out of one piece (with a level cut, the
    lower one, so both pieces still print the usual way up) into matching tapered
    holes in the other. The taper makes a peg easy to start in its hole.
  - **Loose pins**: holes in both pieces, and pins (tapered both ends) added beside
    the model to print separately, so every piece keeps a flat cut face to print on.
  - **Diameter** (5 mm), **length** (6 mm), **taper** (2°) and **clearance** (0.2 mm,
    added to the hole) can be changed, and are remembered.
  - Pegs go well inside the cut, clear of its edges and of any holes through it, with
    room behind them for the hole: two per piece of the cut (so it can't turn), three
    on a big one. A cut through two legs gets pegs in each leg. Where the cut has no
    room for a peg, smaller ones are tried; if none fits, a warning says the cut has no
    room for pegs, how much it would need, and offers **Undo the Split**.
- **Split to Fit** (Print/Save tab, Edit menu, and a **Smart Split** button in Split):
  cuts a shape too big for your printer (Build Plate Size) into pieces that each fit,
  as few as will do. Each cut is level or upright and goes where it cuts through
  least (through a thin neck rather than a thick end), and every cut is keyed. It
  says how many pieces first; one Undo puts it back.
- The fit warning now tells **too big** (orange-red: Split to Fit will help) from **off
  the plate** (amber: it would fit if moved onto the plate). The split pieces stay
  together, amber, so you can see how they fit; move one onto the plate to print it.
- 225 unit tests (3 new: keyed cuts, pins and small cuts, the smart split).

## 0.46.0 Beta — Slice 37: Dark theme (2026-11-16)

- **View → Theme**: **Follow Windows** (the first time: matches Windows' own light or
  dark app mode), **Light** or **Dark**. It switches straight away, no restart, and is
  remembered.
- In Dark, everything goes dark together: the menus, ribbon and panels, the 3D view and
  its grid, the sketcher, the view cube, measurement labels and the tour's notes. The
  ribbon's icons turn light.
- (Shapes keep their own colours either way.)

## 0.45.0 Beta — Slice 36: Sketch on the section's cut (2026-11-16)

- With **Section View** on, you can sketch on the flat cut it shows:
  - Select a shape, click **Sketch**, then click the **cut face** itself; or
  - **Sketch ▾ → The section view's cut** (with a shape selected, or with nothing
    selected for a sketch at that plane on the plate).
- The sketch opens on the cut's plane, exactly where the slider is, with the cut
  through the shape drawn in grey dashes to snap to: its walls, holes and hollows.
- What you make goes **into the part that shows** (The other way is set for you), so a
  **Pocket** cuts into the half you can see, from the inside: a hidden chamber, a
  channel, a slot from the middle. **Both ways** cuts or pads to both sides of the
  cut, and **Revolve** / **Groove** work as on the middle planes.
- The result is an ordinary step: double-click it to change the sketch. It stays where
  it was made if the section slider moves afterwards.

## 0.44.0 Beta — Slice 35: Backup settings, section clicks, measurement labels (2026-11-16)

- **Edit → Backup Copies…**: how often a backup copy of unsaved work is made, from
  **2 to 60 minutes**, or **off** altogether (unticking "Keep a backup copy of unsaved
  work"). Turning it off also removes this session's backup.
- **Section View and clicks**: with the view cut open, a click no longer picks a shape
  through the part that's hidden. It lands on what you can see: the cut face, the
  inside, or the shape behind. (Selecting, dragging, Lay on Face and Measure.)
- **Measure shows its numbers in the view**: the distance between the two things you
  picked is written on its green line (and centre to centre on the blue one), as well
  as in the panel.
- **Keep on Screen** (Measure panel): leaves that measurement showing and clears the
  picks, so you can measure something else and see several at once. Kept ones stay
  after Done. **Remove Kept** takes them away; they're also taken away when the model
  changes, since the numbers might no longer be true.
- The Quick Start guide's pictures show the new ribbon, and it mentions Orbit / Pan / Zoom
  on the View tab.
- 222 unit tests (1 new: picking with a section).

## 0.43.0 Beta — Slice 34: Backup copies and recovery (2026-11-16)

- While you work, Forge3D keeps a **backup copy** of a model with unsaved changes,
  refreshed every 2 minutes (only when something changed, and never in the middle of
  a drag). It's kept in Forge3D's own data folder, not beside your file, and your file
  is never touched.
- If Forge3D **didn't close properly** (a crash, a power cut, the computer restarting),
  the next start offers: **Recover** (opens the backup with its changes not yet saved,
  under the model's own name, so Save puts it back where it belongs), **Throw It
  Away**, or **Ask Me Next Time**.
- Saving, opening another model, starting a new one or closing normally removes the
  backup: there's nothing to recover then.
- Two Forge3D windows open at once each keep their own backup and don't offer each
  other's.

## 0.42.0 Beta — Slice 33: Does it fit the printer? (2026-11-16)

- **Build Plate Size** also has the **height** the printer can print (Z). Choosing a
  bed from the list fills in a usual height for it; check your printer's and change it
  if it differs. A faint box over the plate shows the space.
- Shapes that **don't fit** (reaching past the plate's edge, or above the height) are
  drawn **orange-red**, and the status bar says how many there are. Move, turn or
  shrink a shape and it goes back to its own colour as soon as it fits.
  - A shape turned at an angle is checked by its real outline, not its box.
  - Shapes sunk below the plate aren't flagged (slicers cut those off).
  - **Show shapes that don't fit in orange-red** in Build Plate Size turns it off.

## 0.41.0 Beta — Slice 32: Recent files, plate size, the ribbon (2026-11-16)

- **File → Open Recent**: the last six models opened or saved, newest first (press
  its number to open one). A file that has been moved or deleted is taken off the
  list when you pick it. **Clear This List** empties it.
- **Build Plate Size** (Edit menu, View menu, and the View tab): set the grid to your
  printer's bed, from a list of common sizes (180 × 180 up to 360 × 360 mm) or any
  size typed in. The plate now has a darker line round its edge, so it's easy to see
  whether a design fits. Remembered for every model.
- **The ribbon, reorganised**, with a new **View** tab:
  - **Build**: File, Add, Handles, Remove.
  - **Design**: Combine and Arrange (moved from Build), Sketch, Features, Change, and
    Place (Lay on Face / Sit on Plate, moved from Print).
  - **Sculpt**: Brushes, Triangles.
  - **View**: **Workspace** (Orbit, Pan, Zoom, Fit, Reset View), **Objects** (Section
    View) and **Plate** (Plate Size).
  - **Print/Save** (was Print): Save, Export, Send to Slicer.
  - **Check** (Measure) and **Undo** are on every tab.
- **Orbit / Pan / Zoom** (View tab): click one and dragging with the **left** button
  turns, slides or zooms the view, for a touchpad or a mouse without a middle button.
  It stays on (the button shows pressed) until you click it again; the right button,
  middle button and wheel keep working as always.
- The tour and the Quick Start guide's words follow the new tabs. (The guide's
  pictures still show the old ribbon.)

## 0.40.1 Beta — Section view for one shape (2026-11-16)

- Section View has a **Cut:** choice: **Everything on the plate** (as before) or
  **Only the selected shape**. With the second, just the shape you select is cut open
  and the others stay whole; click another shape to cut that one instead. With
  nothing selected, the last one stays cut. The slider then travels across that
  shape only.
- The Section View panel opens tall enough to show all of itself.

## 0.40.0 Beta — Slice 31: Section view (2026-11-16)

- **View → Section View**: cuts the view open so you can look inside a model: wall
  thicknesses, holes that don't go through, how parts sit inside each other. A small
  **Section View** panel opens under Objects:
  - **Cut across**: left to right (X), front to back (Y) or bottom to top (Z).
  - **Where**: a slider through the model, an exact position in mm, and **Middle of
    the model**.
  - **Show the other side** swaps which part is hidden.
- Cut faces are drawn in a flat, darker shade of the shape's colour.
- Only the view is cut. The model stays whole: saving, exporting and printing aren't
  affected, and every tool keeps working while the view is cut open. Close the panel
  (or untick View → Section View) to see everything again.
- Good to know: a click can still pick a shape through the part that's hidden.

## 0.39.0 Beta — Slice 30: Text in sketches (2026-11-16)

- **Text** tool in the sketcher (W): click where the words start, then type them and
  choose the **font**, bold / italic, the **letter height** (of a capital, in mm) and
  how far they're turned. The letters are drawn as outlines and are part of the
  sketch:
  - **Pad** a sketch of words: letters standing up. **Pocket** them on a face:
    engraved, with crisp flat-bottomed letters (and Taper works on them).
  - Words **inside an outline** are cut out of it, like a stencil or a nameplate with
    see-through letters.
- **Double-click** words to change them; drag them to move them; pick them and press
  Delete to remove them. The small square at their start is an ordinary sketch point,
  so dimensions (Across, Up) and rules can hold the words in place.
- Any font installed on the computer. A file opened on a computer without the font
  uses the default font instead.
- (For words that follow a curved surface, Emboss is still the tool; sketch words are
  flat.)
- 221 unit tests (2 new).

## 0.38.0 Beta — Slice 29: Taper (2026-11-16)

- **Taper** on pads and pockets (in the sketcher, under Length / Depth): an angle that
  leans the sides in as they go away from the sketch, the "draft" that moulded parts
  have. 0° is straight as before; a minus angle leans them out. Up to 60° either way.
  - A pad is full size at the sketch and narrower at its far end; a pocket gets
    narrower as it goes deeper. Round outlines become cones.
  - A hole inside the outline opens out as the outside narrows (the walls thin from
    both sides).
  - With **Both ways** it narrows each way from the sketch. **Through all** pockets
    stay straight.
  - If the angle is too steep for the length (the sides would meet before the end),
    a message says so.
- Change it later by double-clicking the pad or pocket. Made taller or shorter by its
  handles, a tapered shape keeps its shape (the angle follows); it resizes evenly
  across.
- (Chamfered edges were already there: Design → Edges → Chamfer or Bevel.)
- 219 unit tests (2 new).

## 0.37.0 Beta — Slice 28: Sketch tools (2026-11-16)

Four new tools on the sketcher's toolbar:

- **Trim** (X): click a piece of a line, arc or circle to take it away, back to where
  other lines cross it. The piece under the mouse shows red first. A line crossed
  twice splits in two (the halves stay in line); a circle becomes an arc; a line
  nothing crosses goes altogether. The new ends stay on the line that cut them.
- **Round corner** (Shift+R): pick corner points where two straight lines meet, give a
  radius, and each corner becomes an arc touching both lines. The radius is a
  dimension (double-click to change it). The old corner stays as a dashed helper
  corner, so sizes measured to it still hold.
- **Offset** (Shift+O): pick any line or curve of an outline and give a distance: the
  whole outline is copied that far out (a minus number: in). The copy is held that
  far from the original by **Gap** dimensions (double-click one to change it), so it
  follows when the original is dragged or resized.
- **Mirror** (M): pick things, Ctrl+click the line to mirror about last (or include one
  dashed helper line), and they're copied to the other side. The copy stays a mirror
  image when the original changes; points on the line are shared, so half a shape
  drawn against the line closes up. A mirror line that leans a little (up to 10°) is
  made upright or level first, and ends drawn on it (or all but) are put on it.
- Each tool is one Undo, and says why when it can't be done (a radius too big for the
  lines, an offset that would fold over itself).
- Files saved with 0.37 need 0.37 or later (file format 24: the Gap dimension).
- 217 unit tests (4 new: one for each tool).

## 0.36.0 Beta — Slice 27: Loft and sweep (2026-11-16)

- **Loft** (in the sketcher, **Make:**): blends one outline into others stacked above
  it, such as a square base to a round top, a vase or a funnel. Draw the first outline,
  click **Add one above** and change the copy into the next one at its height; the
  outlines either side show in grey. **Below** / **Above** move between them, **Remove
  this outline** takes one out, and **Straight sides** gives flat faces between them
  instead of a smooth blend.
- **Sweep** (in the sketcher, **Make:**): moves an outline along a path.
  - **Along: a path you draw**: draw the outline, click **Draw the path ▶** and draw
    the path standing up from it (lines and arcs, such as a pipe, a handle or a bent
    rod). Corners are rounded off.
  - **Along: a spiral**: a spring or coil. Draw the outline to one side of the up-down
    line; set **Pitch** (rise per turn), **Turns** and **left-hand**.
- Both are shapes in the history: double-click to change the outlines, heights, path
  or spiral. They resize evenly (keep proportions), and add, subtract and round off
  like other shapes.
- Files saved with 0.36 need 0.36 or later (file format 23).
- 213 unit tests (3 new: lofts, paths and springs, saving and resizing).

## 0.35.0 Beta — Slice 26: Threads (2026-11-16)

- **Thread** (Design tab): cuts a screw thread into a round face of a shape. Click the
  outside of a **peg** for a bolt-like outside thread, or the inside of a **hole** for a
  nut-like inside thread.
- **Thread size**: standard metric sizes M2 to M30 (ISO coarse pitches), suggested
  from the face you click (a hole: the size it was drilled for), or any diameter and
  pitch under **Other size**.
- **Fit** (0.2 mm to start) loosens it for printing: a peg's thread is made that much
  smaller all round, a hole's that much bigger, so printed parts screw together.
  **Left-hand** threads too.
- A preview before **Apply**; it's a step in the history (double-click to change), the
  thread follows when the peg or hole changes size, and it grows with the shape when
  it's resized evenly. It runs the length of the round face and stops at its ends, so
  it doesn't cut into what the peg stands on or the bottom of a hole.
- Threads are made with the mesh engine (like Emboss), so add them after rounding and
  other solid steps.
- Files saved with 0.35 need 0.35 or later (file format 22).
- 210 unit tests (2 new: sizes and round faces; an M6 peg and an M6 hole, left-hand
  threads, saving, a longer peg, resizing).

## 0.34.0 Beta — Slice 25: Measure (2026-11-14)

- **Measure** (on the Build, Design and Print tabs): click a **face**, an **edge** or a
  **corner** of a shape (hold **Shift** for an exact point; on imported meshes, points
  only). What's under the mouse lights up orange; what's picked turns red.
- One thing picked: a flat face's **area**; a round face's or edge's **diameter**
  (holes, pegs, cylinders); a straight edge's **length**; cones, balls and rings too;
  a point's position.
- Two things: the **distance** where they come nearest (drawn in green, with how far
  along X, Y and Z), the **angle** between them, whether they're **parallel** and how
  far **apart**, **centre to centre** of two holes, pegs or circles, and a hole's
  **centre to a face** (drawn in blue).
- A third click starts again; **Clear** too. Numbers can be selected and copied.
- 208 unit tests (2 new: faces and edges described; distances, angles and centres
  between them).

## 0.33.0 Beta — Slice 24: Pattern brush (2026-11-14)

- **Pattern** brush: presses a repeating pattern into the surface where you drag:
  **Scales**, **Hexagons**, **Woven cloth**, **Skin** or **Bricks**, or **Your own
  picture...** (light parts stand highest; it repeats side by side). **Pattern size**
  sets how wide one repeat is, Strength how deep it goes; Ctrl engraves it instead.
- Going over the same place again doesn't press it any deeper, so strokes can overlap
  freely; strokes that meet line up, and Mirror works (the other side mirrored).
- Detail is added under the brush finely enough for the pattern.
- Kept in the Sculpted step like any stroke (your own pictures are saved in the file),
  played again when the shape changes, and grows with the shape when it's resized.
- Files saved with 0.33 need 0.33 or later (file format 21).
- 206 unit tests (1 new: the built-in patterns repeat seamlessly; pressed in to their
  depth and no deeper; engraved; kept, played back and saved, with a picture of one's
  own).

## 0.32.0 Beta — Slice 23: Remesh and Simplify (2026-11-14)

- **Remesh** (in the Sculpt panel): makes the whole shape of even triangles of the
  **Triangle size** you set. Tidies up areas stretched by Snake hook or Grab, and thins
  out over-detailed ones. Kept as a step in the strokes, so it's done again when the
  shape under it changes; a mask comes along with it; Undo stroke takes it back.
- **Simplify** (Sculpt tab): fewer triangles for any big shape (imported scans and
  models, or sculpted shapes), keeping its look. It's a step: set **Keep: % of the
  triangles** in Properties (half to start); Properties shows the counts before and
  after. **Remove the simplifying** gives the full shape back. Closed shapes stay
  closed; flat areas lose triangles first, so edges stay sharp.
- Fixed: sculpting disappeared when the shape under it grew or shrank (a sphere made
  bigger): each stroke now starts from the nearest point of the surface as it is, so it
  stays on it.
- Fixed: Crease, Snake hook and mask strokes were read back from a file as Grab
  (0.31 was never published).
- Files saved with 0.32 need 0.32 or later (file format 20).
- 205 unit tests (6 new: remeshing evenly and keeping a mask; simplifying a sphere, a
  box and a raw tessellation; Simplify steps; every brush saved and read back; strokes
  on a sphere made bigger and smaller).

## 0.31.0 Beta — Slice 22: Mask, Crease and Snake hook (2026-11-14)

- **Mask** brush: paint over parts you want to protect (they turn dark); the other
  brushes leave them alone, or touch them less where the mask is light. Ctrl unpaints.
  **Clear mask** and **Invert mask** buttons work on the whole shape.
- **Crease** brush: cuts a sharp, narrow groove where you drag, for folds, seams and
  wrinkles. Ctrl makes a sharp ridge.
- **Snake hook** brush: pulls the surface out after the mouse, for horns, tails and
  tentacles; detail is added as it stretches, and it works with Mirror.
- All three are kept in the Sculpted step like the other strokes: the mask comes back
  when you double-click the step to add more, and Undo stroke takes back mask changes.
- Files saved with 0.31 need 0.31 or later (file format 19).
- 199 unit tests (1 new: Crease, Snake hook, and the mask painting, inverting and
  clearing, live and played back).

## 0.30.0 Beta — Slice 21: Sculpting kept in the history (2026-11-13)

- **Sculpting is now a step** in the shape's history, like Emboss or Shell, instead of
  turning the shape into a fixed mesh. Done adds a **Sculpted** step showing how many
  strokes it has.
- The strokes are kept, not just the result: **change a size, a hole or anything below
  the step and the strokes are made again** on the new shape, where they were.
- **Double-click the step** (or right-click → Change...) to add more strokes to it.
  Undo stroke takes back only the new ones; Esc leaves the step as it was.
- **Remove the sculpting** in Properties gives back the shape as it was before.
- The strokes stay on the part: **move or turn the shape inside the step** and they go
  with it (moving it is instant).
- Sculpting a shape that is rolled back puts the step in at the rollback bar.
- Saved in the file (format 18), and grows with the shape when it is resized evenly.
- 198 unit tests (2 new: strokes played again give exactly the live result, follow a
  longer box, survive saving and resizing; mirrored strokes stay at the corners when
  the box inside is moved, turned and the whole resized).

## 0.29.0 Beta — Slice 20: View cube (2026-11-13)

- A **view cube** in the top-right corner of the 3D view, like FreeCAD's: it turns with
  the view, its sides labelled Front, Back, Left, Right, Top and Bottom, so you can
  always see which way you're looking.
  - Click a **side** to look straight at it, an **edge** to look from between two sides,
    a **corner** for a three-quarter view. The view turns smoothly there.
  - Under it: **turn 90° left**, **home** (back to the starting view) and **turn 90°
    right**.
  - The piece under the mouse lights up blue.
- **View → View Cube** shows or hides it (remembered).

## 0.28.0 Beta — Slice 19: Detail where you sculpt (2026-11-13)

- **Add detail where I sculpt** (on by default): as a brush goes over the shape, the
  triangles under it are split finer, so strokes stay crisp without making the whole
  shape heavy. **Finest detail** (mm) sets how small they get; a big brush adds coarser
  ones (a twelfth of its size), a small one finer.
- A new starting **Detail: Low (about 40,000 triangles)**, for building detail only
  where you sculpt.
- **Finding the spot under the mouse is about 2,000 times faster** on big meshes (a grid
  of the triangles instead of testing every one): the brush ring keeps up even at High.
- Undo stroke takes back added detail too.
- 196 unit tests (1 new: detail added under the brush only, the surface still closed,
  and the grid finding the right spot).

## 0.27.0 Beta — Slice 18: More brushes and symmetry (2026-11-13)

- Five new sculpting brushes (Brush, with a line under it saying what each does):
  - **Inflate**: swells the surface out like a balloon, each spot along its own facing
    (Ctrl: shrinks).
  - **Flatten**: presses an area flat.
  - **Pinch**: draws the surface together under the brush, for sharp creases and edges
    (Ctrl: pushes apart).
  - **Clay**: builds up in flat layers, like strips of clay (Ctrl: digs out).
  - **Grab**: pulls a whole area along with the mouse, like soft toffee; it moves across
    a plane facing you, so turn the view to pull another way.
- **Mirror** X (left-right), Y (front-back) and Z (up-down), across the middle of the
  shape: whatever a brush does on one side happens on the other too, Grab included. Tick
  more than one for 4 or 8 copies.
- Shift still smooths with any brush, and Ctrl gives the opposite (Draw, Inflate,
  Pinch, Clay).
- 195 unit tests (2 new: each new brush; mirrored dabs and a mirrored Grab).

## 0.26.0 Beta — Slice 17: Sculpting prototype (2026-11-13)

The first step of Phase 2, to try out how sculpting feels and how fast it is.

- **Sculpt tab → Sculpt**: select one shape, click Sculpt, and push and pull its surface
  like clay. The shape is divided into fine triangles first (**Detail**: Medium, about
  150,000, or High, about 500,000).
  - **Draw** pushes the surface out where you drag; hold **Ctrl** to push in.
  - **Smooth** evens it out; hold **Shift** with Draw to smooth without switching.
  - **Size** (the brush's radius, also **[** and **]**) and **Strength**. An orange
    ring shows the brush on the surface.
  - **Undo stroke** (or Ctrl+Z) takes back the last strokes; **Done** keeps the result;
    **Cancel** (Esc) leaves the shape as it was.
- Prototype limits: the sculpted shape becomes a mesh (like an imported one), so its
  earlier steps can't be changed afterwards (Undo after Done puts everything back).
  No symmetry, masking or other brushes yet.
- Only the part of the shape the brush moves is sent to the graphics card again, so
  strokes stay quick on big meshes.
- Mesh shapes now say "A mesh: N triangles" in Properties (was "Imported").
- 193 unit tests (3 new: welding and splitting keep a shape closed; Draw, inverted Draw
  and Smooth; a dab on 800,000 triangles in a few milliseconds).

## 0.25.0 Beta — Slice 16: the first public release (2026-11-13)

- **An installer**: `Forge3D-0.25.0-Setup.exe` installs Forge3D just for you (no
  administrator needed) or for everyone on the PC, adds it to the Start menu (and the
  desktop, if you tick it), lets `.f3d` files open in Forge3D with a double-click, and
  can be removed from Windows Settings → Apps. A **portable zip** runs without
  installing.
- **Releases on GitHub**: pushing a version tag builds and publishes both on the
  Releases page, with release notes (see docs/RELEASING.md).
- **Forge3D's own icon**: a blue tile with a cube, on the program, the window, the
  taskbar and `.f3d` files.
- **Check for Updates** (Help menu). The first time Forge3D starts (after the tour) it
  asks whether to check at each start; **Help → Check for Updates at Start** changes
  that. It only asks GitHub for the list of versions. A newer one shows as a link in the
  status bar (at start) or a message with a Download button (from the menu).
- The version reads "0.25.0 Beta" in the title bar and About.
- 190 unit tests (2 new: comparing versions; finding the newest release in GitHub's
  list, skipping drafts).

## 0.24.1 — Settings are remembered (2026-11-13)

- The tour came back every time Forge3D started, even after finishing it. Some
  preferences were being kept somewhere Windows doesn't allow without an organisation
  name, so they were quietly never saved. Now everything is kept with the rest of
  Forge3D's preferences (HKEY_CURRENT_USER\Software\Forge3D). This also fixes Forge3D
  forgetting:
  - which slicer Send to Slicer uses (it asked again each time Forge3D started),
  - the folder and file type you last exported to, and the folder you last imported from,
  - which ribbon tab was open.

## 0.24.0 — Slice 15: Quick start (2026-11-13)

- **Help → Quick Start Guide**: an illustrated walk-through of a first print (a key tag
  with a hole and your name on it, about ten minutes), in its own window beside
  Forge3D so you can follow along. The same guide is on GitHub as
  [docs/QUICK_START.md](docs/QUICK_START.md).
- **A guided tour** the first time Forge3D starts (and any time from **Help → Take the
  Tour**): nine short notes, each pointing at the part of the window it's about (Add
  Shape, Properties, the handles, Subtract, Objects, Emboss, Send to Slicer), with
  Back / Next / Skip. The window keeps working while it's open.
- **Properties scrolls** when it's taller than the window (a big shape's settings, or
  Emboss with a picture), instead of making the window taller than a laptop screen.
  Fixes Forge3D opening taller than the screen on 768- and 900-pixel-high displays.

## 0.23.0 — Slice 14: Icons (2026-11-13)

- Every ribbon button has a picture now, with its name underneath (like 3D Builder):
  clean dark-grey line drawings with one blue accent, 32 px. Greyed-out buttons show
  greyed pictures.
- The same pictures sit beside the commands in the menus, and **Add Shape** shows a
  little picture of each shape (box, cylinder, sphere, cone, torus, tube, wedge,
  pyramid, text).
- On a dark Windows theme the lines turn light so they stay easy to see.
- The pictures are drawn from small SVG files built into Forge3D (nothing extra to
  install).

## 0.22.0 — Slice 13: Phase 1 polish (2026-11-13)

- **Lay on Face** (Print tab → Place): click it, then click any face of a shape; the
  shape turns the least it needs to so that face lies flat on the plate (the way you'd
  print it), staying where it is across the plate. One undo step. The handles hide while
  you pick; Esc cancels.
- **Sit on Plate** is now in the ribbon too (Print → Place), and works on several
  selected shapes at once.
- **A first step on an empty plate**: a note over the view says how to start (Add
  Shape, the Add menu, Import, or drop a file); it goes once there's something on the
  plate.
- **The ribbon fits narrower windows**: rather than squashing the button names, a row
  that doesn't fit scrolls sideways (a scroll bar appears under it). Undo / Redo keep
  their short names in the ribbon (what they'd undo shows when you point at them), so
  the ribbon doesn't change width as you work. The window starts no bigger than the
  screen.
- **Double-click in Objects** opens a step every time, even when its row wasn't
  selected yet (the first click used to rebuild the list and lose the double-click).
  Double-clicking a row with nothing to open (a Merge, say) opens or closes it instead.
- 188 unit tests (1 new: Lay on Face onto a box's end, its top, and a wedge's slope).

## 0.21.0 — Slice 12: Emboss a picture (2026-11-13)

- **Emboss** now takes a picture as well as words: choose **Emboss: A picture (logo or
  photo)** at the top of the panel, then **Choose a picture...** (PNG, JPG, BMP, GIF or
  SVG).
  - **Logo (one height)**: the dark parts are traced to a clean, smooth outline (holes
    kept) and raised or engraved all at one depth. **Where dark ends** (a slider) sets
    which greys count; **Invert** makes the light parts the shape instead.
  - **Photo (shades become heights)**: every shade becomes a height, darkest standing
    out the full depth and white not at all (a carved / lithophane look). **Invert**
    makes the light parts stand highest.
  - **Width** (the height follows the picture's shape), **Depth**, **Turn**, Raised or
    Engraved, and **Center on the face**, as for words. Live preview.
- Like words, a picture follows the surface: flat faces, round cylinders and spheres,
  and over edges onto the next face. Too wide to go round the shape is refused with a
  message.
- It's a step in the history: double-click it (or **Change the picture...** in
  Properties) to change the picture or its settings, or click to move it. Resizing the
  shape evenly grows the picture with it.
- The picture is kept inside the `.f3d` file (as grey, at most 1000 pixels on its longest
  side), so the file opens anywhere. File format version 17. Older files still open.
- Emboss (words too) now notices when something would wrap all the way round a shape and
  run into itself, instead of making a broken shape.
- 187 unit tests (5 new: tracing logos, holes and inverting; photo reliefs; pictures on
  a box and round a cylinder, raised and engraved; too wide to go round; saving, opening
  and resizing).

## 0.20.2 — Long Follow grooves cut cleanly (2026-11-13)

- Changing a Follow groove's path to a longer line round a cylinder could make it look
  like a ridge, or cut nothing at all, even with Groove chosen. Two causes, both fixed:
  - for some lengths the cut quietly removed nothing; it now uses a small tolerance and
    cuts every time;
  - a path that goes past all the way round (or doubles back) runs the groove through
    itself, which can't be made into a sound shape. It's now refused with "The path
    runs back over itself…" (shown in the Follow panel, Apply greyed) instead of giving
    a broken shape.
- A groove that removes nothing, a ridge that adds nothing, or a result with a hollow
  inside is now reported as a failure instead of being kept.
- 182 unit tests (1 new: grooves and ridges 40–140 mm round a cylinder).

## 0.20.1 — Overlapping pattern copies no longer hang (2026-11-13)

- Repeating a Follow groove round a circle froze Forge3D for about two minutes and then
  gave a broken shape, when the copies overlapped or nearly touched. The copies are now
  joined with a small tolerance and in parallel, so the same pattern takes a second or
  two and comes out sound.
- Safety nets: if making the copies takes more than 30 seconds it stops with "Making
  the copies took too long…"; if the result isn't a sound shape the step is refused
  with "The copies overlap in a way that can't be made into a sound shape…". In the
  Pattern panel either shows as the message (Apply greyed).
- 181 unit tests (1 new: Follow grooves round a cylinder, apart and overlapping into a
  ring, checked sound, the right amount removed and fast).

## 0.20.0 — Slice 11: Patterns (2026-11-13)

- **Pattern** (Design → Features, and Build → Arrange): select a shape and choose what to
  repeat:
  - **The whole shape**: copies side by side, kept together as one object;
  - **Its last step**: the hole set, pad, pocket, revolve, groove, Follow groove /
    ridge, or any shape merged or subtracted, repeated on the same part (the choice
    shown by name; it starts here when the last step is one of those).
  Then **In a row** (direction, the other way, how many, spacing), **In a grid** (two
  directions) or **Round a circle** (turning round a line across / front to back /
  straight up through a centre you set; how many; 360° spreads them evenly, less
  spreads them over that angle). Live preview.
- **Linked**: change the original (the hole's size, the pad's sketch, the groove's
  path) and every copy follows. It's a step in the history: double-click to change
  the count, spacing or circle. Resizing the shape stretches the spacing with it.
  Roll back to an earlier feature to repeat that one instead.
- File format version 16. Older files still open.
- 180 unit tests (2 new: rows, grids and circles of shapes; holes repeated and linked,
  through all, round a circle; a Follow groove repeated).

## 0.19.1 — Follow no longer hangs off the edge (2026-11-12)

- A Follow path that runs off the edge of the face it's drawn on (a circle bigger than
  the box, or a shape made smaller than its groove) froze Forge3D. Now the path is
  checked as it's laid: where the surface turns a sharp corner, or the path can go no
  further, it stops at once with "The path runs off the edge of the surface…". In the
  Follow panel that shows as the message (Apply greyed); after resizing, the shape
  shows without the groove and the step is marked ⚠ with the reason, as other
  steps that can't be made. Rounded edges are still crossed.
- Long paths are laid faster (fewer points in each fitted curve).
- 178 unit tests (1 new).

## 0.19.0 — Slice 10: Follow (grooves and ridges along a path) (2026-11-12)

- **Follow** (Design tab → Features): pick a shape, click the spot on its surface
  where the path goes, and draw the path in the sketcher (lines, arcs, circles,
  slots; joined or not; open or closed). Then choose:
  - **Groove** (cut in) or **Ridge** (raised);
  - the shape across the path: **Round**, **Square**, **V**, or **My own** (drawn in
    the sketcher: across to the sides, up out of the surface, the dashed line is the
    surface);
  - width and depth (or height).
  On a flat face the path stays exactly as drawn; on a curved surface it is laid over
  the surface from the spot you clicked, bending round with it (round a cylinder,
  over a dome). The cross-section stays upright to the surface all along. The path
  shows in orange with a live preview; clicking the shape again moves the path there.
- It's a step in the shape's history: double-click it to change the settings, the
  path or the cross-section. It stays on the same face when the shape is resized.
- File format version 15. Older files still open.
- 177 unit tests (2 new: straight, ring, ridge, V, drawn cross-section, closed
  outline with corners, resizing, saving, and a path round a cylinder).

## 0.18.0 — Slice 9: middle planes and the ribbon (2026-11-12)

- **Sketch on a middle plane**: the Sketch button's arrow offers the front, side or top
  plane through the middle of the selected shape (or of the plate, with nothing
  selected). Where the plane cuts the shape is shown dashed, to see and snap to.
  This is what Groove and Revolve need for round parts: draw a groove's outline at
  a cylinder's edge, a helper line up its middle, and Groove cuts a ring all the way
  round. (On a flat face, Groove spins round a line lying on the face, which is why it
  made two dents there.)
- Pocket can now go **both ways** (half each side of the sketch), handy from a middle
  plane.
- **Ribbon**: the toolbar is now tabs of grouped buttons, so nothing falls off the
  edge:
  - **Build**: File, Undo, Add, Handles, Combine, Arrange, Remove;
  - **Design**: Sketch (with the planes), Hole, Shell, Edges, Split, Emboss;
  - **Sculpt**: coming in a later phase;
  - **Print**: Export, Send to Slicer.
  The tab you were on is remembered. Menus and shortcuts are unchanged.
- 175 unit tests (1 new: a groove round a cylinder from its front middle plane).

## 0.17.0 — Slice 8: Revolve, Hole, Shell (2026-11-12)

- **Revolve** (in the sketch's **Make:** list): spins the outline round a helper line
  (pick the line, or have just one): knobs, bottles, wheels. Angle, the other way,
  both ways. On the plate the sketch is the side view, standing up, and the shape sits
  on the plate. On a face, **Groove** cuts it in instead.
- **Hole** (new button): pick a shape, click a flat face where the holes go (each click
  adds one), then choose:
  - **Type**: plain, counterbored (flat step for a bolt head) or countersunk (cone for
    a flat-head screw);
  - **Size**: M2 to M12 (fills in every size), made for a bolt to pass through
    (clearance) or for cutting a thread (tap drill); or Custom, typed;
  - **Depth**, or **Through all**.
  Spots can be typed (mm from the face's middle), removed, or placed exactly in a
  sketch (**Place exactly...**: points with dimensions and rules). The preview shows
  the holes as they'll be. Double-click the Drilled step later to change them.
- **Shell** (new button): hollows the selected shape out to walls of a set thickness.
  Click the faces to leave open (the top of a box makes a cup), or none for a sealed
  hollow; walls inside or outside. Open faces are kept when the shape is resized.
  Double-click the step to change it.
- Sketcher: a **Point** tool (P), for hole spots; deleting a line keeps points that
  stand on their own.
- File format version 14. Older files still open.
- 174 unit tests (5 new).

## 0.16.0 — Slice 7: Sketches, Pad and Pocket (2026-11-12)

- **Sketch** (new button): draw a flat outline and push it out (**Pad**) or cut it in
  (**Pocket**). With nothing selected the sketch goes on the plate; with a shape
  selected, click the flat face to draw on (its outline is shown dashed to snap to).
- **Drawing**: Line (L, one after another; click the first point to close), Rectangle
  (R), Circle (C), Arc (A), Slot (S). Points snap to other points, the face's corners
  and the grid. Drag points, lines and circle edges to change them. **Helper** (G)
  turns lines into dashed helper lines that rules can use but the shape ignores.
- **Rules** on what's picked: Horizontal (H), Vertical (V), Parallel, Perpendicular,
  Equal (E), Tangent (T), Coincident (O), Symmetric, Lock. Lines drawn nearly level or
  upright get Horizontal / Vertical by themselves; rectangles and slots come with
  theirs. A rule that fights the others is refused.
- **Dimensions** (D): a line's length, two points' distance, a circle's radius, two
  lines' angle; **Across** (Shift+H) and **Up** (Shift+V) measure one way only (one
  point: from the sketch's origin). Typed when added; double-click one to change it,
  and the sketch follows.
- The sketch turns **green** when every size and place is set; the panel says how many
  ways it can still move. Loose ends of an open outline show in red.
- **Finish**: Pad (length, the other way, both ways) or, on a face, Pocket (depth,
  the other way, Through all). On a face the pad is merged into the shape (or the
  pocket subtracted), as one step in its history. Undo / Redo inside the sketch are
  the sketch's own; one Undo afterwards takes the whole pad or pocket away.
- **Change a sketch later**: double-click the pad (or its Pad / Pocket step) in Objects,
  or right-click → Change.... Resizing a pad with the handles scales its sketch.
- File format version 13 (sketches and pads). Older files still open.
- 169 unit tests (8 new).

## 0.15.1 — Slice 6 fixes (2026-11-12)

- **Rounded / chamfered edges survive resizing.** Each picked edge also remembers
  where it sits within the shape's box and which way its face points, so making the
  box under a rounding much taller (or wider) keeps the same edges rounded, and
  Change the edges... shows them picked. (A box rounded on top used to lose its
  rounding once it was made 8 mm or more taller.)
- **Subtract → Through all** (tick box in Properties): straight tools (box, cylinder,
  tube, text) reach right through the shape along their own height, whatever size the
  shape becomes. Works on imported meshes too.
- **Emboss → Center on the face**: All, Top-Bottom, Left-Right (as the words read).
  New words start in the middle of the face you're looking at. Clicking still moves
  them anywhere.
- 161 unit tests (3 new).

## 0.15.0 — Slice 6: History (2026-11-12)

- **The Objects panel shows how each object was made.** Open an object to see its
  steps, oldest first (Box 1 → Rounded 1 → Subtract 1), each with a short description
  ("4 edges rounded R2", "minus Cylinder 1"). Shapes a step used as tools are listed
  under it.
- **Double-click a step to change it**: a shape's size (in Properties), the edges of a
  rounding, the words of an emboss, a split's cut.
- **Right-click a step** to switch it off or on, change a Merge / Subtract / Intersect
  into another, roll back to it, or delete it (tools go back on the plate).
- **Rollback bar**: drag it up the history to see the object as it was at an earlier
  step. Edges and Emboss added while rolled back go in at the bar. Drag the bar to the
  bottom (or right-click → Roll forward) to bring every step back. Merge, Split,
  Mirror and Group wait until the object is rolled forward.
- A step that can't be done any more (e.g. a rounding whose edges an earlier chamfer
  changed) is marked ⚠ with the reason and left out, instead of the object vanishing.
- File format version 12. Older files still open.
- 158 unit tests (4 new).

## 0.14.1 — Fillets on outside edges (coves) (2026-11-12)

- **Fillet now works on outside edges too:** it cuts a curved hollow (a cove), as if a
  cylinder of the radius, centred on the edge, were subtracted. Inside corners are
  filled as before; one Fillet can do both.
- Straight edges, round rims (a cylinder's top) and other curves all work. Picked edges
  that meet at a corner join smoothly.
- 154 unit tests.

## 0.14.0 — Slice 5e: Edges (2026-11-12)

- **Edges tool** (toolbar, Edit menu) for solid shapes, with four kinds:
  - **Rounding**: outside edges turned into a curve of a set radius (R1, R2...).
  - **Fillet**: inside corners filled with a curve of a set radius.
  - **Chamfer**: the corner cut off flat, the same distance back on both faces.
  - **Bevel**: a flat slope a set width across the face you pick, at a set angle to it.
- Pick edges in the view: they light up as the mouse passes; click to pick or drop
  one. Click a face to pick all its edges (click again to drop them). **All edges**
  picks every edge the kind can go on. Rounding only offers outside edges and Fillet
  only inside corners.
- The view shows the result as you pick and change sizes; sizes too big for the
  shape get a plain message instead.
- The result stays editable: **Change the edges...** in Properties (kind, size, other
  edges), or **Sharp edges again** to get the plain shape back. Picks follow the shape
  when it is moved, resized, or the shape under it is changed.
- Not for imported meshes (or shapes made with them): a message says so.
- File format version 11. Older files still open.
- 154 unit tests (3 new).

## 0.13.1 — Slice 5d fixes: Emboss on balls and big models; stacked letters (2026-11-12)

- **Words keep their size on a ball.** Embossed words used to squeeze together and
  break up towards the ends of a long line on a sphere. The baseline now runs round the
  surface first and each letter stands straight up from it, like a sticker smoothed on.
- **Emboss on big models is quick.** Finding where the letters go only looks at the
  triangles near them and follows the surface from triangle to triangle. On shapes over
  150,000 triangles the preview shows the words in orange on top of the shape, and the
  cut is made once, when you click Emboss / Apply.
- Words longer than the way round a shape (e.g. right round a small box) are refused
  instead of running into themselves.
- **Stack the letters (top to bottom)**: a new tick box for the Text shape and Emboss.
  Each letter stands upright under the one before, like a sign on a post.
- Saved files keep the stacked setting (older files open as before).
- 151 unit tests.

## 0.13.0 — Slice 5d: Text and Emboss (2026-11-11)

- **Text shape** (Add → Text): 3D letters lying flat on the plate, in any font installed
  on the PC. Properties has the words, font, Bold, Italic and Letter height; Width,
  Depth and Thickness stretch it like a box. Typing more words makes the block longer;
  the letters keep their size.
- **Emboss** (toolbar, Edit menu): puts raised or engraved words on the selected shape.
  The words start on the side facing you; click anywhere on the shape to move them.
  Choose the words, font, bold / italic, letter height, depth, turn, and raised or
  engraved; the view shows the result as you change things.
- Embossed words **follow the surface**: each letter stands the same depth out of (or
  into) the surface under it, and lines wrap round curves such as a cylinder or ball,
  keeping their width. Works on imported meshes too.
- Words that would hang off the edge of a shape are refused with a message in the panel.
- The result stays editable: select it and click **Change the words...** in Properties
  (or **Remove the words** to get the shape back). Resizing it evenly resizes the words.
- File format version 10 (text shapes and emboss results). Older files still open.
- Core: `Text.h` (fonts, `makeText`, `withText`, `flatLetters`), `Emboss.h`
  (`emboss::letters`, `surfaceUnder`, `embossSpec`, `withEmboss`),
  `Document::previewMesh()`, `TextSpec`, `EmbossText`, `BooleanOp::Emboss`.
- 151 unit tests (4 new).

## 0.12.0 — Slice 5c: Mesh engine (2026-11-11)

- **Big imported meshes now combine quickly.** Merge, Subtract, Intersect, Split,
  Mirror and Group on an imported shape (or anything made with one) use a mesh engine
  (Manifold) instead of the solid-modelling kernel. Subtracting a box from a 1.3 million
  triangle scan takes about 4 seconds the first time (most of that is reading the mesh
  in once) and about 1 second after; it used to freeze.
- Moving a shape inside such a result re-cuts it in about a second.
- The "this may take minutes" question from 0.11.0 is gone: it's no longer needed.
- Import repair is about 2.5x faster on big meshes (1.3M triangles: under 2 s).
- Exporting big meshes is about 5x faster.
- Primitives combined with a mesh are turned into fine triangles (within 0.01 mm), so
  results are watertight and export cleanly.
- Core: `MeshKernel.h` (`MeshSolid`, `meshkernel::` operations),
  `Document::usesMeshEngine()`, `meshSolid()`, `localBounds()`, `previewResult()`.
  New dependency: Manifold 3 (Apache-2.0).
- 147 unit tests (4 new).

## 0.11.0 — Slice 5b: Import with repair (2026-11-11)

- **Import** (File menu, toolbar, Ctrl+I): adds shapes from **STL** (binary or text),
  **3MF** (every object, with its name; components, transforms and units handled) and
  **OBJ** (one shape per object / group; polygons split into triangles). Pick several
  files at once, or **drag files onto the window** (dropping a .f3d opens it).
- **Automatic repair** on the way in: duplicate points joined, empty and repeated
  triangles removed, triangles turned to match their neighbours, inside-out pieces
  turned the right way, holes filled. A message lists what was repaired.
- Imported shapes land on the plate, to the right of what's there (several shapes from
  one file keep their places relative to each other), named after the file or object.
- They work like any shape: move, turn, **resize** (Width / Depth / Height, handles,
  Uniform), Mirror, Duplicate, Group, Align, Export, and **Merge / Subtract / Intersect /
  Split** with other shapes. One that can't be made watertight can be moved, resized
  and exported, but not combined or split (Properties says so).
- Saved inside the .f3d file (file format version 9). Older files still open.
- **Units**: STL and OBJ files don't record their units. If one comes in under 2 mm
  across (usually saved in metres, e.g. from Blender, or in inches), Forge3D asks
  which units it was made in and scales it (metres x1000, inches x25.4, cm x10, or keep).
- Typing a size now always changes the field you typed in. (Before, a size the box
  couldn't show exactly, such as 0.003 mm, could be changed instead, and your number
  seemed to reset.)
- Combining, splitting, mirroring or grouping more than 20,000 triangles of imported
  mesh asks first, since it can take minutes, and logs when it starts.
- Sample files for testing are in `test-sheets/samples`.
- Core: `MeshSpec` / `MeshData`, Import.h (`readStl`, `readObj`, `read3mf`,
  `repairMesh`, `importFile`), `makeMeshSolid()`.
- 142 unit tests (4 new).

## 0.10.0 — Slice 5a: Export and Send to Slicer (2026-11-11)

- **Export** (File menu, toolbar, Ctrl+E): saves the selected shapes, or everything if
  nothing is selected, as **3MF** (best for slicers: keeps names and millimetres),
  **STL** (binary) or **OBJ**. Fine triangles (within 0.01 mm of the true surface);
  points shared between triangles so the files are watertight.
- **Send to Slicer** (File menu, toolbar): writes a 3MF to a temporary folder and opens
  it in your slicer. The first time, pick from the slicers found on the PC (PrusaSlicer,
  Bambu Studio, OrcaSlicer, Cura, Creality Print, SuperSlicer), the program Windows uses
  for .3mf files, or browse to any program. **File > Choose Slicer...** changes it.
- If a shape's surface isn't closed, Export says which one.
- The folder and file type used last are remembered.
- Core: Export.h (`exportMeshes`, `writeMeshes`, `formatForPath`).
- 138 unit tests (4 new); the 3MF files were also checked with an independent reader
  (trimesh): watertight, right way out, names kept.

## 0.9.0 — Slice 4c: Duplicate, Mirror, Group, move several (2026-11-11)

- **Duplicate** (Ctrl+D, toolbar): copies of the selected shapes, placed to the right of
  everything on the plate. Combined shapes are copied with all their parts.
- **Copy / Cut / Paste** (Ctrl+C / Ctrl+X / Ctrl+V, Edit menu). Paste after Copy lands
  clear of everything; the first Paste after Cut puts the shapes back where they were.
- **Mirror** (toolbar dropdown, Edit menu): flip the selected shapes in place, left /
  right, front / back or upside down. "Remove the mirror" (Properties) flips it back.
- **Group** (Ctrl+G): shapes move, turn and resize as one without merging. **Ungroup**
  (Properties, Separate, or Ctrl+Shift+G).
- **Several shapes at once**: with two or more selected, the Move and Rotate handles
  appear at their shared middle and move / turn them together (one Undo); dragging one
  of them on the plate slides them all. To resize several together, Group them.
- Fixed: long hints (e.g. "2 shapes selected...") no longer widen the Properties panel.
- File format version 8 (Mirror and Group). Older files still open.
- Core: `BooleanOp::Mirror` / `Group`, Arrange.h (`captureTree`, `cloneTree`,
  `addCopies`, `clearOfPlate`, `mirrorBodies`, `groupBodies`).
- 134 unit tests (5 new).

## 0.8.0 — Slice 4b: handles everywhere (2026-11-11)

- **Parts inside combined shapes get handles.** Select a part in Objects (e.g. the
  cylinder inside "Merge 1"): Move, Rotate and Resize (W / E / R) work on it in place,
  along the plate's directions, and the combined shape rebuilds as you drag. Esc during
  a drag puts it back; one Undo per drag.
- **Combined shapes get Resize handles.** Drag a face handle to stretch the whole shape;
  the opposite side stays still. Everything inside stretches with it (a round peg on a
  block stretched along X becomes oval). With **Uniform** on, it scales evenly.
- Stretching one way only isn't possible when a part inside is turned at an odd angle
  (or for a torus across its ring): the shape then scales evenly and the status bar
  says why.
- Split halves stretch with their cut.
- Core: `scaledTree()` / `scaledSpec()` (Scale.h), `EditBodiesCommand`,
  `movedOnPlate()` and `rotatedAboutPlateAxis()` for parts inside a shape.
- 129 unit tests (6 new).

## 0.7.1 — Drag the Split plane (2026-11-11)

- In the Split tool, **drag the yellow plane** (or its arrow) to slide it along its
  direction. Snaps to 1 mm; hold Alt to move freely; Esc during the drag puts it back.
  The slider and the "From the middle" field follow.
- While the Split tool is open, clicking in the view no longer changes the selection
  (and so no longer closes the tool by accident). Cancel or Esc leaves.
- After a split, the arrow-side half is selected on its own, so the Move / Rotate /
  Resize handles (and W / E / R) work on it straight away, as after Merge.

## 0.7.0 — Slice 4a: Split (2026-11-11)

- **Split** (toolbar and Edit menu): select one shape, click Split, and a see-through
  yellow plane with an arrow appears through its middle. In the panel on the right:
  - **Direction**: Flat, Across X, Across Y, or any tilt around X and Y.
  - **Position**: a slider (end to end of the shape) or a typed distance.
  - **Keep**: both halves as two shapes, or only one side.
  - **Split** cuts; **Cancel** or Esc leaves without cutting. One Undo puts the shape back.
- Halves are named after their side ("Box 1 (top)", "Box 1 (bottom)", left/right,
  front/back) and stay editable: open one in Objects to change the original shape.
- **Move the cut...** (Properties of a half) reopens the plane to change where that half
  was cut. **Remove the cut** gives back the whole shape.
- Splitting a combined shape works too; keeping both halves copies all its parts.
- File format version 7. Older files still open.
- Fixed: the "empty plate" hint still mentioned Add Box / Add Cylinder.
- Core: `BooleanOp::Split` with a plane, `splitBody()`, `duplicateTree()`,
  `Document::setBoolean()` (EditBodyCommand now updates a result's settings too).
- 123 unit tests (8 new).

## 0.6.1 — Oval shapes and the pyramid (2026-11-11)

- **Pyramid** in Add Shape: base width and depth, top width and depth, height. Top 0 x 0
  is a point; one of them 0 is a roof-like ridge; both above 0 is a flat top.
- **Oval radii** for every round shape, like the cylinder already had:
  - Sphere: Radius X, Y and Z (eggs and squashed balls).
  - Cone: bottom radius X / Y and top radius X / Y.
  - Torus: ring radius X / Y (an oval ring), tube radius across and up (Z).
  - Tube: outer radius X / Y and inner radius X / Y.
- The **Round** checkbox now appears for all of these. Ticked, the X / Y radii (a
  sphere: all three) change together, in Properties and with the Resize handles; ticking
  it on an oval shape makes it round again. Unticked, each radius changes on its own.
- File format version 6. Files from 0.6.0 (format 5) still open.
- 115 unit tests (4 new; the shape tests now cover every oval and pyramid variant).

## 0.6.0 — Slice 3d: shape library (2026-11-11)

- **Add Shape** dropdown in the toolbar (and a new **Add** menu) replaces Add Box / Add
  Cylinder: Box, Cylinder, **Sphere**, **Cone**, **Torus**, **Tube**, **Wedge**.
- Every new shape has its own Size fields in Properties, works with the Resize handles
  (a sphere stays a sphere; a cone keeps its taper; a tube keeps its wall thickness; a
  torus side handle widens the whole ring, the top handle thickens it), Uniform scale,
  Merge / Subtract / Intersect, Align Shapes, Save and Open.
- A cone's top (or bottom) radius can be 0 for a point, or more for a flat cut-off top.
- Sizes that can't work are refused with a message (e.g. a tube's hole bigger than the
  tube, a torus with no hole).
- File format version 5 (adds the new shape types). Older files still open.
- Core: one table per shape (`specFields()`, `specValue()`, `setSpecValue()`, `scaled()`,
  `defaultSpec()`), so the panel, files and scaling handle every shape the same way;
  `halfExtents()`.
- 111 unit tests (7 new).

## 0.5.1 — Turning centre and Align Shapes (2026-11-11)

- **Combined shapes turn about what you see.** Gizmo rings and typed angles turn a
  Merge, Subtract or Intersect result about the centre of its actual solid; cut-away
  shapes don't count. A cube with a taller cylinder subtracted turns about the cube's
  middle. The gizmo sits there too.
- **Align Shapes** (toolbar dropdown and Edit menu). Select shape 1, Ctrl+click shape 2
  (or more), then pick: **Meet At Face**; **Align Face Center XYZ / X / Y / Z** (halfway
  in); **Center XYZ / X / Y / Z**. Shape 1 stays put. One Undo step per align.
- Shape bounds are now exact for tilted shapes, so **Sit on plate** puts a tilted cylinder
  exactly on the plate.
- Core: `Document::visibleCentre()`, `shapeBounds()`, `withRotation()`, a
  `rotatedAboutPlateAxis()` overload taking a centre, and `Align.h`.
- 104 unit tests (8 new).

## 0.5.0 — Slice 3c: combine shapes (2026-11-11)

- **Multi-select**: Ctrl+click in the view or the Objects list adds or removes shapes.
  The order you pick them in is kept.
- **Merge**, **Subtract** (keeps the first shape picked, cuts the others out of it) and
  **Intersect** in the toolbar and Edit menu. Exact solids from OpenCASCADE, with faces on
  the same surface unified so merges have no seams. Combining shapes that would leave
  nothing (e.g. Intersect of shapes that don't touch) is refused with a message.
- **Results stay editable**: the Objects panel is now a tree; a result holds its parts.
  Select a part to see it see-through in place and edit its size and position in
  Properties; the result rebuilds. Results can be combined again (nesting).
- **Separate** (toolbar or Properties) splits a result back into its parts, each left
  where it appeared, even after the result was moved or turned.
- Move and Rotate work on results with the gizmo; Resize handles are not shown for results.
- Delete removes a result with all its parts; parts can't be deleted on their own.
- File format version 4 stores results (operation, parts, pivot).
- Core: `BooleanSpec` on `Body`; the document tracks which result each part belongs to,
  caches exact shapes, and rebuilds results when a part changes. `CombineCommand`,
  `SeparateCommand`, `placementFromTransform()`.
- 96 unit tests (13 new).

## 0.4.2 — Fix (2026-11-11)

- Round checkbox now unticks when Undo, Redo or a typed radius turns the selected cylinder
  oval (found in test sheet 3b2, check 15).

## 0.4.1 — Uniform scale and elliptical cylinders (2026-11-11)

- **Uniform scale**: toolbar / Edit menu toggle (key **U**) and a matching checkbox in
  Properties → Size. Resize handles and typed sizes then scale every dimension by the same
  factor. The opposite side stays put and the base stays on the plate.
- **Elliptical cylinders**: cylinders have **Radius X** and **Radius Y**. With **Round**
  ticked (the default for round cylinders), both change together; untick it to change
  each on its own. Ticking Round again makes the cylinder round using Radius X. Built as an
  exact elliptic extrusion in OpenCASCADE (a true circular cylinder when the radii match).
- Resize handles on a box's sides now keep the opposite side fixed at base level, so
  uniform scaling from a side handle does not push the body into the plate.
- File format version 3: cylinders store radiusX and radiusY. Older files open with round
  cylinders.
- Properties: no blank gap under a box's sizes after showing a cylinder.
- 83 unit tests (6 new).

## 0.4.0 — Slice 3b (2026-11-11)

- Left-drag any body to slide it across the plate (selects it too).
- Gizmo around the selected body, with three tools in the toolbar and Edit menu:
  **Move (W)** arrows along X / Y / Z, **Rotate (E)** rings around X / Y / Z (about the
  plate's axes, through the body's centre), **Resize (R)** a handle on each face; the
  opposite face stays put (cylinders: radius grows around the centre line).
- Hover highlight on handles; the dragged handle turns yellow and the others fade.
- Snapping (toolbar **Snap**, on by default): 1 mm moves, 15° turns, whole-mm sizes.
  Hold **Alt** while dragging to move freely.
- Every drag is one undo step (`EditBodyCommand`); **Esc** during a drag cancels it.
- Live status while dragging ("Move X 12.0 mm", "Rotate around Z 45°", "Resize Height 37 mm").
- Core: `eulerXYZ()`, `rotatedAboutPlateAxis()`, `resizedFace()`, `dimension()`.
- View: `Gizmo` (screen-constant geometry, hit testing) and drag maths
  (`closestOnLine`, `intersectPlane`, `screenAngle`, `snapTo`).
- 77 unit tests (18 new).

## 0.3.1 — Slice 3a revision (2026-11-11)

- Rotation about all three axes: Properties has a Rotation group (Around X, Y, Z). Turns
  are applied X, then Y, then Z, about the plate's fixed axes, around the body's centre.
- **Sit on plate** button: moves the selected body so its lowest point touches the plate.
- One transform (`core/Transform.h`, `placementTransform`) now drives drawing, picking and
  bounds, so what you see is exactly what you click.
- File format version 2: placements store rotationX, rotationY and rotationZ. Version 1
  files still open (no tilt).
- A file passed on the command line opens after the main window appears, so error
  messages have a window behind them.
- 59 unit tests (10 new: transforms, tilted bounds and picking, sit on plate, format v1/v2).

## 0.3.0 — Slice 3a (2026-11-11)

- Selection: left-click a body to select it (cyan glow); click empty space or press Esc to
  clear. New bodies are selected as they are added. Selection is not part of undo.
- Objects panel (left): every body by name; click to select.
- Properties panel (right): name, size (box width/depth/height, cylinder radius/height) and
  position (X, Y, lift, rotation). Each typed change is its own undo step.
- Delete key / Delete button removes the selected body.
- `.f3d` files: a zip holding `document.json` (format version 1, units mm). File → New, Open,
  Save, Save As; Save / Discard / Cancel before losing changes; file name in the title;
  last folder remembered. Saving writes a temporary file first, so a failed save never
  damages the previous file. Damaged, foreign or newer-format files give a clear message.
- Opening a `.f3d` passed on the command line (drag a file onto Forge3D.exe).
- Ray picking in core (`Picking.h`); `Document::replaceAll()`; `SetPlacementCommand` can be
  non-merging for typed values.
- Log records Undo, Redo, Saved and Opened.
- New dependencies: miniz (zip) and nlohmann-json.
- 49 unit tests (15 new: picking, file format, camera rays, typed moves).

## 0.2.0 — Slice 2 (2026-11-10)

- `Document`: an ordered list of bodies (box or cylinder parameters, placement, name),
  with change notifications, unique naming, input validation, and a geometry cache that
  re-tessellates only when a body's parameters change.
- Commands: Add, Delete, Move, Resize, Rename, and Macro (several changes as one step).
- `CommandStack`: one undo history for everything, with merging of repeated moves
  (for drags), macros, a 200-step limit, and saved-state tracking.
- Viewport draws any number of bodies, each in its own colour, and re-uploads only
  meshes that changed.
- Edit menu and toolbar: Undo / Redo with labels ("Undo Add Box"), Ctrl+Z, Ctrl+Y and
  Ctrl+Shift+Z. `*` in the title for unsaved changes; File → New and closing ask first.
- Temporary test tools: Add Box, Add Cylinder, Make Last Taller, Delete Last, Clear Plate.
- Startup timing (`Startup:` lines) and one `Command:` line per edit in the log.
- `--demo-scene` start-up option for screenshots.
- 34 unit tests (21 new for the document and undo stack).

## 0.1.0 — Slice 1 (2026-11-10)

- CMake + vcpkg project with presets for Windows (Debug, Release) and Linux (dev checks).
- `forge_core`: box and cylinder primitives (OpenCASCADE) and B-rep → triangle mesh tessellation.
- `forge_view`: Z-up orbit camera (orbit, pan, zoom, fit).
- Forge3D app: Qt 6 window with an OpenGL 3.3 viewport, 220 mm build-plate grid with X/Y axes,
  and a 40 × 30 × 20 mm starter box.
- Navigation: right-drag orbit, middle-drag or Shift+right-drag pan, wheel zoom, F fit, Home reset.
- Log file and Windows crash dumps under `%LOCALAPPDATA%\Forge3D`.
- `--screenshot <file>` option for automated visual checks.
- 13 unit tests (primitives, tessellation, camera).
- GitHub Actions Windows build that runs the tests and uploads a ready-to-run zip.
