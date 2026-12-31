# HANDOVER — SettleWest

Read this first. It is the map of the codebase, written from the source at
commit `73ed332` (branch `npc-phase0`, 2026-12-07), not from memory.
Where an older note disagrees with this file, this file is the current state.

---

## 0. TWO GAMES IN ONE REPO — read this first

| | what | where | status |
|---|---|---|---|
| **BlockProject** | C++17 / SDL2 **first-person** game | `BlockProject/` | **live**. All but two commits since 2026-12-03 are here |
| **Python SettleWest** | Pygame **top-down** game | repo root (`main.py`, `engine.py`, …) | frozen since 2026-12-04; still builds (`./build.sh` → `./SettleWest`) |

The C++ game borrows two things from the Python tree at runtime: the title and
save-slot menu (`menu.py` + `persist.py`, driven by `BlockProject/launcher.py`).
`BlockProject/atlas.py` imports `world.py` at **build time** to derive the
ground atlas. Nothing else at the repo root is used by the C++ game.

When a doc says "the game", it means BlockProject. Sentences that only make
sense for the Python game say so.

The old names (GetWorld, StratWest) are gone. `GetWorld` in `.gitignore` and in
older notes is historical; the Python exe is `./SettleWest`.

---

## 1. THE LIVE GAME — BlockProject (C++)

First-person colonization game in one SDL2 window. You stand on a coast, chop
trees, mine stone/clay, till soil and grow crops, build workbenches and chests,
place blocks, hire/conquer a workforce, run delivery logistics from the map,
mount and breed horses, tame pigeons into a coop, and sell goods to the ship's
market. World is seeded per save: a bounded 50 x 50 km map, landing on the
east shore at mid-latitude; the three settlements nearest the landing begin
conquered (Settlement 1..3).

### Entry chain

```
BlockProject/blockproject_native          (no arguments)
  └─ native C++ menu (show_cpp_menu in native_app.cpp): NEW GAME / SLOT 1-3 / QUIT
       └─ starts the same binary with a fresh world (or a loaded slot)
```

**No Python in the C++ game.** `launcher.py` / `menu.py` (the Pygame title
screen) were removed from the C++ startup on 2026-12-19 — `blockproject_native`
with no arguments now shows the C++ menu directly.  `--slot N --new|--load`
still bypasses the menu.
* Saves: `~/.local/share/SettleWest/saves/slot{1,2,3}.sav` — binary, written by
  `BlockProject/saveio.hpp`. F9 = quick save. Slot count is 3 in `launcher.py`.
* A world seed is generated per new game (`fresh_world_seed()`), kept in the
  save, and threaded through terrain, biomes, settlements, trees, plants, map.

### Build

```
cd BlockProject && ./build.sh
```

The link line must include the Ring 3/4 modules (`delivery.cpp horse.cpp
pigeon.cpp ship.cpp stones.cpp`); it did not between 2026-12-02 and 2026-12-19
and is now fixed. The working line:

```
g++ -O3 -std=c++17 native_app.cpp world.cpp atlas.cpp ground_backend.cpp biomes.cpp \
    hand.cpp trees.cpp blocks.cpp plants.cpp workbench.cpp chest.cpp settlements.cpp \
    map.cpp farming.cpp npc.cpp weapons.cpp delivery.cpp horse.cpp pigeon.cpp \
    ship.cpp stones.cpp -o blockproject_native $(pkg-config --cflags --libs sdl2)
```

`build.sh` also builds `libblockmesher.so`, `libblockterrain.so`,
`terrain_probe`, the SDL2 pixel editors (`banana_editor`, `pixel_editor`) and
regenerates `atlas.png` / `atlas_*.png` with `~/.kingpin-buildenv/bin/python3
atlas.py` (imports `world.py` from the Python tree).

### Module map (`BlockProject/`, ~15.5k lines)

