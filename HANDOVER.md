# HANDOVER — SettleWest

Read this first. It is the map of the codebase, written from the source at
commit `07cf88b` (branch `npc-phase0`, 2026-12-31), not from memory.
Where an older note disagrees with this file, this file is the current state.

---

## 0. TWO GAMES IN ONE REPO — read this first

| | what | where | status |
|---|---|---|---|
| **BlockProject** | C++17 / SDL2 + OpenGL 3.3 **first-person** game | `BlockProject/` | **live**. Active development |
| **Python SettleWest** | Pygame **top-down** game | repo root (`main.py`, `engine.py`, …) | frozen; still builds (`./build.sh` → `./SettleWest`) |

The C++ binary is self-contained: with no arguments it shows its own C++
menu (`show_cpp_menu` in `native_app.cpp`). The external `./SettleWest` launcher
may still start `BlockProject/blockproject_native` with `--slot/--new/--load`
and pass `SETTLEWEST_SAVE_DIR` so both launchers share slots. The Python game
itself is frozen.

When a doc says "the game", it means BlockProject. Sentences that only make
sense for the Python game say so.

The old names (GetWorld, StratWest) are gone. `GetWorld` in `.gitignore` and in
older notes is historical; the Python exe is `./SettleWest`.

---

## 1. THE LIVE GAME — BlockProject (C++)

First-person colonization and strategy game in one SDL2 / OpenGL 3.3 window.
You stand on a coast, chop trees, mine stone/clay, till soil and grow crops,
build workbenches, walls, beds, chests, coops and horse posts, manage a
settlement workforce and production chains, run delivery logistics and
couriers, mount and breed horses, tame pigeons, trade at per-empire markets,
research 27 cards, and fight/conquer camps for your European faction.
World is seeded per save: a bounded 12.5 x 12.5 km island (4× linear scale-down of
former 50 km map; settlements keep their original size), ~150 generated camps,
four European powers starting one colony on each cardinal shore (the player
takes the west shore, the three AI powers take north/east/south in random
order), plus native camps between them.

### Entry chain

```
BlockProject/blockproject_native          (no arguments)
  └─ native C++ menu (show_cpp_menu in native_app.cpp): NEW GAME / SLOT 1-3 / QUIT
       └─ starts the same binary with a fresh world (or a loaded slot)

./blockproject_native --slot N --new|--load   bypasses the menu
```

**No Python in the C++ game loop.** `launcher.py` / `menu.py` are only external
launcher wrappers; `blockproject_native` does not depend on them.
* Saves: `save_dir()` uses `$SETTLEWEST_SAVE_DIR` when set (the external
  launcher passes its repo `saves/` directory), otherwise
  `~/.local/share/SettleWest/saves/slot{1,2,3}.sav`. Binary format, written by
  `native_app.cpp` + `saveio.hpp`. F9 = quick save.

### Build

```
cd BlockProject && make -j12
```

The **Makefile is canonical** for the live game. It compiles all current
modules (including `foliage.cpp`, `research.cpp`, `research_ui.cpp`,
`market.cpp`, `camp_template.cpp`, `gl_scene.cpp`) and links SDL2 + `-lGL`.
Incremental per-file `.o` builds are supported; `native_app.cpp` is the slow
TU (~40 s).

`./build.sh` is legacy/auxiliary tooling: it still builds the old
Python-prototype shared libs (`libblockmesher.so`, `libblockterrain.so`,
`terrain_probe`), the SDL2 pixel editors (`banana_editor`, `pixel_editor`), and
regenerates `atlas.png` / `atlas_*.png` from `atlas.py`. Its embedded game
g++ line is stale — use `make -j12` for `blockproject_native`.

### Module map (`BlockProject/`)

