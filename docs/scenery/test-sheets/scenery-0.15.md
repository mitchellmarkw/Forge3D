# Test sheet: Forge3D Scenery 0.15.0 — Gateways in free-standing walls

Time needed: about 15 minutes.

## Get the build

Open the pull request **Slice 126: Scenery gateways in free-standing walls (Scenery 0.15.0, Forge3D 0.133.0)**, open its
Windows build check, download `Forge3D-Scenery-windows-x64-…` (and `Forge3D-windows-x64-…` for the last step).

| # | Do this | You should see | Result |
| --- | --- | --- | --- |
| 1 | Run Scenery; New Wall or Fence; Kind: Wall; click two points about 9 m apart; Esc | A stone wall with piers; under Wall, a **Gateways** group with Add Gateway | |
| 2 | Add Gateway; click the middle of the wall | A round-arched gateway with arch stones in a taller block of its own; no pier in it; the list says "Gateway, run 1, ..." | |
| 3 | Under the list: **Top:**, **Portcullis:**, **Drawbridge:** (each label right on top of its box), arch stones, "Its front on the line's other side", Width, Height, Along the run | As listed | |
| 4 | Height 3500 | The block rises to fit it | |
| 5 | Along the run: change it | The gateway moves along the wall; it won't go past the run's ends | |
| 6 | Portcullis: Lowered (fixed); then Its own piece | Bars in the gateway; then a separate grid in a slot | |
| 7 | Drawbridge: Its own piece (hinged) | A bridge lying out on the near side, with hinge knuckles on the wall; Hinge and Chains boxes appear | |
| 8 | Tick "Its front on the line's other side" | The bridge lies out on the other side | |
| 9 | Battlements on the wall | The gate block has battlements too | |
| 10 | Add a second gateway further along | Two gateways, each in its own block | |
| 11 | Click on the first gateway | It's picked in the list | |
| 12 | Add | Objects: the wall, and its drawbridge and portcullis pieces | |
| 13 | Double-click the wall; Remove Gateway (the one with pieces); Update | Its pieces are gone too; Undo brings them back | |
| 14 | Change; Remove Last Point until one run is left (if you made more) | Gateways on runs that went are gone | |
| 15 | Fences and hedges | No Gateways group | |
| 16 | Save; open in Forge3D 0.133; open again in Scenery; Change | The wall and its pieces show in Forge3D; Change keeps its gateways | |