| File | What it is |
|---|---|
| `native_app.cpp` | `main()` + the whole frame: args (`--slot/--load/--new`, no args → launcher), SDL window/renderer (logical 1280×720), input, HUD, every menu (pause, inventory, crafting, workbench, chest, jobs, ship market, field designator, naming, map), game-over |
| `world.cpp` / `world.hpp` | `TerrainWorld`: seed holder only |
| `biomes.cpp` / `biomes.hpp` | **single C++ authority** for ground: bounded 50 km world, latitude climate, 17 biome ids, shore/spawn/ship anchor, `bp_ground_sample` |
| `terrain.cpp` | legacy duplicate of the old coast/biome logic, only for the Python prototype (`libblockterrain.so`, `terrain_probe`); not used by the game |
| `mesher.cpp` / `ground_backend.cpp` | chunk mesh builder + textured near/far ground |
| `atlas.cpp` | texture atlases (`atlas.png`, `atlas_*.png`) |
| `trees.cpp` | `TreeSystem`: 128 lattice, species, chop (3 hits; ironwood 6), stump, 180 s regrowth, drops |
| `stones.cpp` | masonry stone clumps (mineable, pickaxe; STONE biome) |
| `clays.hpp` / `stone_clumps.hpp` | clay clumps (CLAY biome), shared clump layout |
| `blocks.cpp` | placed 1×1 blocks: raycast, faces culled between neighbours, full quads |
| `plants.cpp` / `farming.cpp` | wild plants; tilled plots, biome-checked planting, 180 s growth, harvest |
| `workbench.cpp` | workbench recipes / crafting |
| `chest.cpp` | chests + Deliveries chest filters |
| `settlements.cpp` | `SettlementSystem`: starters, names, jobs, food/leaf kinds, crop strains, conquered area, smoke |
| `npc.cpp` | `NpcSystem`: workers, jobs, wandering, work, combat, capture, delivery trips |
| `weapons.cpp` | ranged weapons: ammo/reload/aim, projectiles, shooting skill, NPC damage |
| `ship.cpp` | the ship's anchor and market prices (`per_ten`, local-style unlocks) |
| `horse.cpp` | herds (2–4), mount/dismount (E), ride, breeding (wheat), hitching post, capsule collision |
| `pigeon.cpp` | wild pigeons (perch/fly), bread taming, Pigeon Coop breeding |
| `delivery.cpp` | delivery orders (once / indefinite), deliveryman trips, bundled cargo |
| `map.cpp` | M world map (biomes, settlements, ship marker, pan/zoom) + Logistics view |
| `hand.cpp` | first-person hand / held item viewmodel geometry |
| `quality.hpp` | quality grades `F E D C B A S SS SSS` (0..8), merge, raw-leaf cap at `A` (5) |
| `saveio.hpp` | binary `.sav` POD helpers |
| `*_assets.hpp` | Blender-generated voxel assets (chest, held items, horse, pigeon, pigeon coop, plants, projectiles, ship, stations, workbench, jobs post, weapons icons) — do not edit by hand |
| `blender/*.py`, `*.blend` | asset exporters and sources (`make_*.py`), clay/stone/wood texture generators |
| `tools/` | `make_clay_map_icon.py`, `make_colorful_assets.py`, `make_stone_map_icon.py` |
| `atlas.py` | build-time atlas + map icons (imports Python `world.py`) |
| `launcher.py` | old Pygame menu wrapper (no longer used by the C++ binary) |
| `main.py`, `ground_backend.py`, `game_source.py`, `mesher.py`, `gpu_scene.py`, `gpu_trees.py`, `palm_faces.py` | the Nov-29 Python/ModernGL ground prototype — **not** part of the live game |
| `banana_editor.cpp`, `pixel_editor.cpp` | standalone 32×32 pixel-art editors (SDL2 + libpng) |

### Keys (from `native_app.cpp`)

| Key | Action |
|---|---|
| WASD / mouse, Shift | move, look, sprint (horseback sprint too) |
| Space | jump |
| 1–8 | hotbar slot |
| E | context: dismount / mount nearest horse / ship market / jobs post / chest / workbench / inventory |
| C | crafting |
| M | world map (pan, zoom; Logistics view) |
| F1 | toggle mouse capture |
| F3 | teleport to nearest **masonry stone** biome (15) |
| F4 | teleport to nearest **barren** biome (9) |
| F5 | teleport to nearest **Colorful Forest** biome (14) |
| F6 | teleport to nearest **black forest** biome (12) |
| F7 | teleport to nearest settlement |
| F9 | quick save |
| F11 | fullscreen |
| Esc | pause / back |
| P | face debug (while unfrozen) |

