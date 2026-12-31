# BlockProject

The live SettleWest game: a C++17 / SDL2 + OpenGL 3.3 first-person
colonization/strategy game. Simulation, rendering and menus are all C++.
The original Nov-29 Python/ModernGL prototype files are historical and not
part of the live game.

## Run

    ./blockproject_native                 # native C++ menu: NEW GAME / SLOT 1-3 / QUIT
    ./blockproject_native --slot 0 --new  # bypass the menu
    ./blockproject_native --slot 0 --load

* Saves: `$SETTLEWEST_SAVE_DIR/slot{1,2,3}.sav` if set (external launcher passes
  its repo `saves/` directory), otherwise
  `~/.local/share/SettleWest/saves/slot{1,2,3}.sav`.
* Binary save format `SWCP21`, current **version 46** (requires ≥46; pre-scale saves rejected). F9 quick-saves.

## Build

    make -j12

The `Makefile` is canonical for the live game: compiles all current C++ modules
(includes `gl_scene.cpp`, `foliage.cpp`, `research.cpp`, `research_ui.cpp`,
`market.cpp`, `camp_template.cpp`) and links SDL2 + `-lGL`. `native_app.cpp` is
the slow TU (~40 s); other files rebuild incrementally.

`./build.sh` is auxiliary/legacy tooling for the old Python-prototype libs,
standalone pixel editors, and atlas regeneration (`atlas.py`); its embedded
game g++ line is stale — use `make`.

## World (biomes.cpp, no rings)

Bounded **12.5 km × 12.5 km** island (4× smaller; settlement sizes unchanged), 1 block = 32 units = 1 m; x, y in ±200000.
One organic continent defined by multi-scale noise (lobes, bays, crags,
pebbles + deep-sea border). New games spawn the player on the beach directly
in front of the home settlement (facing the camp), with the ship anchored just
offshore parallel to the shoreline; the home colony is on the west shore.
67-75 % land. 17 biome ids in 24 Voronoi regions:
TUNDRA..JUNGLE (0..8), BARREN 9, TROPICS 10, FLOWER 11, BLACK 12, BLAST 13,
COLORFUL 14, STONE 15, CLAY 16.

~150 generated camps cover the island. Four **European** colonies start one per
cardinal shore: player on the west shore, the three AI European factions
(north/east/south, random order). Remaining camps are native until captured.
European camps use rotated `camp_template.dat`: 369 workbenches (perimeter
walls, beds, artisan table, brewer table, 3 pigeon coops, 3 horse posts, 1 jobs
post), 7 categorized chests (BREAD, BEER, TOBACCO, CIGAR, WOOD, WHEAT, SEEDS),
584 fields, 2134 blocks.

## Systems

* Rendering: OpenGL 3.3 core (`gl_scene.cpp`, GLSL 330) for 3D scene/fog/
  authored voxel meshes; SDL2 renderer for sky/ground/HUD/menus. Full meshes
  at visible distances; distance/frustum/fog culling; far NPC throttle 2 Hz.
* Ground: `biomes.cpp` + `ground_backend.cpp` (19-layer atlas, near ground 48
  blocks, fogNear 800 / fogFar 5000; trees to 5100, structures to 5200).
* World: `trees.cpp` + `foliage.cpp`, `stones.cpp`/clay clumps (blocked inside
  settlements), `blocks.cpp`, `plants.cpp` + `farming.cpp` (fields, orchards).
* Settlement: `settlements.cpp` (`jobs[10]`, fields, crop strains, conquered
  area, wall orders, template stamping), `camp_template.cpp`, `chest.cpp`
  (category filters + proper deposit routing), `workbench.cpp`.
* NPCs: `npc.cpp` — 9 jobs (farmers, loggers, artisans, researchers, couriers,
  deliverymen, brewers, scouts, commanders) + unemployed; artisan 300 leaf →
  cigars in 4 s, brewer 300 mash → beer in 4 s; workers haul up to 300; wall
  order builders fetch wood, craft 5 wood/wall at a workbench and place exact
  ordered walls; DDA path collision against walls/blocks; AI research/campaigns.
