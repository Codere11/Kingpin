# SettleWest — project context for agents

Read this first. Full details: `HANDOVER.md`, `EndMVP.md`, `SAVE.md`, `BUGS.md`.

## What this is
SettleWest: a C++ game in `BlockProject/`. 12.5 km x 12.5 km island world (ocean on
(4x linear scale-down from the old 50 km map; settlements keep their size).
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
  `item_icons/`, `npc_sheet*.bmp`, `camp_template.dat`, `*_assets.hpp`).
- `BlockProject/Makefile` — canonical build for `blockproject_native`
  (`make -j12`, links SDL2 + `-lGL`).
- `BlockProject/blender/` — Blender export scripts and all authored `.blend`
  sources (`horse_post.blend`, `wall.blend`, `bed.blend`, `brown_horse.blend`,
  `npc.blend`, `tree_regular.blend`, `chest.blend`, `workbench.blend`, ...).
- `BlockProject/npc_sheets.cpp`, `npc_faction_sheets.cpp` — sprite sheet
  generators (C++ tools, run manually).
- Docs: `EndMVP.md` (MVP plan), `HANDOVER.md` (system map), `SAVE.md`,
  `BUGS.md`, `NEEDS.md`, `BlockProject/README.md`.

## Runtime / debug hooks (real binary)
- `--seed N` deterministic world. `--slot N --new|--load` bypass menu.
  `--shot screen|map --out PATH [--zoom HALF] [--at X,Y]` renders real frames,
  writes `PATH.bmp` + `PATH.txt` (seed, player, map state, camps, chart colour
  under each camp, fog/discovery state), exits.
- F12 in game: `/tmp/bp_live.bmp` + `.txt`. F9 quick-save.
- `BP_TRACE=1` — trace to stderr (START faction shores, DISCOVER territory,
  CAMP TEMPLATE stamped, AUTO JOB, WALL ORDER/WOOD/CRAFT/BUILT, SCOUT/
  COMMANDER/ATTACK/CONQUEST, etc.). Avoid `BP_FAST_DT=1` + `BP_TRACE` (huge).
- `BP_SPEED=1..5` or keys 1–5 — world speed ×1..×16.
- `BP_CREATIVE=1` / `BP_IMMORTAL=1` / `BP_AUTO_ACK=1` (opt-in test
  hooks; creative starts template camp and Y saves template).
- `BP_PROFILE=1` frame timings; `BP_DUMP=1` ASCII world + camps.
- `BP_AT=X,Y` teleport; `BP_TERRITORY=1` force territory shot;
  `BP_ATLAS_DUMP=1` dump ground textures; `BP_ECON_LOG`/`BP_ECON_EVERY`
  economy instrumentation; `BP_SHOT_FRAMES=N`, `BP_FS`.
- `SETTLEWEST_SAVE_DIR` overrides save directory (external launcher passes
  its repo `saves/`).