### World map (from `biomes.cpp`) — no rings

Bounded **50 km × 50 km** map, 1 block = 32 units = 1 m, centre (0,0).

* **Coast**: one organic continent, not a box. `coast_field` = distance to the
  map border + multi-scale noise (lobes ~15 km ±6.9 km, bays ~4.4 km ±2.7 km,
  crags ~1 km, pebbles ~240 m), with a hard deep-sea wall at the border.
  `bp_shore_dist` divides the field by its gradient near the waterline so it is
  a real distance (beach band `BP_BEACH = 110`, clamps, spawn search). ~67-75 %
  of the map is land; every seed has its own outline.
* **Landing**: `bp_spawn_point` walks rows from y=0 outward to the first shore
  crossing, moves 160 units inland, requires solid land ±1.25 km and a
  non-mineral biome. `bp_ship_anchor` steps straight out to sea (shore_dist
  ≤ −120).
* **Biomes**: **24 regions**, roughly equally spaced: a jittered 6x4 lattice
  (span ±610000, region centres nudged inland if they land in water), each
  region gets a biome type — the 17 types once each plus 7 random repeats,
  shuffled per seed; a point's biome is its nearest region centre with a
  small noise warp on the borders.  17 ids: TUNDRA..JUNGLE (0..8), BARREN 9,
  TROPICS 10, FLOWER 11, BLACK 12, BLAST 13, COLORFUL 14, STONE 15, CLAY 16.
  Measured land share 3-10 % per type.
* **Settlements**: scattered points (deterministic per seed, 100 camps), at
  least 52 000 units (1.6 km) apart and at least 24 000 units (750 m) inland
  from every shore, never in sea/stone/clay; no lattice.  **Every camp is
  identical** (`make_starter`): 12 people, 6 teepees, 3 wheat fields (5x5) + 2
  tobacco fields (3x3), all fully grown, clear_radius 3446.  The 3 nearest the
  landing start conquered (Settlement 1..3).  Save format is v23 (older saves
  are rejected and start a fresh world).
* **Ground rendering** (`ground_backend.cpp`): per-tile sample cache
  (`bp_tile_info`), quads batched per texture layer into one
  `SDL_RenderGeometry` call, screen-space culling, 16-block far chunks; atlas
  = 19 layers (17 biomes + beach + ocean).

### Numbers that are live in the C++ game

* Window logical size 1280×720, block/tile 32 (1 m), world 50 × 50 km.
* Map (`M`, `map.cpp`): zoom half-extent 6000..800000 units, pan clamped to the
  map.  Chart N=160 covering 1.6x the view, rebuilt only when the view leaves
  it or gets <0.3x of it (pan/zoom just crop/scale it; markers, hit-tests and
  delivery routes map through the view rectangle so they stay aligned).
  Zoomed-out chart pixels majority-vote 2x2/3x3 samples.  Icon markers are
  cached textures (was 512 fill-rects per marker per frame).  Chart build
  ~32 ms cold (was 151 ms).
* Axe cooldown 2.0 → 0.1 s over skill; swing anim 0.32 s; tree hit range 120,
  facing dot ≥ 0.55; 3 hits to fell, 6 for ironwood.
* Player: health 100, hunger 100 (burns 100 per 600 s; at 0 health −2/s; at
  ≥ 80 health +1.5/s), stamina 30 (sprint −14/s, recover +8/s), speed 220,
  sprint ×1.65, eat +35 hunger.
* Day clock: `world_clock` wraps at 900 s; dusk 540–660, night 660–840,
  dawn from 840.
* Crops: 180 s growth. Quality: 9 grades, sell price moves 5 % per grade.
* Skill bands: 5, `LEVEL_RATES = {0.30, 0.25, 0.20, 0.15, 0.10}`.

---

## 2. THE PYTHON GAME — SettleWest (frozen 2026-12-04)

Top-down Pygame game. The previous live version; still builds and runs, but no
new work goes here.

### Build & run

