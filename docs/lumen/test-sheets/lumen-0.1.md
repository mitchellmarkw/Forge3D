# Test sheet: Forge3D Lumen 0.1.0

Time needed: about 15 minutes, and a print.

## Get the build

Open the pull request **Forge3D Lumen 0.1.0: colour pictures to hold up to the light**, open its Windows build check
and download `Forge3D-Lumen-windows-x64-...`. Unzip it and run `Forge3D Lumen.exe`. For check 13, also download
`Forge3D-windows-x64-...`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Run Forge3D Lumen | Its own window and icon; "Open a picture, paste one, or drop one here." | |
| 2 | Open Picture, and pick a colourful photo | The photo on the left and the lit print on the right within a second or two; size, layers and grams below | |
| 3 | Drop another picture on the window; copy one in a browser and press Ctrl+V | Each takes the last one's place | |
| 4 | 3D tab; tick and untick Light on | The print in colour, then the white relief | |
| 5 | Drag the Relief slider right, a bit at a time | The relief turns from dark-is-thick to the subject's shape; the colours get less true. Say how far still looks good | |
| 6 | Shape comes from: Dark parts raised | The relief turns the other way | |
| 7 | Change Width, Detail, Frame, Brightness, Contrast, Colour | Each shows in the print; the height follows the width | |
| 8 | Export for Printing, the 3MF for your slicer; open it there | One object with parts White, Cyan, Magenta and Yellow, already on filaments 1 to 4. **Say which slicer and version** | |
| 9 | In the slicer: layer height 0.08, first layer 0.2, 100 % infill; slice; step through the layers | Cyan in layers 3-7, magenta 8-12, yellow 13-17, white above and wherever there's no colour | |
| 10 | Export again as An STL for each colour | Up to four STL files, numbered by filament | |
| 11 | Send to Slicer | The slicer opens with the same object | |
| 12 | Print one, about 60 mm wide, and hold it up to a white light | The picture in colour. Say which colours are too strong or too weak, and the filament's brand: that sets up the next step | |
| 13 | In **Forge3D**: Send to Slicer and File > Choose Slicer | Both as before (their code moved) | |
