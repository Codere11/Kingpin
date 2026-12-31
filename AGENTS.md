# SettleWest — project context for agents

Read this first. Full details: `HANDOVER.md`, `EndMVP.md`, `SAVE.md`, `BUGS.md`.

## What this is
SettleWest: a C++ game in `BlockProject/`. 50 km x 50 km island world (ocean on
all edges, ~150 evenly scattered settlement camps, 24 Voronoi biome regions,
4 European factions + natives). Three layers:
1. FPS layer (C++ / SDL2, `blockproject_native`): world, trees, foliage, fog,
   sky/time-of-day, map (M: biomes / logistics / territory), combat.
2. Settlement management: crops, fields, chests, artisan + brewer production
   chains, courier logistics camp <-> ship, scouts/commanders, musket soldiers.
3. Strategic layer (planned, see `EndMVP.md`): diplomacy (war/peace/alliance),
   teams (HoI4-style), empire metrics/edicts/research, USA victory at >80%.

## Hard rules (the user is very strict about these)
- **C++ only.** Never write Python for analysis, scripts, probes or assets.
  (Blender's own `.py` export scripts inside `BlockProject/blender/` are the
  only exception — that is how the models are exported.)
- **No long scripts or commands.** Keep commands < ~10 seconds; no long
  harnesses. Build incrementally: `cd BlockProject && make -j12` (Makefile does
  per-file .o; editing `native_app.cpp` alone is the slow TU, ~40 s).
- **Answer questions first**, before running tools.
- **Never claim a fix without reproducing it in the real game**
  (`./blockproject_native` running on DISPLAY=:0, frame dump or trace), never
  from a re-implemented harness.
- The user plays through `~/Documents/SettleWest/SettleWest` (a small launcher →
  Python menu → execs `BlockProject/blockproject_native`). The Python game
  (`main.py` etc.) is irrelevant — do not bring it up.
- No Python. No, really.

## Layout
- `BlockProject/` — all C++ sources + assets (atlases, `map_icons/`,
  `item_icons/`, `npc_sheet*.bmp`, `tree_regular_assets.hpp`).
- `BlockProject/Makefile` — builds `blockproject_native`.
- `BlockProject/blender/` — Blender export scripts (`export_tree_regular.py`,
  `make_chest.py`, ...). `~/Documents/tree_regular.blend` is the regular tree.
- `BlockProject/npc_sheets.cpp`, `npc_faction_sheets.cpp` — sprite sheet
  generators (C++ tools, run manually).
- Docs: `EndMVP.md` (MVP plan), `HANDOVER.md` (system map), `SAVE.md`,
  `BUGS.md`, `NEEDS.md`.

## Runtime / debug hooks (real binary)
- `--seed N` deterministic world. `--shot screen|map --out PATH [--zoom HALF]
  [--at X,Y]` renders real frames, writes `PATH.bmp` + `PATH.txt` (seed, player,
  map state, camps, chart colour under each camp), exits.
- F12 in game: `/tmp/bp_live.bmp` + `.txt`.
- `BP_TRACE=1` — periodic faction-camp trace to stderr (chests, jobs, rider,
  soldiers, scout reports, SCOUT/COMMANDER/ATTACK/CONQUEST lines).
- `BP_PROFILE=1` — frame timings. `BP_DUMP=1` — ASCII world + camps.
- `BP_ATLAS_DUMP=1` — dumps ground textures. `BP_TERRITORY=1` forces the
  territory map view in shots.

## Game facts worth knowing
- 1 block = 32 units = 1 m. `BP_WORLD_HALF = 800000` units (50 km).
- Save file version is checked in `native_app.cpp` (`ver < 30` rejected);
  bump it when save layout changes. Saves in `~/Documents/SettleWest/saves/
  slot<N+1>.sav`.
- Factions: 1 Mingland (England, red), 2 Cance (France, blue), 3 Krain
  (Spain, yellow), 4 Tortugal (Portugal, green). Player gets one; one rival
  camp is planted on the opposite shore.
- Settlement camp = 12 villagers + 2 soldiers (European camps: 1 artisan
  job 2, 1 brewer job 6, 1 courier job 7, 1 commander job 8, 1 scout job 9,
  rest farmers job 0; soldiers have musket + 100 ammo, resupply at the camp
  ammo chest; 5 gold = 1 more soldier up to 10 per settlement).
- Map: `map.cpp` MapSystem — biomes chart, logistics board, territory view
  (Voronoi cells per settlement, faction colours, cached signature).
- Renderer: SDL2 `SDL_RenderGeometry`, painter's sort by SceneTri.d
  (one depth per object for multi-triangle LOD trees so they never interleave).
- Fog: fogNear 800, fogFar 5000 (both ground_backend and native_app scene loop).
- Trees: near full Blender mesh (r*4.2 tall), LOD mesh to 6500, billboard beyond.