```
./run.sh        # dev run: venv /tmp/kingpin-venv (created on demand; NOT on this machine)
./build.sh      # build venv ~/.kingpin-buildenv, cythonise, selftests, PyInstaller onedir
./SettleWest    # the built windowed exe (+ ./_internal beside it)
```

`~/.kingpin-buildenv/bin/python3 main.py` runs it directly without `run.sh`.
The buildenv has pygame-ce, numpy, cython, PyInstaller.

Hard rules (still apply to the Python tree):

* **After editing `village.py` / `economy.py` / `skills.py` you MUST `./build.sh`.**
  A stale compiled `.so` silently shadows the `.py` and your edit does nothing.
  (The `.so` present now are in sync with the `.py`, last built Nov 26–27.)
* **`build.sh` exits non-zero on a Cython failure on purpose** — do not bypass.
* **Every field needs a class default.** Restored objects may not run `__init__`.
* **Saves are plain data, not pickle.** Read `SAVE.md` before adding a field.
* **Class constants are read through `self.`** in cythonised modules.
* **The exe is windowed: stdout is swallowed.** Log to `plog.log` /
  `~/.kingpin_saves/*.log`.
* **`build.sh` bundles every `*.png` and `Sounds/*.ogg`** beside the exe.
* `build.sh` also runs the selftests in `tools/` (save, persona, player,
  relationships, trader, card, doctor, major_break) and compiles
  `native_raster.so` + links `BlockProject/libblockmesher.so`.

### World (same rules as BlockProject, `world.py` / `biomes.py`)

Bounded **50 km × 50 km** map, 1 m = `TILE` px, `x, y ∈ ±800000`; north (-y)
cold, south (+y) hot; land inside the 45 km box (`±720000`) with a ~2.5 km
impassable sea rim on all four sides (`world.shore_dist`, `world.is_water`,
`world.clamp_inland`, `world.spawn_point`, `world.ship_anchor`).  Climate =
latitude ramp + noise; special biomes are climate-corner patches (barren
cold/dry, black cold/wet, flower temperate/dry, tropics hot/wet); no rings.
Saves carry `world_version = 4`; an older save is replaced by a new world in
that slot (logged as SAVE-WORLD-VERSION).

### Frame loop (`engine.py`, `main.py`)

`main.main()` builds `g`, shows `menu.run()`, calls `engine.run(g)`:

* one big `pygame.event.get` if/elif chain;
* **the world walks one list each frame: `g._native_people`**;
* ground streaming via a worker thread; render → `_present` upscale;
* two map draw call sites, two `skill_axe_cd` assignments — grep, don't assume one;
* the live mouse branch is the `elif MOUSEBUTTONDOWN` after the menu branches; the
  ship click lives at the top of it, before the weapon check.

Optional native presentation (env `KINGPIN_NATIVE_BRIDGE=1`): `native_bridge.py`
→ `native_host/host.cpp` (`settlenative`, SDL2) + `glpresent.py`, and the
`native_raster.so` triangle rasterizer. See `NATIVE_PORT.md`.

### Module map (repo root)