| File | What it is |
|---|---|
| `native_app.cpp` | `main()` + frame loop, args (`--slot/--load/--new`, no args → native menu), SDL window, GL scene hookup, input, HUD, all menus (pause, inventory drag/stack merge, crafting, workbench, chest, jobs post, ship market, **Build menu**: Construction/Production, wall orders, field/orchard designator, research, naming, map, game over), save/load |
| `gl_scene.cpp/.hpp` | OpenGL 3.3 core 3D renderer (GLSL 330 instanced scene, fog, frustum/distance culling, authored voxel meshes); SDL renderer handles sky/ground/HUD/menus |
| `world.cpp/.hpp` | `TerrainWorld`: seed holder only |
| `biomes.cpp/.hpp` | **single C++ authority** for ground: bounded 12.5 km world (`BP_WORLD_SCALE=4`), latitude climate, 17 biome ids in 24 Voronoi regions, shore/spawn/ship anchor, `bp_ground_sample` |
| `terrain.cpp`, `mesher.cpp`, `ground_backend.cpp` | legacy prototype libs + textured near/far ground streaming (`bp_tile_info`, 19 atlas layers) |
| `atlas.cpp/.hpp`, `atlas.py` | ground texture atlas generation (`atlas.png`, biome layers, ocean/beach) |
| `trees.cpp`, `foliage.cpp` | `TreeSystem` (chop, stumps, 180 s regrowth, species drops) + GL foliage/orchard rendering |
| `stones.cpp`, `stone_clumps.hpp`, `clays.hpp` | masonry stone and clay clumps; blocked inside settlements with margin |
| `blocks.cpp` | placed 1×1 blocks: raycast, hidden-face culling, full quads |
| `plants.cpp`, `farming.cpp` | wild plants; tilled fields, biome-checked planting, 180 s growth, harvest, orchard trees |
| `workbench.cpp/.hpp` | workbench/station/wall/bed/coop/horse-post/jobs-post placement and meshes; wall spatial collision; recipes (horse post 30 wood, wall 5 wood at worker bench, etc.) |
| `camp_template.cpp/.hpp`, `camp_template.dat` | rotated European starter camp template (369 workbenches, 7 categorized chests, 584 fields, 2134 blocks), canonical `HousePrefab` extraction (exact settlement house: 283 shell blocks + 2 beds, door +Y local) and save/migration hooks |
| `chest.cpp` | chests, chest categories/filters (`cat_filter`, `find_proper_deposit`), room checks, theft aggro |
| `settlements.cpp/.hpp`, `factions.hpp` | `SettlementSystem`: ~150 camps, 4 shore European colonies, names, jobs[10], fields/orchards, crop strains, conquered area, template stamping, **wall_orders**, save/load |
| `npc.cpp/.hpp`, `npc_mesh.hpp`, `*_npc_assets.hpp` | `NpcSystem`: workers, jobs (farmer/logger/artisan/researcher/courier/deliveryman/brewer/scout/commander), production chains, combat, captures, AI research, delivery trips, **wall order builder**, navigation with DDA wall collision, horses |
| `weapons.cpp`, `weapons.hpp` | ranged weapons/ammo/reload/aim, projectiles, shooting skill, NPC damage, sniper/medic/grenadier |
| `ship.cpp`, `market.cpp/.hpp` | player ship anchor + per-empire supply/demand markets; ship anchored just offshore directly in front of the home settlement, hull angle parallel to the shore tangent, oriented hull collision |
| `horse.cpp/.hpp` | horse herds, riding, breeding (wheat), hitching at authored horse posts (3 per European camp), rope/standing animation, capsule collision, delivery/scout reservations |
| `pigeon.cpp` | wild pigeons, bread taming, Pigeon Coop breeding |
| `delivery.cpp` | delivery orders (once/indefinite), deliveryman trips, bundled cargo |
| `map.cpp/.hpp` | `MapSystem`: M world map (biomes, territory view, diplomacy popups) + fog-of-war discovery + Logistics export board (eligible owned settlements, export-resource toggle popup) |
| `research.cpp/.hpp`, `research_ui.cpp` | 27-card research tree (4 known roots GUNSMITHING/ANIMALS/IRONWORKING/DIPLOMACY), points/coins costs, AI procurement, pan/zoom research UI (R) |
| `hand.cpp`, `quality.hpp`, `saveio.hpp` | first-person hand/held item, quality grades `F E D C B A S SS SSS`, binary `.sav` POD helpers |
| `*_assets.hpp`, `blender/*.py`, `blender/*.blend` | Blender-authored voxel meshes and their export scripts/sources — do not edit generated asset headers by hand |
| `npc_sheets.cpp`, `npc_faction_sheets.cpp`, `banana_editor.cpp`, `pixel_editor.cpp` | C++ tools for sheet generation / standalone pixel editors |

### Keys (from `native_app.cpp`)