## Game facts worth knowing
- 1 block = 32 units = 1 m. `BP_WORLD_HALF = 200000` units (12.5 km across), `BP_WORLD_SCALE = 4` preserves the old coastline/biome shapes scaled down; world-placement/strategic distances use `/BP_WORLD_SCALE`, settlement/template/render/interaction distances stay physical.
- New normal game spawn inventory: only 1 axe in hotbar slot 0; no starter sniper/ammo/medicine/pomegranade/pickaxe. Creative mode (`BP_CREATIVE`) still receives its creative building kit.
- Native combat: role1 axe / role2 bow weapons are procedural GL NPC mesh groups 20/21 (axe) and 22/23 (bow), driven by `GlNpcInstance.weapon/swing/block`; `NpcSystem::combat` fans attackers with deterministic side slots, engages when settlement conflict active, holds melee ring ~62 / bow ring ~500 and backs off if crowded. Player RMB with axe blocks (slow 3/s stamina drain, exhaustion lockout, frontal negation); NPCs guard deterministically between attack anims (`blocking/block_anim/block_recover`), `axe_hit` blocks frontal guarded hits and opens guard briefly. Transient state is not serialized.
- Playtest combat: normal new games call `spawn_native_attackers` beside the player (one native axeman role1, one native bowman role2) for immediate combat testing; skipped in creative mode/loads.
- NPC attacks telegraph before damage: `combat` starts `attack_windup`/`attack_windup_total` (0.55 s axe, 0.65 s bow, 0.55/0.85 s musket), freezes movement, then resolves damage at wind-up end only if still in range; `attack_anim` 0.36 s plays the strike after. GL shader raises right arm/weapon with `iCombat.w` charge and tints the NPC/weapon orange; `iCombat.y` swing now uses a fast strike + recovery curve.
- Combat feel: NPC axe hits set `stagger` (~0.42 s, interrupts windup/guard, 24-unit knockback), combat records hit push direction and native_app applies ~34-unit collision-safe knockback to the player; native engaged NPCs opportunistically sidestep tangentially (random side/duration, cooldown, crosshair-alignment-weighted chance) while maintaining attack spacing.
- Combat feel: NPC hit sets `stagger` 0.95 s + `knock_left=125` at 260/s collision-checked; player hit gets 120-unit knockback at 300/s over time, 0.95 s stagger disabling movement/block/swing. Native dodges use walk/sprint movement toward a 65-unit sideways target (0.45–0.80 s, cooldown 1.0–2.0 s, crosshair-weighted chance), never teleporting.
- Decapitation (`axe_hit`): ray-sphere head zone (z+54 r13 + body z+28 r23); hit point height >= z+44 on non-headless NPC triggers `headless`, head ballistic prop (`head_x/y/z/vx/vy/vz/yaw/spin`, bounces to ground z=8, settles facing torso), bleed 5% max hp/sec in update, headless body AI unchanged; GL shader hides original head vertices (`iHeadless` attr 13 hides group0 z>46.5), `collect_gl` renders voxel head + neck stump + blood droplet cubes via `GlInstance`/`drawBoxes`.
- Dismemberment (`npc.cpp`): `npc_classify_part` maps hit point to head/torso/arm0/arm1/leg0/leg1; `npc_cut_part` tracks `headless/torso_cut/arm_cut[2]/leg_cut[2]`, halves health once on torso cut, launches head prop, and updates bleeding = 5% max hp/sec per lost part; `npc_move_toward` blocks both-legs movement and halves one-leg speed; combat doubles cooldown when attacking arm lost and makes both-arm NPCs flee with no attacks; GL `iCutMask` attr14 hides cut groups, moves weapon to offhand (bit32), drops arms/weapon 22 on torso cut, drops body 23 on both legs; collect_gl draws attached/detached voxel head + stumps/blood jets scaling with parts lost.
- Combat speed tuning: NPC knockback 150/s (0 if both legs cut, half if one), player knockback 190/s; native chase 1.05× melee / 0.72× bow, dodge 1.15×, flee 1.25×.
- Dismemberment props: `NpcSystem::detached_parts_` (`std::vector<DetachedPart>`, kinds0=head,1/2=arms,3/4=legs,5=torso) are spawned by `npc_cut_part` and updated globally in `NpcSystem::update` (gravity/bounce/land, independent of NPC death), rendered in `collect_gl` with limb/head boxes and blood jets; no ground blood pool geometry. Clear on `clear_all`/`load`. Offhand weapon shader mirrors Y (`if(weaponOffhand)p.y=-p.y;`).
- Dismemberment chance: `npc_try_cut` uses `Npc::part_dmg[6]` thresholds (head36/limbs32/torso80) and skill disparity cap `0.475+0.325*(atk-def)` clamped 0.15..0.80; `axe_hit`/`damage_at` take attacker_skill, weapons shots carry `skill`, native pass `p.axe_skill`.
- Player dismemberment: enemy `combat` selects uniform part 0..5 (`1<<part` bits in `player_cut_done_/pending`, threshold head36/torso80/limbs32), native_app processes `take_player_cuts`: arms/legs/torso spawn `DetachedPart` via `spawn_player_part`, head -> detached POV (ground-impact aim targets torso center lowered by torso/both-leg drops), torso halves health once, both legs stop movement/jump/riding and POV camera drops 22(torso)+23(both legs) via render-only `p.z` offset, one leg halves speed and adds body/camera bunny-hop bob; bleed = 5% max hp/s per lost part. `collect_player_body_gl` cutMask includes torso/arms/legs and its bob handles one-leg hop.
- Passive test NPCs: `spawn_native_attackers` now creates two `PASSIVE VILLAGER` role0/job-1 `passive_static` NPCs near player (skipped early in update; trace `PASSIVE NPC`). In passive update, if the other passive has lost parts and self has <= their part count, throw a `HealGrenade` (kind0, dur0.55s) at them with `heal_cd=2.2s` and `attack_anim=0.36f`; burst then regrows automatically.
- Medicine regrow: `update_medics` medicine burst heals/regrows every NPC in R700 regardless role/faction, sets `player_regrow_pending_` for player, deletes `detached_parts_` within R700; `npc_regrow_all` clears cut flags/part_dmg and starts `regrow_mask/regrow_t` (0.6s); shader attr15 `iRegrow` plus `cutMask>>6` mask scales parts in (head from neck, torso from waist, limbs from pivots); native_app `take_player_regrow` clears player cuts/POV instantly, sets `p.regrow_*`; `collect_player_body_gl(...,regrowMask,regrowProgress)`.
- New-game test NPC: `spawn_native_attackers` spawns one hostile `TEST ARCHER` (role2, native bow, home_camp nearest nonconquered native) 420 units along dir; `combat` archer kiting cancels windup<420, no new shot<340, emergency retreat<360 via shore-safe candidate fan, backs to ring500, approaches>580. NPC movement/pathfinding reject water via `g_npc_seed` with `bp_shore_dist` checks in `npc_cell_passable`/`npc_point_clear`/`npc_move_toward` (45 margin) and shore-safe `npc_unstick`.
- Archer projectiles: `NpcSystem::npc_arrows_` spawned on role2 bow release (speed1100, dmg12, skill shooting_skill, aimed at player chest); updated at top of `combat` with 20-unit substeps and player cylinder hit -> `add_player_damage(...,ranged=true)`, maxd1900; `draw_arrows` called in native render after heal effects. Bow shader (`wpn>1.5`) has separate aim draw/recoil pose for bow arm and draw hand instead of axe swing.
- Far-NPC/perf: `NpcSystem::update` uses `far_budget=64` per frame and clamps far catch-up dt to0.6s; NPC sea avoidance uses cached 32-cell shore map (`npc_shore_cell_dist`, margin50) with `npc_pos_on_land`/`npc_cell_on_land`; no `bp_shore_dist` in hot cell passable/point-clear paths.
- Test shooters: `spawn_native_attackers` spawns 2 hostile European shooters (`TEST MUSKETMAN` role1 musket skill0.6 and `TEST RIFLEMAN` musket+rifleman skill0.8) near player home_camp rival faction; musket/rifle shots spawn `NpcArrow` bullets (distinct visible tracer, speeds 1500/2100/2800, damage 26/55/80, maxd 1300/2200/3800), headless spread ±26°/±17° same as bows; musket branch kites (danger 300/480/900, stand 430/760/1400, shore-safe fan, cancel windup at 340/500/950, no shot under danger*0.85). Procedural gun meshes groups24/25 musket and26/27 rifle appended to native+euro NPC meshes; shader gun aim/recoil pose (`wpn>2.5`); player normal starter hotbar now AXE/BOW? replaced: `ITEM_AXE, ITEM_RIFLE, ITEM_AMMO×50`.
- Test shooters: `spawn_native_attackers` now spawns two hostile `TEST GRENADIER 1/2` (role1, grenadier=true, ammo=10 pomegranades, hostile_test=true, health130) at 480/600 units; `update_medics` grenadiers now target hostile_test player (or at-war player faction), check self/friendly blast radius 420, throw cooldown3.2s for hostile test, set attack_anim; `combat` gives grenadiers a no-melee shore-safe kite branch (stand650/danger400). Player normal starter hotbar: AXE, RIFLE, AMMO×50, POMEGRENADE×10.
- Save file version **46** (`native_app.cpp` `save_game`; magic `SWCP21`;
  requires ≥46; pre-v46 saves are from the old 50 km world and rejected). v40 MapSystem discovery; v41 `wall_orders`/`wall_group_seq`;
  v42 `wall_demolish`; v43 `house_orders`/`houses`; v44 settlement
  `export_enabled`; v45 gate-widening migration (template perimeter openings
  widened 2→4 cells by removing the nearest wall on each side; pre-v45 loads
  apply the same removal to placed perimeter walls); `Settlement::jobs[10]` serializes first 8 for compatibility
  and `recount_jobs()` restores the rest. Saves in
  `$SETTLEWEST_SAVE_DIR` or `~/.local/share/SettleWest/saves/slot<N+1>.sav`.