| System | Files |
|---|---|
| Frame / render | `main.py`, `engine.py`, `render.py`, `palette.py`, `effects.py`, `vision.py`, `life.py`, `hudtime.py` |
| World / terrain | `world.py`, `noise.py`, `ocean.py`, `climate.py`, `biomes.py` |
| Settlements / conquest | `native.py`, `colony.py`, `nations.py`, `smoke.py`, `events.py` |
| People | `village.py` (`NPC`), `persona.py`, `mood.py`, `mind.py`, `needs.py`, `relationships.py`, `social_life.py`, `incidents.py`, `comm.py`, `conversation.py`, `dialogue.py`, `face.py`, `doctor.py`, `deaths.py`, `corpse.py` |
| Player | `player.py`, `player_mind.py`, `playerutil.py`, `stats.py`, `combat.py`, `combat_actions.py`, `guns.py` |
| Economy / trade | `economy.py`, `market.py`, `trade.py`, `stall.py`, `work.py`, `ship.py`, `inventory.py`, `items.py`, `quality.py`, `itemstory.py`, `localstyles.py` |
| Crops / land | `crop.py`, `cropgenetics.py`, `farm.py`, `wildcrop.py`, `trees.py`, `ore.py`, `industry.py`, `mine.py`, `workshop.py`, `block.py`, `placement.py`, `build.py` |
| Interiors | `interior.py`, `houseroom.py`, `houseuse.py` |
| Creatures | `creatures.py`, `enemy.py`, `fence.py`, `steering.py`, `pathfind.py`, `physics.py`, `scent.py`, `wind.py`, `wolfart.py`, `rabbitart.py`, `horseart.py`, `bisonart.py` |
| UI | `ui.py`, `map.py`, `compass.py`, `menu.py`, `gameover.py`, `nearby.py`, `observer.py`, `npclab.py` (test-mode lab, F5–F10) |
| First-person view | `view3d.py`, `mesh3d.py` |
| Native presentation | `native_bridge.py`, `native_hud.py`, `native_raster.py`, `native_scene_protocol.py`, `glpresent.py`, `native_host/` |
| Saves | `save/` (manifest + gzip chunks; contract in `SAVE.md`), `persist.py` |
| Logging | `plog.py`, `playlog.py` |
| Skills / cython | `skills.py`, `village.py`, `economy.py` (compiled `.so` shadows `.py`), `workers.py` |
| Stubs / legacy | `lanes.py`, `lanes_mp.py` (empty worker-lane stubs the frame still calls), `hubs.py` (player's fenced yard only), `worldbuild.py` (wild spawns + loot only), `mind.py` (luxury-consumption mood hook) |

`enemy.py` and `fence.py` are shared live modules and must stay.

### Numbers (Python game)

* Axe reach 96 (+ body radius), arc 78°, `MELEE_DAMAGE = 35`.
* Body: `stats.PLAYER_MAX_HEALTH = 115`, `SKILL_MAX_HEALTH = 180` (grows with
  axe/shooting skill).
* `crop.GROW_SECONDS = 180`.
* `hunger` is satiety; `EAT_AT = 50`, starve at 0.
* Ship sell ~1 coin per 10 units at base grade.
* War alarms: 1 arms a bowman, 2 both, 3 maxes axe warriors (hide armor), 4 mounts.
* `SETTLEWEST_DEMO=1` → fixed seed `20240501`; ship at `coast_x(spawn_y)+56`.
* Crop strains: 2–3 targets per crop, +0.5 % per harvest; see
  `CROP_BIOME_BONUS_IMPLEMENTATION.md`.

---

## 3. LEGACY / OLD WORLD (removed)

The pre-pivot simulation was deleted from the live tree: `war.py`, `rail.py`,
`gulag.py`, `nemesis.py`, `orders.py`, `caravans.py`, `gate.py`, `train.py`,
`detain.py`, `holding.py`, `prison.py`, `folders.py`, `board.py`, `boardapi.py`,
`manhunt.py`, `newsbubble.py`, `interact.py`, `governance` helpers, `socio.py`,
`grief.py`, `brawl.py`, `question.py`, `worldmap.py`, `resettle.py`, `govbeer.py`.

`village.py` no longer contains the `Village` class. `hubs.py` is only the
player's fenced yard; `worldbuild.py` only wild spawns/loot/targeting; `mind.py`
only the luxury-consumption mood hook.

Compatibility stubs remain for `lanes.py` / `lanes_mp.py` because the frame
still calls an empty worker-lane object; they run nothing. `stall.py` is the
player's market stall, not the old town simulation.

Docs describing that world are marked **Historical** at the top: `Pivot.md`,
`Nemesis.md`, `ACCOUNTING.md`.

---

## 4. HOW THE USER WORKS

* **Read the code before changing it.** Never "I think it's probably X".
* **Verify by measurement** (pixels, logs, real game), never by "should work".
* **Short, surgical changes.** One at a time. No 30-minute scripts.
* **Rebuild after any source change; then he relaunches the exe.**
* **He designs; you implement.** Do not invent mechanics.
* **Answer his questions directly** when he asks — do not keep coding past a
  question.
* Update the docs when the code state changes (this file, `RINGS.md`,
  `BUGS.md`, `NEEDS.md`, `NATIVE_PORT.md`, `BlockProject/README.md`).
