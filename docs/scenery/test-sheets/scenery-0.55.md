# Test sheet: Forge3D Scenery 0.55 — Set on Terrain; level pads

Time needed: about 10 minutes.

## Get the build

Open the pull request **Scenery 0.55: Set on Terrain; level pads**, open its Windows build check, download
`Forge3D-Scenery-windows-x64-…`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | New Terrain, Width 12000, Depth 9000, Hill height 1500; Add Terrain | A hilly piece | |
| 2 | New Building, Width 3000, Depth 2500; Add Building; drag it over the terrain, onto a slope | It's in the ground on one side, in the air on the other | |
| 3 | **Set on Terrain** (under Turn Right 90°) | The ground under it cut level into the hill (or built up), its sides sloping off; the building and its roof standing on it | |
| 4 | Undo | The terrain and building back as they were | |
| 5 | Redo; Turn the building 30°; Set on Terrain again | The pad turned with it; the old pad gone | |
| 6 | New Rock; Add; drag it over the terrain; **Edit > Set on Terrain** (Ctrl+Shift+T) | It sits down on the ground (its lowest under it); no pad | |
| 7 | The same with a tree, and a fairy house (a fairy house gets a pad) | On the ground; the fairy house on a pad | |
| 8 | Pick something off the terrain; Set on Terrain | A note: there's no terrain under it | |
| 9 | Double-click the terrain; pick the Level pad | Width, Length and Turn shown; change them, it follows | |
| 10 | **Add Level Pad**; click on a hill | A level pad there | |
| 11 | Save; reopen | Pads kept | |