| Key | Action |
|---|---|
| WASD / mouse, Shift | move, look, sprint (horseback sprint too) |
| Space | jump |
| 1–5 | world speed ×1, ×2, ×4, ×8, ×16 (HUD `WORLD SPEED NX [1-5]`) |
| mouse wheel / 6–8 | hotbar selection |
| B | **Build menu** root: CONSTRUCTION / PRODUCTION. Production = field/orchard menu. Construction = walls/blocks + **WALL** / **HOUSE** tools. WALL: drag line creates wall orders (never auto-builds). HOUSE: hover ghost shows exact 8x8 settlement house (283 shell blocks + 2 beds, no other furniture) with DOOR marker/arrow facing settlement centre; press **R** to rotate orientation; click places house order. WALL OFF + left-click cancels one pending order tile or marks existing wall/house for demolition (touching any part of a house marks whole house); right-drag selects rectangle; marked structures red. Same free-worker (unemployed first, else farmer) dismantles marked walls/houses top-down collecting recovered items, and builds houses: crafts 2 beds at workshop (25 wood each) if missing, fetches wood (1 per block), physically moves/climbs to a stand position next to each block (reach ≤~1 block vertically / ≤2 tiles horizontally), builds exact model layer-by-layer bottom-to-top placing beds after floor before roof |
| E | context: dismount / mount nearest horse / ship market / jobs post / chest / workbench / inventory |
| C | crafting |
| R | research tree (pan/zoom, select card, fund coins, start) |
| M | world map (pan, zoom; biomes / logistics / territory; fog-of-war discovery; diplomacy popups) |
| F1 | toggle mouse capture |
| F3 | teleport to nearest **masonry stone** biome (15) |
| F4 | teleport to nearest **barren** biome (9) |
| F5 | teleport to nearest **Colorful Forest** biome (14) |
| F6 | teleport to nearest **black forest** biome (12) |
| F7 | teleport to nearest settlement |
| F9 | quick save (v41) |
| F11 | fullscreen |
| F12 | live frame dump to `/tmp/bp_live.bmp` + `.txt` |
| Esc | pause / back |
| P | face debug (while unfrozen) |
| Y | creative mode only: save current camp as template (`camp_template.dat`) |

### World map (from `biomes.cpp`) — no rings

Bounded **12.5 km × 12.5 km** map (4× smaller than old 50 km map; settlements/posts/render distances unchanged), 1 block = 32 units = 1 m, centre (0,0).

* **Coast**: one organic continent, not a box. `coast_field` = distance to the
  map border + multi-scale noise (lobes ~15 km ±6.9 km, bays ~4.4 km ±2.7 km,
  crags ~1 km, pebbles ~240 m), with a hard deep-sea wall at the border.
  `bp_shore_dist` divides the field by its gradient near the waterline so it is
  a real distance (beach band `BP_BEACH = 110`, clamps, spawn search). ~67-75 %
  of the map is land; every seed has its own outline.
* **Landing**: `bp_spawn_point` is the seed's mid-latitude landing used during
  generation. After settlements exist, `bp_settlement_shore_placement` places
  the new-game player on the beach directly in front of the player home
  settlement (camp -> shore -> spawn -> ship line = shore normal) facing the
  camp; the ship anchors offshore on the same normal, parallel to the shore
  tangent; rival/European settlement ship anchors use the same front-shore rule.
* **Biomes**: **17 biome ids** in **24 Voronoi regions** (roughly equal,
  jittered 6×4 lattice, biome types shuffled per seed): TUNDRA..JUNGLE (0..8),
  BARREN 9, TROPICS 10, FLOWER 11, BLACK 12, BLAST 13, COLORFUL 14, STONE 15,
  CLAY 16.  Land share varies per seed.
* **Settlements**: ~150 generated camps across the island, deterministic per
  seed (CELL 110 km grid, 52 km minimum separation), at least 45 km inland,
  never in sea/stone/clay. Four shore camps are the European colonies
  (player + 3 AI powers) and use the rotated `camp_template.dat`; the rest are
  native camps until captured/europeanized. Player home starts conquered.
* **Camp template**: 369 workbenches = 348 perimeter walls + 12 beds + 1
  artisan table (kind 1) + 1 brewer table (kind 2) + 3 pigeon coops (kind 3)
  + 3 horse posts (kind 5) + 1 jobs post (kind 4); 7 chests with fixed roles
  (`BREAD`, `BEER`, `TOBACCO`, `CIGAR`, `WOOD`, `WHEAT`, `SEEDS`); 584 fields
  (wheat, tobacco, orchard); 2134 blocks. Older saves get horse-post/jobs-post
  migration automatically.
