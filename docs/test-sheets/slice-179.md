# Test sheet: 0.186.0, Slice 179: lighter and quicker

Time needed: about 15 minutes. Have Task Manager open (Details: Forge3D's memory) for the starred rows.

## Get the build

Open the pull request **Lighter and quicker: parts dragged without rebuilding; Smooth fold fix**, open its
Windows build check, download `Forge3D-windows-x64-…`. (It includes slices 177 and 178: merge #243 and #244
first.) The build itself should take noticeably less than 40 minutes (its tests run four at a time).

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Import a big scan; add a Box beside it; select both; Merge | The merged shape | |
| 2 | In Objects, open the Merge and click the Box; drag its arrow | An orange see-through box follows the mouse; the merged shape stays as it was until you let go; the view keeps up | |
| 3 * | Watch the memory while you drag | It doesn't climb with every move | |
| 4 | Let go | A moment's wait, then the merged shape with the box where you put it | |
| 5 | Undo | The box back where it was | |
| 6 | Turn the part with a ring | The same: see-through while turning, made on release | |
| 7 | Drag a face of the box part (resize) and hold still | After a moment the shape's remade at that size; let go: done | |
| 8 | Press Esc while dragging a part | The orange copy goes; nothing changes | |
| 9 | Move a shape on its own on the plate (not a part) | As before: the shape itself moves | |
| 10 * | Import a big scan and note the memory; compare with 0.185 if you have it | Less than before | |
| 11 | Paint a shape (Paint), and sculpt one with the mask | Colours and the mask's shading look as before | |
| 12 | A sphere; Extrude Down; Smooth | Done within a second or two (it took about two minutes) | |
