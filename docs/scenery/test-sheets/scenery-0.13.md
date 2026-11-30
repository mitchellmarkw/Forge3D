# Test sheet: Forge3D Scenery 0.13.0 — Gateways, portcullises and gatehouses

Time needed: about 20 minutes.

## Get the build

Open the pull request **Slice 124: Scenery gateways, portcullises and gatehouse (Scenery 0.13.0, Forge3D 0.131.0)**,
open its Windows build check, download `Forge3D-Scenery-windows-x64-…` (and `Forge3D-windows-x64-…` for the last step).

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Run Scenery; scale 1:35; New Building; Stone blocks; Wall height 4500; Roof: None | A stone block | |
| 2 | Add Gateway; click the front wall | A big round-arched gateway from the ground, with arch stones; the list says "Gateway (round), front wall, 3000 x ..." | |
| 3 | Under the list: Kind, Top, Arch stones, "Passage right through to the far wall", **Portcullis:** (its label right on top of its box), Width, Height; no Sill height | As listed | |
| 4 | Tick Passage right through | A vaulted passage through the building; the back wall opened too | |
| 5 | Portcullis: Lowered (fixed) | Spiked bars filling the gateway down to the ground | |
| 6 | Portcullis: Raised (fixed) | Just the bottom of the grid showing under the arch, spikes down | |
| 7 | Portcullis: Its own piece | A darker grid in the gateway; from above, a slot through the wall's top where it slides | |
| 8 | Add Building | Two shapes in Objects: "Building" and "Building portcullis" | |
| 9 | Double-click the building; Width of the gateway 2500; Update | Both change; still one portcullis | |
| 10 | Change; Portcullis: Lowered (fixed); Update | The separate portcullis is gone; the bars are in the gateway | |
| 11 | Undo | The separate portcullis is back | |
| 12 | New Building; Make a Gatehouse | A stone gatehouse: battlements, a round-arched gateway through it with the portcullis down, round towers at both front corners | |
| 13 | On a building with doors or towers, Make a Gatehouse | It asks first; No keeps the building as it was | |
| 14 | Kind: Door on the gateway; then back to Gateway | A door at its usual size; then a gateway again, round-arched | |
| 15 | Save; open in Forge3D 0.131; open again in Scenery; Change | Both pieces show in Forge3D; Change opens the gatehouse with everything kept | |