* Build menu: `B` → CONSTRUCTION / PRODUCTION. Production is the
  field/orchard designator. Construction shows settlement walls/blocks and
  **WALL** / **HOUSE** tools. WALL: drag line queue wall orders (never auto-build).
  HOUSE: hover preview shows the exact 8×8 settlement house shell (283 blocks +
  2 beds, no other furniture) with a highlighted DOOR + arrow showing where the
  door faces toward the settlement centre; press **R** to rotate the house
  preview/orientation; click places a house order.
  WALL OFF mode: left-click cancels one pending order tile or marks an existing
  wall/house for demolition, right-drag selects a rectangle; touching any part
  of a house marks the whole house. Marked walls/houses show red overlay.
  Workers (unemployed first, else farmer) dismantle marked walls/houses
  top-down keeping recovered wood/beds in inventory. For house orders the same
  worker crafts 2 beds at the workshop (25 wood each) if missing, fetches wood
  from local chests (1 wood per house block), walks to the site and physically
  moves/climbs to each block's stand position (within ~1 block height / 2 tiles
  horizontal reach) building the exact model layer-by-layer from floor through
  roof, placing the 2 beds after the floor before the roof, then records the
  house.
* Horses: `horse.cpp` — herds, riding, breeding (wheat), delivery/scout
  reservations, auto-hitch at 3 authored horse posts per European camp,
  capacity 4, rope anchored to mesh muzzle, stationary standing pose.
* Pigeons: `pigeon.cpp` — taming, coop breeding, diplomacy/contact.
* Research: `research.cpp` + `research_ui.cpp` — 27 cards, 4 known roots,
  ×10 point/coin costs, player + AI purchasing, `R` tree UI.
* Map/strategy: `map.cpp` — M chart (biomes/logistics/territory), Voronoi
  territory discovery fog (unvisited sea blue, land grey with black coast,
  markers/biomes/names hidden), diplomacy popups, faction contact gates.
* Chests: category selector includes **COIN** (accepts only coins; replaces the old
  Deliveries chest).
* Logistics/export (`M → LOGISTICS`): a player-owned settlement appears only if
  it has at least one chest category with a sellable resource (e.g. CIGAR, BEER,
  TOBACCO, BREAD) and at least one **COIN** chest. Click the settlement to open
  its export popup listing every sellable chest-category resource; click a
  resource to toggle it ON/OFF; click elsewhere on the map to close the popup.
  Toggled resources are sold at the ship by any Courier (job 7) of that
  settlement: he rides a horse, loads up to 120 cargo + 30 food, updates real
  market supply/demand, and returns the coins to that settlement's COIN chest.
  Far settlements route via nearest player-owned settlements and restock food
  along the way (`COURIER EXPORT/SALE/SOLD/COIN` trace).
  Every AI European camp automatically sets up its own supply line too: it
  converts a non-sellable chest to COIN, toggles all sellable chest resources
  ON, and its Couriers export on the same system; profits accumulate in its
  COIN chests and fund AI research/armies.
* Inventory: full-stack drag/move/merge/swap with count + quality preserved.

## Controls

WASD + mouse look, Shift sprint, Space jump, **1–5 world speed ×1..×16**,
mouse wheel / 6–8 hotbar, E interact (mount/dismount, ship market, jobs post,
chest, workbench, inventory), C crafting, R research, B Build menu, M map,
F1 mouse capture, F3 stone biome, F4 barren, F5 Colourful Forest, F6 black
forest, F7 nearest settlement, F9 quick save, F11 fullscreen, F12 live frame
dump (`/tmp/bp_live.bmp` + `.txt`), Esc pause/back, P face debug, Y creative
mode save camp template.

## Test / debug hooks

`BP_TRACE=1`, `BP_SPEED=1..5`, `BP_FAST_DT=<sim s/frame>`, `BP_SHOT_FRAMES=N`,
`BP_PROFILE=1`, `BP_ECON_LOG=...`, `BP_ECON_EVERY=...`, `BP_AUTO_ACK=1`,
`BP_IMMORTAL=1`, `BP_CREATIVE=1`, `BP_AT=X,Y`, `BP_TERRITORY=1`,
`BP_ATLAS_DUMP=1`, `--shot screen|map --out PATH [--zoom HALF] [--at X,Y]`.
