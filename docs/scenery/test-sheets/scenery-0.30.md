# Test sheet: Forge3D Scenery 0.30 — Split to Fit

Time needed: about 10 minutes.

## Get the build

Open the pull request **Scenery 0.30: Split to Fit**, open its Windows build check, download
`Forge3D-Scenery-windows-x64-…`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | New Building; Width 60000 mm (or a scale like 1:24 so it's bigger than your plate); Add Building | A building longer than the plate | |
| 2 | Pick it in Objects; click **Split to Fit** on the ribbon | The Split to Fit panel on the right: the building's size and your printer's, the cuts it would make (a plane in the view for each, the picked one yellow with an arrow), "✓ Every piece will fit the printer", and that its roof is cut along the same lines | |
| 3 | Drag the yellow plane along the building | The cut moves with it; the panel's Position follows; the ✓ turns to a ⚠ if a piece would no longer fit | |
| 4 | Type a Position, or set a Lean | The plane moves or leans to match | |
| 5 | Tick "Let cuts lean"; then Plan Again | The cuts planned again (leaning where that cuts through less); Plan Again puts back the planned cuts | |
| 6 | Esc | The panel closes, nothing cut | |
| 7 | Pick the **roof** in Objects; Split to Fit | It splits the building (the title says the building), its roof with it | |
| 8 | Leave "Then lay the pieces out on plates" ticked; click Split | The walls and the roof in pieces ("Building (left)", "Building roof (right)"…), laid out on the plate (and more plates beside it if needed); the status bar says how many pieces and keys | |
| 9 | Look at a cut face (on a thicker piece, e.g. a roof or a stump) | A peg on one piece, a matching hole in the other | |
| 10 | Pick a piece; Change | Change is greyed (a piece isn't a building to change) | |
| 11 | Undo (Ctrl+Z) once | The building and its roof back in one piece each, where they were | |
| 12 | Split a fairy house, a rock or a terrain piece that's too big | The same | |
| 13 | Pick a small shape that fits; Split to Fit | "already fits your printer: there's nothing to split" | |
| 14 | In Forge3D, change Edit > Build Plate Size (smaller); restart Scenery; Split to Fit | Planned for the new size | |
| 15 | Export for Printing after a split | All the pieces exported | |