* **Fog-of-war discovery** (`map.cpp`): Voronoi territory = nearest settlement.
  Entering a territory permanently reveals its biome and owner/faction; map
  chart/territory/minimap shows unexplored sea blue, unexplored land grey with
  black coast outline, hides biomes/markers/names/routes, and gates diplomacy
  and pigeon contact until that faction is known. Discovery is saved in v40+.
* **Ground rendering** (`ground_backend.cpp`): per-tile sample cache
  (`bp_tile_info`), batched textured layers, screen-space culling, far chunks;
  atlas = 19 layers (17 biomes + beach + ocean). Near ground draws out to 48
  blocks; fogNear 800 / fogFar 5000; authored trees to 5100, structures to 5200.

### Numbers that are live in the C++ game

* Window logical size 1280×720, block/tile 32 (1 m), world 12.5 × 12.5 km.
* Map (`M`, `map.cpp`): zoom half-extent 6000..200000 units, pan clamped to the
  map. Chart N=160 covering 1.6× the view, rebuilt only when the view leaves
  it or gets <0.3×; pan/zoom crop/scale it; markers, hit-tests, delivery routes
  and fog mask map through the view rectangle. Zoomed-out chart pixels
  majority-vote 2x2/3x3 samples. Icon markers cached.
* Renderer: OpenGL 3.3 core (`gl_scene.cpp`, GLSL 330) for 3D scene, SDL2
  renderer for sky/ground/HUD/menus; 60 FPS target; full authored meshes at
  visible distances (no substitute LODs); instancing + frustum/distance/fog
  culling; far NPCs throttle at ~2 Hz beyond 2600 units.
* Speed: keys 1–5 or `BP_SPEED=1..5` → ×1..×16 simulation time (HUD label).
* Axe cooldown 2.0 → 0.1 s over skill; swing anim 0.32 s; tree hit range 120,
  facing dot ≥ 0.55; 3 hits to fell, 6 for ironwood.
* Player: health 100, hunger 100 (burns 100 per 600 s; at 0 health −2/s; at
  ≥ 80 health +1.5/s), stamina 30 (sprint −14/s, recover +8/s), speed 220,
  sprint ×1.65, eat +35 hunger. `BP_IMMORTAL` is opt-in only.
* Day clock: wraps at 900 s; dusk 540–660, night 660–840, dawn from 840.
* Crops: 180 s growth. Quality: 9 grades, sell price moves 5 % per grade.
* Settlements/jobs: `Settlement::jobs[10]` in memory (UI exposes 9 roles:
  FARMERS, LOGGERS, ARTISANS, RESEARCHERS, COURIERS, DELIVERYMEN, BREWERS,
  SCOUTS, COMMANDERS); unemployed = `job -1`; jobs post near campfire opens
  immediate incremental `sync_jobs`; `auto_assign_jobs` staffs table roles.
* Production: artisan converts 300 leaf → cigars in 4 s; brewer converts 300
  mash → beer in 4 s; workers fetch/haul up to 300, deposit to category chests;
  farmers handle compact field chunks and haul raw/leaf at ≥40.
* Wall construction orders: 5 wood per wall; builder is first healthy
  unemployed (`-1`), else first farmer; fetches wood from local chests, crafts
  at settlement workbench (kind 0 preferred, else table kind 1/2), places exact
  ordered tile + rot (horizontal `rot 0`, vertical `rot 1`).
* Horses: post (`kind 5`, authored `horse_post.blend`) capacity 4, attract
  6000, stand ring 140, 3 posts per European settlement; rope anchored to mesh
  muzzle; stationary gait 0.
* Pigeons: wild perch/fly, bread taming, coop breeding; diplomacy/contact gated
  by discovered factions.
* Research: 27 cards, 4 known roots; costs/points are the ×10 table in
  `research.cpp`; player and AI pay coins/points; R opens the tree UI.