- Factions: 1 Mingland (England, red), 2 Cance (France, blue), 3 Krain
  (Spain, yellow), 4 Tortugal (Portugal, green). One colony per cardinal
  shore each seed: player on west, three AI powers on north/east/south in
  random order; ~150 camps total, rest native until captured/europeanized.
- New-game spawn: player stands on the beach directly in front of the home
  settlement facing the camp; player ship anchors just offshore on the same
  shore normal, hull bow heading parallel to the shoreline tangent (oriented
  hull collision). `bp_settlement_shore_placement` in `biomes.cpp`; other
  European settlement ship anchors use the same front-shore rule.
- European camp template (`camp_template.dat`): 369 workbenches = 348 walls +
  12 beds + artisan kind1 + brewer kind2 + 3 coops kind3 + 3 horse posts kind5
  at (-13,-39),(-7,-39),(-1,-39) bz0 rot0 + 1 jobs post kind4 at (1,0) bz0 rot1;
  7 chests with roles BREAD/BEER/TOBACCO/CIGAR/WOOD/WHEAT/SEEDS; 584 fields
  (wheat/tobacco/orchard); 2134 blocks. Migration ensures horse posts/jobs post
  in old saves and non-template European camps.
- Settlement jobs: UI has 9 roles (mapping `JOB_IDS={0,1,2,3,7,5,6,9,8}`:
  FARMERS, LOGGERS, ARTISANS, RESEARCHERS, COURIERS, DELIVERYMEN, BREWERS,
  SCOUTS, COMMANDERS); unemployed = `job -1`; E at jobs post opens 3×3 menu,
  `sync_jobs` incremental, `auto_assign_jobs` staffs table roles.
