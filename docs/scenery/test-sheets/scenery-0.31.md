# Test sheet: Forge3D Scenery 0.31 — Split to Fit cuts in the right places

Time needed: about 5 minutes.

## Get the build

Open the pull request **Scenery 0.31: Split to Fit cuts between openings, terrain in tiles**, open its Windows
build check, download `Forge3D-Scenery-windows-x64-…`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | New Building, Width 16000 mm (scale 1:35); Add Window several times along the front; Add Building | A long building with a row of windows | |
| 2 | Pick it; Split to Fit | The panel says the cuts keep clear of its doors, windows and gateways; every plane between two windows, not through one | |
| 3 | Plan Again; tick "Let cuts lean" | Still clear of the windows | |
| 4 | Split | No window cut in half; its roof cut along the same lines | |
| 5 | Undo. New Wall or Fence: a long wall (several times the plate); add a gateway in its middle; Split to Fit | The cut beside the gateway's block, not through it (unless the plate is too small to avoid it) | |
| 6 | New Terrain, 20000 × 12000 mm; Split to Fit | "cut evenly, into tiles the same size"; the planes evenly spaced, straight | |
| 7 | Split | Tiles all the same size | |
| 8 | A fairy house too big (a scale like 1:6); Split to Fit | The cuts clear of its door and windows | |