* Economy: per-empire `MarketSystem` supply & demand only (no inland premium); absorption capacity `1200 + 450×settlements` so thousands of units are needed to depress prices. Logistics exports: player-owned settlements with a sellable chest category + COIN chest appear on Logistics; clicking opens resource ON/OFF popup; player-faction Couriers ride horses, load max 120 cargo + 30 food, sell through `MarketSystem::sell` (updating supply/demand), route through nearest owned settlements for food when far, and deposit coins in their native settlement's COIN chest. Chest category COIN replaces Deliveries/DELIVERIES. All AI European camps auto-configure the same supply line in `ai_research_update` (convert a non-sellable chest to COIN, auto-toggle available sellable resources, couriers export via same `work_courier_export`), and their profits in COIN chests feed AI research/army via `faction_coins`.
* Camp template: 369 wbs / 7 chests / 584 fields / 2134 blocks (see World map).
* Wall/house construction & demolition: wall 5 wood per wall; house exact model 283 wood blocks + 2 beds (25 wood each at workshop); worker hauls from chests, builds floor→roof layer-by-layer, places 2 beds; demolition removes top-down and returns wood/beds to worker inventory; house touching any part marks whole house.
* Physics under speed-up: world speed ×16 / fast-forward / far-NPC 0.5 s batches are substep-integrated. Player substeps only when moving/airborne: horizontal max 16 units, vertical max 8 units; grounded idle does one static collision pass instead of 40; NPC/settlement/ship collision runs once per frame. NPC movement at 8 units/step with wall+floor support validation; horses use swept 4-unit steps, solid-cell collision vs block columns z0..2 / workbenches / chests / camp walls, and local grid BFS through gates. NPCs unstick via nearest 9-point-clear point instead of teleporting home; horses unstick from obstacles.
* Couriers dismount on arrival at route stops/ship/home, do stop work (food restock, selling, coin deposit, cargo loading) on foot, walk back to the parked reserved horse, then remount only for the next travel leg; horses do not collide with NPCs or the player (mounted player ignores NPC body collision).
* Horse pathing: `horse_build_path` uses a water-aware 81×81 cached grid (shore>=55, solid-cell collision) with A* (visited cap 3000), chunked 32-cell goals, one cached path per horse reused until target changes/exhaustion, one path attempt per horse per tick, and a 12-tick failure cooldown; fallback slides directly instead of retry-looping BFS. At ×16 profiled horse path cost dropped from 500–1500 calls/815–1552 ms per second (2–5 fps spikes) to <=35 calls/<=156 ms per second with no sustained frame spikes.
* Gates: every template perimeter opening is widened from 2 cells to 4 cells (`camp_widen_gate_openings` removes the closest wall on each side of each opening in `CampTemplate::load`); loading pre-v45 saves applies the same widening to existing placed settlement perimeter walls.
* Starter horses: new games spawn 2 adult free horses beside the player at the home-shore spawn (`spawn_starter_horses`) plus 2 more already hitched next to the two nearest home-settlement horse posts (`spawn_hitched_starter_horses`), all on valid land/spaced; wild sparse herds remain global. Idle couriers no longer reserve horses until export cargo actually loads and release when no exports are enabled.
* Horse breeding: manual (3 wheat, select two eligible adult unreserved horses within 450 units, 2.4 s face-to-face -> foal at midpoint; foal grows adult over 900 game seconds) and daily European wheat-settlement auto-breeding (<=10 horses in camp area, 35% chance at day rollover, needs 2 wheat/bread, picks two eligible horses).
* NPC pathing: grid BFS paths now start at the current cell centre (`nav_i=0`) so an NPC beside a freshly built wall does not cut through the corner, and any body-clearance/step failure immediately drops the stale path (`nav_n=0`, cooldown reset) so the next update re-plans around the new wall instead of retrying the same invalid step forever.
* Player start inventory: new normal games spawn with only an axe in hotbar slot 0 (`hotbar[0]=ITEM_AXE`, count 1); all other hotbar/inventory slots empty (creative mode keeps its separate debug kit).
* Player vs native combat: native axemen (role 1) render an axe in hand and bowmen (role 2) render a bow via the GL NPC shader (procedural weapon vertices groups 20–23); native warriors run to a fanned attack ring around the player instead of stacking/pushing, melee hold ~62 units (hit range 75), archers hold ~500 (range 620), and back off if crowded. Player can block while holding axe + RMB; blocking drains stamina slowly (3/s), stops when stamina is exhausted (must release to reset exhaustion), slows movement, and negates frontal incoming hits. Native warriors deterministically guard (axe/bow raised) between attacks; a frontal axe hit into an active guard is blocked and briefly opens the guard (`NPC BLOCK` under trace).
* Playtest combat spawn: new normal games also spawn 2 hostile native NPCs beside the player (NATIVE AXEMAN role1 + NATIVE BOWMAN role2) via `NpcSystem::spawn_native_attackers`, so axe/bow visuals, spread/run, player block and NPC guard/block can be tested immediately.
* Combat telegraph: NPC attacks now have a visible charge-up wind-up (`attack_windup`: axe 0.55 s, bow 0.65 s, musket 0.55 s / sniper 0.85 s, capped to 65% of cooldown) before damage resolves; NPCs freeze in an increasingly raised-weapon pose with orange glow during wind-up, then play a 0.36 s strike/release animation. Player can dodge out of range or block during the wind-up to negate the hit.
* Combat stagger/dodge: a damaged NPC interrupts wind-up/guard, gets knocked back ~24 units and is stunned (`stagger` ~0.42 s); a player hit takes ~34 units knockback away from the attacker with collision checks. Engaged native NPCs make semi-random short sidesteps (random side/duration, cooldown 0.55–1.3 s, higher chance when player crosshair is aligned) that shift their attack-ring target tangentially while they continue spacing/attacks.
* Combat stagger/dodge: a damaged NPC interrupts wind-up/guard and is stunned ~0.95 s while knockback slides it 125 units away at 260/s with body-clearance steps (outside melee range); a player hit is knocked 120 units away at 300/s over time with collision checks and locked out of movement/block/swing for ~0.95 s. Engaged native NPCs sidestep tangentially at run speed (`n.speed*1.35`) toward a random-side target ~65 units sideways for 0.45–0.80 s, cooldown 1.0–2.0 s, chance boosted when crosshair-aligned.
* Goofy decapitation: an unblocked axe hit above NPC neck height (`hitz >= n.z+44`) sets `headless`, launches the head as a bouncing 3D prop, stops headshots afterward, and drains 5% of max health per second (`head_bleed_max*0.05`). The headless torso keeps normal AI/attack; detached voxel head rests on ground at z=8 and turns so its eyes face the torso; red neck stump + arcing blood particle cubes render from the cut.
* Dismemberment: hit zones classify head/torso/arms/legs. Cutting an attacking arm moves the weapon to the other hand and doubles attack cooldown (half attack speed); one leg cut halves movement speed with bunny-hop bob; both legs cuts movement entirely; both arms cuts all attacks and makes the NPC run away. Every cut/shot-away part adds +5% max-health bleed per second and scales blood spray. Torso cut halves health once, drops head+arms 22 units to leg-top (smaller/lower hitboxes), hides torso and renders a lowered voxel head; cuts are transient, head physics/bleed unchanged otherwise.
* Combat movement pacing: native chase speed 1.05× (melee) / 0.72× (bow), sidestep dodge 1.15×, both-arm flee 1.25×; knockback slides at 150/s NPC (half with one leg, none with both legs) and 190/s player, still clearing melee range within the 0.95 s stagger.
* Dismemberment chance: each hit adds damage to the targeted part's transient `part_dmg[6]`; cut roll uses skill disparity `base=clamp(0.475+0.325*(attacker_skill-defender_max_combat_skill),0.15,0.80)` (15% at level 0 vs max, 80% at max vs level 0) multiplied by `clamp(part_dmg/part_threshold,0,1)` (head36, limbs32, torso80). Player melee passes `p.axe_skill`; ranged shots store and pass the firing skill into `damage_at`.
* Player decapitation: enemy melee/ranged hits accumulate head/arm damage (weights head28%, arm0 22%, arm1 22%, body rest) and use the same skill-vs-skill cap (15–80%) × part damage threshold (head36, arms32). On cut, `Player::headless` triggers; head flies/bounces to ground with 5% max-hp/s bleed, game-over at 0 hp; POV stays at the detached head; during flight POV rolls with head spin (`head_roll`, zeroed on ground impact) and at first ground impact eyes lock onto torso then remain fixed (`head_impact`). Headless WASD movement is camera/head-relative (`head_yaw`) while mouse continues rotating body facing (`p.yaw`), body controls/inventory remain active, and the headless body is rendered with the authored European NPC model (head vertices hidden, player-faction coat, appended procedural axe/bow mesh, walking leg/arm swing, attack swing and block pose, `cutMask` for missing arms/offhand weapon) plus neck stump/blood gush.
* Player full dismemberment: enemy hits pick uniformly among six parts (head, torso, left/right arm, left/right leg) and use the same skill cap × part-damage roll (head36, torso80, limbs32). Effects: head detached POV; arms offhand/disable; one leg = half speed + bunny-hop (body/camera bob), both legs = immovable/no jump/no riding; torso = health halves once + POV drops 22 to leg-top; both legs drop POV an additional 23; head-impact POV lock targets the lowered torso (`32 - drop`); each lost part adds +5% max-hp/s bleed (max 6 stacks), torso/l/arms/legs spawn detached props (`spawn_player_part`) that fly/land. `render_headless` body uses cutMask bits1/2/4/8/16/32, shader drops torso/bothLegs geometry, and first-person camera render applies `body_drop` + one-leg bob.
* Player arms: enemy cuts use same rolls; cut arms spawn detached arm props (`spawn_player_arm_part`) that fly/bounce/land with blood gush. One arm => weapon moves to other hand on body model and first-person held view is horizontally mirrored via render-target flip when the right/weapon arm is gone; all player attack cooldowns/reloads ×2; both arms => no hand-held item rendering/actions, no block/use/place/eat, bleed 5% max-hp/s per lost part stacks; arms reset on pause restart/load.
* Dismemberment visual props: cut head/arms/legs/torso become system-level `DetachedPart` props (`detached_parts_`) independent of NPC lifetime: they fly, bounce, and land on the ground even if the NPC dies. No ground blood pools/rectangles — only blood gushing from body stumps and detached parts. Offhand weapon geometry is Y-mirrored onto the +Y arm so it sits in the hand.
* New normal games spawn 2 passive static villagers near the player (`spawn_native_attackers` now creates role0/job-1 `PASSIVE VILLAGER 1/2`, `passive_static=true`, skipped by AI movement/attack; name-prefix fallback keeps them passive after reload). Each passive villager watches the other: when one has any cut part, the other throws a 0.55s medicine grenade at them (2.2s cooldown, arm toss animation, trace `PASSIVE HEAL`), triggering the burst/regrow so the player can watch the scale-in healing loop.
* Medicine/healing burst regrows ALL cut body parts of every NPC and the player in radius: clears cut flags immediately (bleeding stops), heals +30% max hp as before, removes old detached props within burst radius, starts 0.6s scale-in animation (`regrow_mask`, `regrow_t`) rendered by GL NPC attr15/`iRegrow` + cutMask high bits; player POV instantly returns from detached head to body, and all dismemberment/POV/weapon debuffs clear.
* New normal games spawn **one hostile TEST ARCHER** (native role2 bowman, 420 units ahead toward home camp) instead of the two passive test villagers. Archer kiting: cancels bow wind-up when target closes <420, won't start a shot <340, retreats hard <360 with shore-safe fan directions, backs off to stand ring500, approaches >580; wrapper/pathfinding reject sea cells (`bp_shore_dist<40/45`, shore-safe retreat candidates). Passive pair code still exists for legacy saves but is no longer spawned on new games.
* Test archer bow: wind-up charge raises bow and draws offhand; release uses bow-specific shader recoil (distinct from axe swing) and spawns a real arrow (`NpcSystem::npc_arrows_`, speed1100, maxd1900, dmg12, skill shooting_skill) toward player chest; arrows sub-step up to20 units, collide with player cylinder r30 z+2..74, use normal damage/block/dismember logic, otherwise expire; `draw_arrows` renders 3D-projected wooden shaft + steel tip + fletching overlay each frame.
* Save: `.sav` magic `SWCP21`, **version 46**; requires version ≥46 (v46 is
  the 4× world-scale format; older pre-scale saves are intentionally rejected); older saves
  discovery loaded from v40+, wall orders from v41+, wall demolition marks from
  v42+, house orders/instances from v43+, export toggles from v44+, gate
  widening migration for pre-v45 saves; older saves
  get migration and discovery defaults.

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

Bounded **12.5 km × 12.5 km** map (`BP_WORLD_HALF=200000`, `BP_WORLD_SCALE=4`), 1 m = `TILE` px, `x, y ∈ ±200000`; north (-y)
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
