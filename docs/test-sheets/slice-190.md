# Test sheet: 0.197.0, Slice 190: Import from LDraw

Time needed: about 15 minutes. Have a model saved from LeoCAD (.ldr, and one with submodels as .mpd), and an OBJ
exported from LeoCAD.

## Get the build

Open the pull request **Import from LDraw**, open its Windows build check, download `Forge3D-windows-x64-…`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Build tab | A new **Import from LDraw** button beside Import (also in the File menu) | |
| 2 | Click it; choose your .ldr | A dialog: what LDraw units are; the **Library** box (filled in if Forge3D found the library, e.g. LeoCAD's library.bin), saying Found or how to get it; **Make:** (label above the list) | |
| 3 | If it isn't found: **Zip / library.bin...** → LeoCAD's folder → library.bin (or **Folder...** → an unzipped LDraw folder) | "Found: the parts will be taken from here."; Import turns on | |
| 4 | Make: Each part its own shape; Import | Each brick a shape, named ("Brick 2 x 4") and coloured as in LeoCAD, standing up the right way, facing front | |
| 5 | Select a 2 x 4 brick; look at its size | 32 x 16 mm and 11.2 mm tall with its studs (9.6 without) | |
| 6 | Import it again with Make: The whole model as one shape | One shape | |
| 7 | Your .mpd with submodels | Submodels in their places, turned as in LeoCAD | |
| 8 | Drag an .ldr onto the window | The same dialog | |
| 9 | Import from LDraw → your LeoCAD OBJ; Units: LDraw units; Up: Z up | The model at the right size, standing up (if it's lying on its back, try Y up, and tell me which was right) | |
| 10 | Close and reopen Forge3D; Import from LDraw | It remembers the library and your choices | |
| 11 | Merge the bricks of a model, Make Solid if needed, print it | It prints at real brick size | |
