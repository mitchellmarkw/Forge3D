# Test sheet: Forge3D Scenery 0.17 — Playsets, and moving shapes

Time needed: about 20 minutes, plus a test print if you like.

## Get the build

Open the pull request **Scenery 0.17: playsets and moving shapes**, open its Windows build check, download
`Forge3D-Scenery-windows-x64-…`.

## Moving shapes

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Add any building; click it in Objects | Red, green and blue arrows at its middle | |
| 2 | Click empty plate, then click the building in the view | The arrows go, then come back (it's picked in Objects too) | |
| 3 | Drag the red arrow | The building and its roof slide along X together; the status bar shows how far | |
| 4 | Edit > Undo | Back where it was, in one step | |
| 5 | Pick just the roof; drag the blue arrow up | The roof lifts off alone | |
| 6 | Double-click the building, change its height, Apply | The roof is back on top | |

## Playset building

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 7 | New Building; Wall height 6500; tick **Open back (playset)** | **Storey height** appears under it | |
| 8 | Add Building; turn the view round to the back (+Y) | No back wall; the side walls run to the back; the roof still on | |
| 9 | Look inside | A ledge along the side and front walls at about 3 m, a planked floor on it ("Building floor1") | |
| 10 | Pick the floor; drag the green arrow back, then forward again | It slides out the back clear of everything, and back onto the ledges | |
| 11 | Storey height 2000 | Two floors; then 3500: one | |
| 12 | Wall height 2800 (one storey) | No floors, no ledges; still open at the back | |
| 13 | L, T, U and Courtyard shapes, playset | Every wall facing the back is gone; floors fill every wing | |
| 14 | Add a door and windows on the side walls | They cut through the ledges cleanly where they cross | |

## Playset towers

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 15 | Playset building; Add Tower at a back corner; Height 11000; tick Hollow, then **Open back (playset)** | The list says ", hollow, open back"; the tower's back half is gone down its middle | |
| 16 | Floors: Drop-in; Between floors: Ladders | Half floors on ledges; hatches left and right of the front, alternating; ladders stop just under the hatch above | |
| 17 | Pick a tower floor; drag it back out with the green arrow | It slides out clear | |
| 18 | Between floors: Spiral stair | A stair going back and forth along the front half, a flight a storey; floors beside it on legs | |
| 19 | Top: Conical roof | The roof is cut in half too, its own piece | |
| 20 | A square tower the same way | The same, square | |
| 21 | A tower on the front corner, not set to open | Whole, as before, though the building is a playset | |
| 22 | Untick the building's Open back | The back wall comes back; its floors go; the tower stays open | |
| 23 | Save, close, open | Both Open backs and the Storey height kept | |
| 24 | (Optional) Print a small playset building and its floor | The floor slides in from behind and sits level on the ledges | |