- Build menu (`B`): root CONSTRUCTION / PRODUCTION; Production = existing
  field/orchard designator; Construction shows settlement walls + WALL toggle;
  drag line creates `WallOrder{tx,ty,rot,group}` only (rot0 horizontal, rot1
  vertical), never auto-builds; WALL off + left-click cancels only that clicked
  tile, or marks an existing kind-8 wall for demolition; right-drag cancels/marks
  only selected rectangle. Marked walls show red overlay; same builder
  (unemployed first, else farmer) walks to them, removes them via
  `WorkbenchSystem::remove_wall` and keeps recovered ITEM_WALL in inventory
  (`WALL DEMOLISH` trace). Construction also has HOUSE tool: hover ghost of
  exact settlement `HousePrefab` (283 shell blocks + 2 beds, no furniture)
  with DOOR arrow facing settlement centre; **R** rotates preview/orientation
  (Build menu consumes R, does not open research); click queues `HouseOrder`. Worker
  crafts 2 beds at workshop (25 wood each) if missing, fetches wood (1 per
  block), moves/climbs to a nearby stand cell (`pick_stand`, `move_to_stand`,
  `house_climb`) before each block and places only within ~80 horizontal /
  50 vertical units (≤1 block height off), builds exact model floor→walls→roof
  with beds placed after floor before roof, then records `HouseInstance`
  (`HOUSE BED`, `HOUSE BUILT`). Clicking any part of a built house with WALL OFF marks it
  `demolish`; worker removes blocks top-down (`BlockWorld::remove_block`),
  beds via `WorkbenchSystem::remove_kind_at(9,...)`, recovers wood/beds into
  inventory (`HOUSE DEMOLISHED`). Builder (unemployed first, else farmer) fetches wood from local
  chests, crafts 5 wood/wall at workbench kind0 (fallback table kind1/2), then
  places exact tile/rot.
- Workers: haul up to 300; artisan 300 leaf → cigars in 4 s; brewer 300 mash →
  beer in 4 s; chest category routing (`find_proper_deposit`, negative
  `cat_filter=-item_id`); farmer fields assigned compact chunks, raw/leaf haul
  threshold 40; hunger break threshold 80.
- Map/discovery: Voronoi territory per settlement; exploring reveals biome/
  owner/faction permanently; unvisited sea blue, land grey with black coast;
  unvisited markers/biomes/names/routes hidden; diplomacy/contact requires
  known faction; discovery saved in v40+.
- Horse posts (authored `horse_post.blend`, scale 8.5, height 56.58): kind5,
  capacity 4, attract 6000, stand ring 140 fanned toward camp center; rope
  anchored to mesh muzzle + head transform; stationary gait 0; 3 posts per
  European settlement.
- Research: 27 cards, 4 known roots (GUNSMITHING, ANIMALS, IRONWORKING,
  DIPLOMACY), ×10 point/coin costs, player + AI buy, R opens tree UI.
- Inventory drag moves full stack id/count/grade, merges matching IDs to cap
  100 with `quality_merge`, swaps full triples; no stack loss.
