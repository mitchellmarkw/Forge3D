# Test sheet: 0.185.0, Slice 178: Make Solid; Brick Figure's long hair solid

Time needed: about 20 minutes.

## Get the build

Open the pull request **Make Solid; Brick Figure's long hair solid**, open its Windows build check, download
`Forge3D-windows-x64-…`. (It includes slice 177: merge #243 first.)

## Make Solid

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Import your hollow bust scan; Sculpt tab | **Make Solid** in Whole Shape, beside Simplify | |
| 2 | Select the scan; Make Solid | A wait cursor, then "Made solid..." in the status bar; the outside looks the same | |
| 3 | Properties | **Seal gaps up to:** Automatic; **Fill what's open underneath** ticked; the history says "fine cracks sealed, open underneath filled" | |
| 4 | Split or Split to Fit it through the middle (or look at it in your slicer) | Solid all through: no inner wall, no empty inside | |
| 5 | Untick Fill what's open underneath | If the bust was open at the bottom, its inside is hollow again; if closed, still solid | |
| 6 | Import a scan that's just a surface with holes (open edges) | Make Solid works on it (it isn't refused as "not watertight"); the result is closed and solid | |
| 7 | Set Seal gaps up to a few mm | Bigger holes closed too | |
| 8 | A solid shape that isn't hollow (a box); Make Solid | It stays as it was | |
| 9 | Properties: **Make it hollow again** | The scan back as it was | |
| 10 | Save, close, open | The Make Solid step is still there, with its settings | |

## Long hair

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 11 | Your bearded scan, made solid; Brick Figure; Choose the head by: The flat cut, and long hair painted below it | The hint ends "A hollow scan? Make it solid first (Sculpt, Make Solid)." | |
| 12 | Paint the Hair...: paint the beard below the cut; Use This Mask | The beard on the preview's head **solid**, not speckled | |
| 13 | Look at it from below | The beard solid all through, squared off where the torso goes | |
| 14 | The same on the scan **not** made solid | The beard still a solid shape (its walls), not speckled; the head hollow inside as the scan is | |
