# Test sheet: Forge3D Scenery 0.12.0 — Doors, windows and slits on towers

Time needed: about 15 minutes.

## Get the build

Open the pull request **Slice 122: Scenery doors, windows and slits on towers (Scenery 0.12.0, Forge3D 0.130.0)**,
open its Windows build check, download `Forge3D-Scenery-windows-x64-…` (and `Forge3D-windows-x64-…` for the last step).

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Run Scenery; scale 1:35; New Building; Stone blocks; Roof: None; Add Tower; click the front-right corner's post | A round tower on that corner | |
| 2 | Add Window; click the tower's outside | A window set into the tower; the list says "Window, tower 1, ..."; the tower is no longer picked | |
| 3 | Top: Round arch; tick Arch stones; Height 1500 | An arched window; its frame, sill and stones wrap round the tower's curve (none sticking out flat) | |
| 4 | Drag the window round the tower | It slides round the curve, and up and down | |
| 5 | Add Slit; click the tower elsewhere; Kind: Cross slit | A cross slit set into the tower | |
| 6 | Add Door; click the tower near the ground | A door at the tower's foot | |
| 7 | Click the tower itself (not an opening); drag it to another corner | The tower moves, its window, slit and door with it | |
| 8 | Add Tower at another corner; Tower shape: Square; add a window to one of its sides | A window on that side; drag it toward a corner: it stops short of it | |
| 9 | Drag it round the square tower's corner | It goes onto the next side | |
| 10 | Pick tower 1 in the towers list; Remove Tower | Tower 1 and its openings are gone; the square tower's window now says "tower 1" | |
| 11 | Add Door or Window on the building's walls | They still work as before | |
| 12 | Add Building; double-click it; Change | Every opening is where it was, on its tower or wall | |
| 13 | Save; open in Forge3D 0.130; open again in Scenery; Change | It shows in Forge3D; Change still opens it | |