- NPC pathing (`npc.cpp`): `npc_build_path` stores paths starting at the current cell (`nav_i=0`); `npc_move_toward` validates full 9-point body clearance each substep and on failure restores position, clears `nav_n/nav_i`, and resets `nav_fail_cd` so newly placed walls trigger a fresh detour next update instead of a stuck retry loop.
- Physics / speed-up: player movement substeps only when actually moving/airborne (horizontal max 16 units, vertical max 8 units); grounded idle runs one static collision pass. Dynamic entity collisions (`npcs/settlements/ship`) run once per frame, not per substep. NPC `npc_move_toward` and horse movement are substep-integrated (8 units per NPC step, 4 per horse) so world speed x16 / far-NPC batching cannot tunnel walls or floors. NPC `npc_unstick` uses 9-point body clearance (`npc_point_clear`) and nearest clear ring instead of teleporting home; horses have `rebuild_solid`/`horse_blocked` collision against blocks at z0..2, workbenches, chests, camp walls, with grid BFS (`horse_build_path`) through gates and swept slide movement.
- Couriers: `work_courier_export` uses `ride_horse` (reserved/parked) + transient `ride_mounted` / `rider_at_stop`. Travel legs are ridden; on arriving at a stop/ship/home the courier dismounts first, walks to chest/task on foot, walks back to the parked horse via `walk_to`, then remounts for the next leg (`COURIER DISMOUNT/MOUNT` under `BP_TRACE`). Horses are terrain-only solids: they never collide with NPCs or the player; mounted player skips `npcs.collide_player`.
- Horse pathing (`horse.cpp`): `horse_build_path` uses local R=28 BFS with lazily cached passability (solid cells + shore dist >=55), chunked 22-cell goals and water-aware paths; `Horse` caches path with `nav_tx/nav_ty`, one BFS attempt per `g_horse_tick`, failure cooldown `nav_fail_tick`, fallback to direct slide instead of tight retry loops. Profile via `BP_PROFILE=1` prints per-second `PROFSEC/SIMSEC/NPCSTATS/HORSESTATS/RENDERSTATS`.
- Player starter horses: new games call `HorseSystem::spawn_starter_horses` at the player/home-shore spawn (2 free adult horses beside the player) and `spawn_hitched_starter_horses` (2 more already hitched at the two nearest home horse posts, valid land/unblocked). `HorseSystem` constructor only generates sparse wild herds. Couriers reserve a horse only when actually loading export cargo (not while idle/export-empty) and release it if exports are disabled. Reproduction: player uses 3 wheat + two clicks on eligible adult unreserved horses within 450 units (2.4 s dance -> foal); European wheat settlements with <=10 nearby horses may auto-feed 2 wheat/bread at day rollover (35%/day) to breed two eligible horses; foals grow to adults in 900 game seconds.
- Renderer: OpenGL 3.3 core (`gl_scene.cpp`, GLSL 330) 3D scene + fog/
  authored voxel meshes; SDL2 renderer sky/ground/HUD/menus. No substitute
  LODs for visible authored art; ground range 48, structures 5200, trees 5100,
  fogNear 800 / fogFar 5000; far NPCs update at ~2 Hz >2600 units.
- Chests: city/chest category includes **COIN** (`CHEST_FILTER_COIN=-2`; old
  Deliveries alias maps to Coin). `sellable_resources_in_radius` derives export
  resources from chest categories (`cat_filter<0`, `filter>0` sellable item,
  or sellable contents of generic categories).
- Logistics export: player-owned settlement appears on Logistics only with ≥1
  sellable chest-category resource and ≥1 Coin chest. Click settlement opens
  export popup (`MapSystem::settlement_resources`, `toggle_export_item`), click
  resource toggles ON/OFF, click away closes. Player-faction Courier (job 7,
  `work_courier_export`) rides a horse, loads up to 120 enabled cargo + up to
  30 food, sells via `MarketSystem::sell` (updates supply), routes via nearest
  owned settlements when >15k from ship restocking food, returns coins to Coin
  chest in native settlement. Old map delivery-order UI is hidden/unused.
  AI European camps auto-setup COIN chest + export toggles for all sellable
  resources in `ai_research_update`; their couriers run the same
  `work_courier_export`, sell into per-empire markets, return coins to their
  COIN chests (counted by `faction_coins` for AI research/army). Couriers fall
  back to foot capacity 40 if no free horse exists.
  Market capacity `1200 + 450*settlements` (softer supply/demand, thousands of
  units per meaningful price drop).
- Player controls: WASD/mouse, Shift sprint, Space jump, 1–5 world speed
  ×1..×16, mouse wheel/6–8 hotbar, E interact, C crafting, R research,
  B Build menu, M map, F1 capture, F3 stone, F4 barren, F5 Colorful Forest,
  F6 black forest, F7 nearest settlement, F9 save, F11 fullscreen, F12 frame
  dump, Esc pause, P face debug, Y creative save template.
