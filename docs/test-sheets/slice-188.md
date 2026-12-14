# Test sheet: 0.195.0, Slice 188: less memory for big shapes

Time needed: about 15 minutes. Have Task Manager open (Details tab, Forge3D.exe, Memory) to watch it.

## Get the build

Open the pull request **Less memory for big shapes**, open its Windows build check,
download `Forge3D-windows-x64-…`.

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Import your big scan (the 2.7M-triangle one); note the memory | — | |
| 2 | Add a box touching it; select both; Merge | The merged shape as before; note the memory | |
| 3 | Compare with 0.193 doing the same | About 400 MB or more less in 0.195 | |
| 4 | Move the box inside the merged shape (drag it) | The orange see-through copy, then the shape made again on release, no slower than before | |
| 5 | Move the merged shape itself around, turn it, look at its size in Properties | All as before, no pause | |
| 6 | Export it as STL; save, close and open the file | Works as before; opening is quick | |
| 7 | Merge it with another shape | Works; the first time it takes a few seconds longer with a huge scan | |
| 8 | Undo, Redo | Works as before | |
