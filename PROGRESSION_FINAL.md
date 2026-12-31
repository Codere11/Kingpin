# SettleWest — PROGRESSION_FINAL
**Merged from design A (THE COLONY'S WORKS) and design B (Design B). 24 cards · 6 tiers · one root · one parent each.**
Written against the live C++ game, save v30 (`BlockProject/`), `/tmp/swarm/systems_inventory.md`, `EndMVP.md`.

## 1. Tenets
1. **Physicality.** A card is a thing you place, build, hold or stand at: a structure with a build cost, a recipe
   `inputs -> outputs`, a worker (you at `E`, or a named job), a product with a use, visible in the world.
   If a number changes it is because a *thing* did it (a road tile under wheels, water in a ditch, a candle in
   the light) — never a percentage, multiplier or abstract buff printed on a card.
2. **No filler.** Each card removes a dead end that exists in the code today (unreachable seeds, orphan dishes,
   cotton with no use, coal-less fire, no iron, no boat, no coin, no bench, no night).
3. **No gunnery card, no army card.** Muskets, ammo and gunpowder recipes are turn-1 knowledge (a colonist knows
   his trade). Soldiers, recruitment, jobs 8/9, teams, war and capture already exist. No card grants them.
4. **No charter, no colonial union, no edict, no doctrine.** No document card. (Diplomacy — war / peace /
   alliance, `EndMVP.md` §1 — is a state set from your own panel, not research.)
5. **No spawns.** Nothing appears from nowhere: coin comes from goods sold into a finite purse, soldiers from a
   musket + 100 ammo + 5 coin + an existing villager, powder from dusts, bread from wheat and charcoal.
6. **One tree, both sides.** The AI empires run the same desk, the same coin, the same build costs, the same
   recipes. What they build is visible in their skyline and in a scout report.

## 2. Start of game — turn 1 (nothing here is a card)
- **Owned:** ITEM_AXE 1, ITEM_PICKAXE 139 (`native_app.cpp:1385`); 32 empty slots, 0 coin, no camp, 30 stamina.
- **Placeable at will:** WORKBENCH (100 any wood), CAMPFIRE, ARTISAN TABLE, BREWER TABLE, CHEST, SHOVEL, JOBS
  POST, HITCHING POST, PIGEON COOP (workbench menu, `native_app.cpp:2102`).
- **Known recipes, never a card** (greyed in the menu until the physical inputs exist):
  `10 BLACK_DUST 94 + 10 BOOM_DUST 95 -> 10 GUNPOWDER 96` · `1 IRON BAR + 1 FLINT 129 + 1 GUNPOWDER -> 20 AMMO 52`
  (needs a MOULD in hand or in the bench chest) · `3 IRON BAR + 2 any WOOD + 2 GUNPOWDER -> 1 MUSKET 47` (needs a
  REAMER). The knowledge is his; iron, flint, powder and the two small tools are the problem the tree solves.
- **Existing verbs:** chop, mine, harvest, eat, till (SHOVEL), plant, place blocks, mount/breed horses (3 wheat),
  breed pigeons (bread), all artisan + brewer recipes, chests, delivery routes on `M`, ship market, `M` territory
  view, scouts, commanders, capture. **Not** reachable today and fixed as base rules, not cards (§8): jobs 8/9 for
  the player, job 10 miner, the player working any station at `E`, research persisting.

## 3. The research loop (physical)
- **The desk.** `SURVEYOR'S DESK` (kind 7), base workbench recipe `40 any WOOD`. `E` within 140 opens it; `R`
  elsewhere prints `NO DESK NEARBY`. One desk works **one card at a time**, and only a card whose parent is
  finished (`NEEDS BLOOMERY`). States read in words: `NOBODY AT THE DESK` / `NO FUEL` / `NO COIN, 14 LEFT` /
  `ETA 2:40 — 1 RESEARCHER (0.5) · 12 CHARCOAL · 46 COIN`.
- **Points = hands at the desk.** The player standing there: 1.0 pt/s. A job **3 RESEARCHER** assigned at a JOBS
  POST: `max(0.25, skill)` pt/s, +0.05 skill per 60 s worked, and he must stand *at the desk* (today
  `native_app.cpp:2436` counts him anywhere). No desk, no points.
- **Fuel = charcoal.** The desk burns `1 CHARCOAL 161` per 30 s of work — so the kiln is the first card a colony
  wants, and study stops when the coal heap does.
- **Coin = real wages.** The card's coin cost must lie in a CHEST within 140 of the desk when work starts; it
  drains `1 coin / 20 s` into the desk chest and `1 coin / 20 s` into each hired researcher's pack (he eats from
  a food chest, sleeps at night like everyone). Coin is earned by selling goods into the ship's finite purse.
- **Completion yields an object.** A finished card leaves 1 `BLUEPRINT 177` in the desk chest and teaches the
  faction that structure + recipe: the recipe page appears at your workbench, the structure appears beside the
  desk and is placed with `R`. Blueprints are chest items and survive capture.
- **Knowledge travels as a copy.** One desk, one card, one faction. A *second* camp's desk may start a card
  finished elsewhere only if that desk's chest holds a BLUEPRINT of it — copied at a SCRIPTORIUM (19) or bought
  off the ship at a COMPTOIR (22). Carrying the blueprint to the desk is the verb.
- **The AI runs the same loop.** A rival camp builds a desk (a villager carries 40 wood), assigns job 3, banks
  coin from its courier's *real* sales (no minted coin, `npc.cpp:807-808`), burns charcoal from its own kiln, and
  buys one card at a time in its own order: EARTH KILN always first; BRICK KILN next; BLOOMERY only if it holds
  ground near a biome-15 clump; SEED PRESS if it holds biome 11/12/13; OVEN if its biome grows brewer crops. Its
  finished works stand in its camp; you read them in a scout report or off a ridge.

## 4. THE TREE — one card per slot
| # | Card | T | Parent | Coin | RP | One object |
|---|------|---|--------|------|----|------------|
| 1 | EARTH KILN | 1 | — root | 0 | 40 | kiln: wood -> charcoal, bread |
| 2 | QUERN | 1 | 1 | 0 | 60 | millstones: wheat -> flour |
| 3 | BRICK KILN | 2 | 1 | 50 | 100 | clay -> brick blocks |
| 4 | BLOOMERY | 2 | 1 | 60 | 130 | laterite -> iron bar |
| 5 | QUARRY SHED | 2 | 3 | 40 | 90 | job 10 MINER + FLAG on rock |
| 6 | SEED PRESS | 2 | 2 | 40 | 90 | the six missing seeds |
| 7 | OVEN & COOKHOUSE | 2 | 2 | 120 | 120 | bread, the five orphan dishes |
| 8 | SAW PIT | 3 | 4 | 150 | 140 | wood -> plank, board tiles |
| 9 | WELL & DITCH | 3 | 3 | 200 | 180 | water tiles |
| 10 | PLOUGH | 3 | 4 | 180 | 160 | a horse tills a field |
| 11 | LOOM | 3 | 8 | 160 | 170 | cotton -> cloth |
| 12 | POWDER MILL | 4 | 2 | 260 | 240 | dusts -> gunpowder by any hand |
| 13 | BORE & MOULD | 4 | 4 | 180 | 170 | the mould and the reamer |
| 14 | CART & BOARD ROAD | 4 | 8 | 250 | 220 | a cart and the road it rolls on |
| 15 | CHANDLERY | 4 | 9 | 140 | 150 | candles, lanterns, night work |
| 16 | PIGEON POST | 4 | 11 | 120 | 130 | a carried bird with a slip |
| 17 | HOSPITAL | 4 | 11 | 200 | 200 | salve, job 4 DOCTOR works |
| 18 | FOUNDRY | 5 | 4 | 400 | 340 | steel bars, steel axe and pick |
| 19 | SCRIPTORIUM | 5 | 11 | 300 | 280 | blueprint copies |
| 20 | STOREHOUSE | 5 | 14 | 200 | 190 | local supply, 256 slots |
| 21 | PIER & PUNT | 5 | 14 | 320 | 280 | a boat: cross water |
| 22 | COMPTOIR | 6 | 21 | 400 | 360 | the ship's finite manifest |
| 23 | SHIPYARD & COASTER | 6 | 21 | 550 | 460 | a sea hull you own |
| 24 | WINDMILL | 6 | 18 | 500 | 420 | wind turns quern, saw, bellows |

Parents may skip tiers (a card hangs off any earlier card); siblings can be taken in either order; the **build
cost** is the real gate (a BLOOMERY needs BRICK, a POWDER MILL needs IRON BARS, a WINDMILL needs STEEL).

## 5. The cards — build · recipe · worker · use · AI
**1 · EARTH KILN** — T1 · root · 0 coin / 40 pts
- **Build** EARTH KILN (kind 8), 40 any WOOD (wood only: the landing never stalls on geography) · **recipes** (player at `E` or job 10 MINER) `20 any WOOD -> 10 CHARCOAL 161` 30 s; ember bed `10 WHEAT 40 + 2 CHARCOAL -> 8 BREAD 8` 20 s, also a CAMPFIRE recipe from now on · **use** charcoal is the fuel of desk, brick kiln, bloomery, powder mill, foundry, chandlery, oven; bread eats for 35 hunger; opens ship lines BREAD 0.8, CHARCOAL 0.9; daubed cone, smoke plume read from a ridge, glowing throat at night · **AI** always its first card; its villagers eat the bread, its fires eat the coal.

**2 · QUERN** — T1 · parent 1 · 0 coin / 60 pts
- **Build** QUERN (kind 9), 30 any WOOD + 10 any STONE 119-138 — the first reason to walk to the stone biome, which is also where LATERITE 124 and FLINT 129 are · `10 WHEAT 40 -> 9 FLOUR 162` 20 s, player or job 10 · **use** FLOUR sells 1.0 and is the input of the OVEN (7); two millstones on a timber trestle, white dust · **AI** buys it when its camp has a wheat field and stone within reach.

**3 · BRICK KILN** — T2 · parent 1 · 50 coin / 100 pts
- **Build** BRICK KILN (kind 10), 30 any WOOD + 15 any CLAY 140-159 · `10 any CLAY + 2 CHARCOAL 161 -> 10 BRICK 163` 60 s, player or job 10 · **use** BRICK is a placeable 1x1 block (accepted by `blocks.cpp` beside the clay ids) **and** the build material of shed, bloomery, saw pit, well, chandlery, hospital, storehouse, pier, foundry, comptoir, shipyard, windmill; sells 1.0 · **AI** always second; its camps visibly turn from teepees to brick stacks.

**4 · BLOOMERY** — T2 · parent 1 · 60 coin / 130 pts
- **Build** BLOOMERY (kind 11), 30 BRICK + 10 any CLAY (the brick is the physical gate) · `10 LATERITE 124 + 4 CHARCOAL 161 -> 3 IRON BAR 164` 90 s, player or job 10 · **use** IRON BAR feeds the base ammo and musket recipes (5+ bars per soldier) and every iron-costed work: saw pit, loom, plough, cart, powder mill, gunsmith's bench, foundry, pier, shipyard, windmill; sells 4.0; LATERITE is one of 20 stone kinds and a wall block, so wall or ore is a real choice, and one clump is 14-35 blocks · squat furnace, hide bellows, orange glow · **AI** only if it holds or captures a camp near a biome-15 clump.

**5 · QUARRY SHED** — T2 · parent 3 · 40 coin / 90 pts
- **Build** QUARRY SHED (kind 12), 20 BRICK + 10 any WOOD, beside a stone or clay clump · **new job 10 MINER** (the menu's slot 7 stops pretending to be "miners"): takes a PICKAXE 139 from the camp chest, walks to a **FLAG** (2 any WOOD, placeable) planted on a clump or block, breaks its **real blocks** until the clump is gone, hauls up to 20 a trip to the flagged chest — all 20 stones, 20 clays, LATERITE, FLINT · **use** stone, clay, laterite and flint by the hundred, each a placeable block and build material; your own pickaxe becomes optional; a steel pick (18) breaks a block in one strike; timber lean-to and the hole the men leave · **AI** strips its own biome's clumps, runs out (14-35 blocks each) and must prospect outward like you.

**6 · SEED PRESS** — T2 · parent 2 · 40 coin / 90 pts
- **Build** SEED PRESS (kind 13), 20 any WOOD + 4 any STONE · player at `E` or job 0 farmer, 15 s a press: `5 HIGHFLOWER 25 -> 3 HIGHFLOWER_SEED 26` · `3 HONEYCOMB 27 + 1 RAW_HONEY 28 -> 3 HONEYFLOWER_SEED 24` · `5 BLACKBERRY 84 -> 3 BLACKBERRY_SEED 87` · `5 BLACK_RESIN 85 -> 3 BLACK_RESIN_SEED 88` · `5 BOOM_BERRY 89 -> 3 BOOM_BERRY_SEED 92` · `5 POMEGRENADE 90 -> 3 POMEGRANADE_SEED 93` · **use** the six seeds with **no reachable source today** become plantable; biomes 11, 12, 13 turn into real farmland; black resin -> artisan BLACK_DUST 94, boom berry -> BOOM_DUST 95 -> powder — the tree delivers gunpowder here, on a press, not on a gunnery card · screw press, dripping berry basket, seed heaps matching each plant · **AI** buys it when it holds a biome 11/12/13 camp, then plants those fields.

**7 · OVEN & COOKHOUSE** — T2 · parent 2 · 120 coin / 120 pts
- **Build** OVEN (kind 15), 30 any CLAY + 10 any WOOD · 30 s a batch, player at `E` or the camp's job 6 BREWER (he already lives at a fire) / job 2 ARTISAN: `5 WHEAT 40 + 1 CHARCOAL -> 5 BREAD 8` · `9 FLOUR 162 + 2 CHARCOAL -> 12 BREAD 8` · `5 BERRIES 29 + 3 FLOUR -> 5 BERRY_TART 76` · `5 BANANAS 5 + 5 FLOUR -> 5 BANANA_BREAD 74` · `5 BREAD 8 + 2 RAW_HONEY 28 -> 5 HONEY_TOAST 75` · `10 BEER 59 + 2 CHILI 16 -> 10 CHILI_BEER 67` · `10 MEZCAL 61 + 2 CHILI 16 -> 10 CHILI_MEZCAL 68` · **use** the five orphan dishes already priced in `ship.cpp` (14, 18, 6, 6, 6 coin) get a producer and open their ship lines; beer and mezcal are the base brewer table's work (job 6), so a brewer is finally worth running; it costs geography — chili (biome 7/4/3), agave (6), banana (10), honey (11); MEAT_PIE 77 stays orphan on purpose, the island has no meat animal · **AI** bakes and sells into the same finite purse: a chili biome makes a rich rival, a snow biome a poor one.

**8 · SAW PIT** — T3 · parent 4 · 150 coin / 140 pts
- **Build** SAW PIT (kind 14), 20 BRICK + 10 any WOOD + 2 IRON BAR 164 (the saw is an object) · player or job 10: `10 any WOOD (any of the 25 species) -> 10 PLANK 165` 20 s; `1 PLANK -> 1 BOARD tile`, a flat 30 x 0.24 x 30 surface on the `FarmingSystem` plot pattern (`farming.cpp:collect`) — a floor, not a 1 m step · **use** PLANKS are the build material of loom, stable, cart, gunsmith's bench, pigeon post, hospital, storehouse, pier, foundry, comptoir, shipyard, windmill, desk **and** the only surface a loaded cart rolls on; sells 1.0 · **AI** lays a board line from its camp to its quarry clump, its bloomery and its shore.

**9 · WELL & DITCH** — T3 · parent 3 · 200 coin / 180 pts
- **Build** WELL (kind 16), 20 BRICK; DITCH tiles, 2 BRICK each, laid tile by tile like blocks, one tile wide, water-filled · **rule** a field tile orthogonally touching a ditch that runs unbroken to a well carries water and its crop ripens in 90 s instead of 180 s; a ditch not connected to a well is dry and does nothing (per tile in `farming.cpp`; species rules untouched — a biome still grows only its own crops) · **use** water in the soil as a real tile, and the trough the CHANDLERY (15) needs; blue ditch tiles between dark wet field tiles, brick well head, bucket and rope · **AI** digs from its well to its wheat and tobacco fields.

**10 · PLOUGH** — T3 · parent 4 · 180 coin / 160 pts
- **Build** item `PLOUGH 176` at the workbench `12 any WOOD + 3 IRON BAR 164 -> 1 PLOUGH` 40 s · **verb** hitch a horse at a HITCHING POST (base, 50 wood) to the plough; you walking behind it, or job 0 farmer holding it, **tills a whole 5x5 field in one 6 s pass** instead of tile by tile, and turns stubble under before sowing; a plough with no hitched horse is a plough · **use** the first working use of the horse you breed with 3 wheat; a fast turn-around between harvest and the next sowing; wooden beam, iron share, a straight dark furrow, the hoe left on the fence · **AI** a farmer with a plough beside a hitched horse works its fields the same way.

**11 · LOOM** — T3 · parent 8 · 160 coin / 170 pts
- **Build** LOOM (kind 17), 20 PLANK 165 + 2 IRON BAR 164 · `10 COTTON 14 -> 10 CLOTH 166` 30 s, player or job 10 · **use** COTTON has no use at all today (wild on savanna biome 7 and savanna fields); CLOTH is the sail of punt and coaster, the bandage of the hospital, the slip of the pigeon post, the paper of the scriptorium, the ledger of the comptoir; sells 3.0; upright frame, taut warp threads, bolts on a rail · **AI** a savanna-holding rival weaves cotton and becomes the cloth seller.

**12 · POWDER MILL** — T4 · parent 2 · 260 coin / 240 pts
- **Build** POWDER MILL (kind 28), 30 BRICK + 10 IRON BAR 164 + 4 PLANK 165 (stone trough, runner wheel) · player at `E`, job 10, or job 2 ARTISAN — any hand: `10 BLACK_DUST 94 + 10 BOOM_DUST 95 + 1 CHARCOAL -> 10 GUNPOWDER 96` 60 s · **use** throughput and access, never yield — the same dusts the base workbench turns into the same powder, but a place a village runs without an artisan of skill 6.4 and a 25 % roll (`npc.cpp:858-862`); the bound is real resin and boom berry off your own fields (card 6); runner wheel grinding black cake to grain, a keg in the chest · **AI** the rival's mill runs; its cartridges are manufactured and its expansion is bounded by real resin.

**13 · BORE & MOULD** — T4 · parent 4 · 180 coin / 170 pts
- **Build** GUNSMITH'S BENCH (kind 29), 20 BRICK + 10 PLANK + 2 IRON BAR 164, and the two tools it makes: `MOULD 178` = `5 any CLAY + 1 CHARCOAL -> 1 MOULD` fired at a kiln (tool item); `REAMER 179` = `5 IRON BAR 164 + 2 PLANK 165 -> 1 REAMER` (tool item); both must be in hand or in the bench chest · **use** the recipes you have known since turn 1 become performable: `1 IRON BAR + 1 FLINT 129 + 1 GUNPOWDER -> 20 AMMO 52` (mould) and `3 IRON BAR + 2 any WOOD + 2 GUNPOWDER -> 1 MUSKET 47` (reamer; the 2 powder is the proof charge, fired and gone) — **no knowledge is sold here**, only a ball mould and a bore reamer; a ball dropped out of clay, a reamer turned a quarter-turn in a hot barrel · **AI** reams and casts; its defenders' 100 AMMO (`npc.cpp:293`) becomes a load its own camp had to make.

**14 · CART & BOARD ROAD** — T4 · parent 8 · 250 coin / 220 pts
- **Build** STABLE (kind 30), 30 PLANK + 10 BRICK; item `CART 174` at the workbench `20 PLANK 165 + 6 IRON BAR 164 -> 1 CART` 60 s · **verb** job 5 DELIVERYMAN hitches his horse to a cart at a HITCHING POST and runs his route with it: **one trip carries 300 units instead of 100** at his 520 units/s — **on board tiles only**; a loaded cart will not roll off boards, so lay boards (card 8) under the wheels or split the load; empty, a cart is dragged by hand; board lines are laid by you (R-click) or by a job 10 worker given planks and two FLAGS, and they draw the route on `M` · **use** haulage — one quarryman keeps three kilns and a bloomery fed, field chest -> storehouse -> pier 300 at a time; a stabled horse eats 1 WHEAT a batch · **AI** its courier sells in cart-loads, so its treasury grows with its roads.

**15 · CHANDLERY** — T4 · parent 9 · 140 coin / 150 pts
- **Build** CHANDLERY (kind 18), 20 any WOOD + 10 BRICK, within 4 tiles of a well or a wet ditch · player or job 10, 20 s: `10 any CLAY 140-159 + 2 CHARCOAL 161 -> 10 CANDLE 167` · `3 CANDLE 167 + 1 any CLAY -> 1 LANTERN 168` · **use** a placed CANDLE burns 120 s and lights 6 tiles at night, a LANTERN burns 600 s; a bench, table, quern, loom, kiln, foundry or desk inside that light with a lit candle beside it **keeps its worker at work through the night** (base: every NPC sleeps at clock 660-840); each candle burns down and is gone; a jobs post with a candle chest sets a night shift — the candle is the price of the shift; CANDLE sells 1.5, LANTERN 4.0 · **AI** lights its forges at night and you read its wealth by how many windows glow.

**16 · PIGEON POST** — T4 · parent 11 · 120 coin / 130 pts
- **Build** PIGEON POST (kind 19), 20 PLANK + 5 CLOTH 166, beside a PIGEON COOP (base, 75 wood); item `PIGEON 171` = a bred bird taken from the coop into your pack, one bird per slot, fed bread when it lands · **verb** carry it and release it: it flies home to its coop with a written slip — (a) a **delivery order** (the coop's deliveryman starts his route without you riding back), (b) a **scout report** (ITEM_SCOUT_REPORT 160, already produced by job 9, crosses 50 km in minutes instead of a walk), (c) a **recall** (the scout turns home) · **use** the coop stops being decoration and becomes the colony's post; breed more birds (base) for more messages; the slip is a real item that lands in the coop chest · **AI** its scouts report home the same way, its couriers run pigeon orders.

**17 · HOSPITAL** — T4 · parent 11 · 200 coin / 200 pts
- **Build** HOSPITAL (kind 20), 20 PLANK + 6 CLOTH + 5 BRICK · 60 s, player at `E` or job 4 DOCTOR (a no-op in `npc.cpp:1070-1155` today): `5 RAW_HONEY 28 + 3 HIGHFLOWER 25 + 2 CLOTH 166 -> 5 SALVE 169` · **use** SALVE is a heal item — one jar restores 40 health over 4 s (the player owns no heal item today); job 4 DOCTOR walks to a hurt villager or defender with a salve chest within 140, spends 1 SALVE and puts 40 health back, so a raided worker returns to his field instead of being a corpse, and he treats you standing in the ward; honey is a brewer's mead mash, highflower an artisan's joint; plank ward, straw pallets, a doctor kneeling · **AI** keeps a salve chest and a doctor at its fighting camps; a raided rival recovers its workforce.

**18 · FOUNDRY** — T5 · parent 4 · 400 coin / 340 pts
- **Build** FOUNDRY (kind 23), 40 BRICK + 10 IRON BAR 164, bellows worked by a horse at a hitching post or by a wind shaft (card 24) · player or job 10: `4 IRON BAR 164 + 5 CHARCOAL 161 -> 2 STEEL_BAR 170` 90 s · `3 STEEL_BAR 170 + 2 any WOOD -> 1 STEEL_AXE 172` · `3 STEEL_BAR 170 + 2 any WOOD -> 1 STEEL_PICK 173` · **use** STEEL_BAR sells 8.0 and is the windmill's shaft and the shipyard's windlass; steel tools are **items in the hand** — a steel axe fells a tree in 2 swings (3 an ironwood) instead of 3 and 6, a steel pick breaks a stone or clay block in one strike so a miner's clump falls in 14-35 strikes; brick furnace, great bellows, blue-grey bars, slag heap · **AI** its miners cut rock faster and it sells steel to the ship.

**19 · SCRIPTORIUM** — T5 · parent 11 · 300 coin / 280 pts
- **Build** SCRIPTORIUM (kind 24), 30 PLANK + 10 BRICK + 10 CLOTH 166, an ink vat of 2 CHARCOAL · 60 s, player or job 3 RESEARCHER: `1 BLUEPRINT 177 + 5 CLOTH 166 + 30 COIN -> 1 BLUEPRINT` (a copy of the same card, folded and sealed) · **use** the only way a finished card spreads to your other camps, and the only way a rival blueprint bought at the COMPTOIR (22) becomes yours: carry the copy to that camp's desk and the desk may start the card; ends five desks researching one card at once; sloping desks, a press screw, wet copies drying on a line · **AI** copies its own blueprints to its new camps and buys yours when it can afford the seal.

**20 · STOREHOUSE** — T5 · parent 14 · 200 coin / 190 pts
- **Build** STOREHOUSE (kind 21), 40 PLANK + 20 BRICK: one 256-slot chest UI that counts as a chest of every category (food, leaf, seed, wood, ingredient, finished, tools, deliveries) · **rule it carries** artisan and brewer tables today pull inputs from any chest on the whole map (`chest.cpp:120-185`, `maxdist -1`); in a camp holding a storehouse, its tables, kitchen and deliverymen draw **only** from storehouses within 140 and deposit to the nearest one; field chests feed the storehouse by cart (14) or a delivery route · **use** supply becomes local and physical; plank-and-brick hall, double doors, goods stacked in rows, a cart backing up to the door · **AI** builds it where its chests thinned out, and its tables stop stealing from across the island.

**21 · PIER & PUNT** — T5 · parent 14 · 320 coin / 280 pts
- **Build** PIER (kind 22), 30 PLANK + 20 BRICK on the shoreline (a 20 m jetty on brick piles); item `PUNT 175` built at the pier: `20 PLANK 165 + 3 CHARCOAL 161 -> 1 PUNT` 40 s · **verb** board the punt at the pier with `E` and row — the inland clamp (`bp_clamp_inland`) is lifted while seated; it carries 1 person + 60 units at 200 units/s; a deliveryman at a pier with a punt runs a **sea route** between two piers (camp <-> ship, camp <-> camp across a bay), 60 units a trip; boats sit tied at the pier, objects not a button · **use** the rival camp on the **opposite shore**, a 50 km walk around the continent today, becomes a crossing; jetty on brick piles, flat-bottomed boat, oars, a wake · **AI** reaches a ship or a coastal camp on its own punt.

**22 · COMPTOIR** — T6 · parent 21 · 400 coin / 360 pts
- **Build** COMPTOIR (kind 25), 30 PLANK + 20 BRICK, on a pier; the ship's factor lands a **MANIFEST chest** and sets up shop — crates up the gangway, a factor with a ledger, a manifest board (goods, counts, coin), the market on `M` · **rule** the ship's hold is real and finite, filled by the other two European powers (factions 3 and 4 in `factions.hpp`, unused today) and by the rival's own courier sales; you **sell** into the coin the ship actually carries, and you **buy** from the manifest with coin: FLINT 129, seed bags, IRON BAR 164, COTTON 14, CLOTH 166, and a rival **BLUEPRINT** (price = its tier x 150 coin); buy 120, sell 60; when hold and purse are both empty the ship sails for 10 minutes and returns with a manifest printed from what the other powers produced · **use** it ends conjured coin and is the one way to buy what your island lacks · **AI** writes orders too — no laterite, but the hold has bars, so it pays; it buys your blueprint with its own coin.

**23 · SHIPYARD & COASTER** — T6 · parent 21 · 550 coin / 460 pts
- **Build** SHIPYARD (kind 26), 60 PLANK + 20 BRICK + 10 IRON BAR 164, a slipway and a windlass of 2 STEEL_BAR 170; then item `COASTER 180` on the slip (300 s, a deliveryman must work it): `60 PLANK + 20 CLOTH 166 + 5 IRON BAR + 5 CHARCOAL 161` (the pitch) · **verb** a second hull, **yours**: 500 units of hold, 400 units/s, sailed by a deliveryman on a sea route between any two of your piers (planned on the `M` logistics board like a land route); it carries goods, a cart, horses, and a **team of up to 10 soldiers** with their ammo and rations — the team marches to a pier, boards, lands at another pier and marches on (`EndMVP.md` §2 teams at sea) · **use** your goods, your troops and your coin on your own keel; the foreign ship stays foreign · **AI** the same slipway with the same cloth sails; its team lands on your shore instead of walking 40 km round a bay.

**24 · WINDMILL** — T6 · parent 18 · 500 coin / 420 pts
- **Build** WINDMILL (kind 27), 50 BRICK + 20 PLANK + 10 IRON BAR 164 + 10 CLOTH 166 (the four sails), on a rise you choose; a world wind (a constant force, no weather system needed) turns the sails and the iron shaft · **verb** any QUERN, SAW PIT or FOUNDRY bellows **within 6 tiles, belted to the shaft**, runs with no worker and no sleep: quern `10 WHEAT -> 9 FLOUR`, saw `10 WOOD -> 10 PLANK`, one batch per 10 s, all night (everyone else sleeps 660-840); the tower's own millstones do the same; wind is free, a foundry behind it still eats charcoal · **use** a colony that feeds and builds itself while its people sleep; brick tower, four cloth sails read over the treetops from 2 km · **AI** the same tower on its own rise — you see the sails before you see the camp.

## 6. Why no card is filler (the new verb or object, one line each)
1 EARTH KILN — fire becomes a resource; charcoal is ink, fuel and bread. 2 QUERN — wheat becomes flour. 3 BRICK KILN —
a brick block and the build material of nine works. 4 BLOOMERY — the first metal on the island. 5 QUARRY SHED — a
worker who mines, and terrain that runs out. 6 SEED PRESS — seed from fruit; three biomes become farmland. 7 OVEN —
bread and the five producer-less dishes; the colony's coin. 8 SAW PIT — a floor you can walk on and the plank every
work costs. 9 WELL & DITCH — water as a laid tile; the 180 s field clock answered by a ditch. 10 PLOUGH — the horse
gets a job; a whole field in one pass. 11 LOOM — cotton's first use and the cloth sails, bandages, slips and paper all
need. 12 POWDER MILL — powder any hand can make, in bulk. 13 BORE & MOULD — the mould and the reamer the turn-1
recipes lack; the musket exists. 14 CART & ROAD — 300 units a trip, and the road it rolls on. 15 CHANDLERY — the only
way to work through the night, and the candle is its fuel. 16 PIGEON POST — a bird you carry that carries orders and
reports home. 17 HOSPITAL — a heal item and the doctor's missing behaviour. 18 FOUNDRY — steel and two real steel
tools. 19 SCRIPTORIUM — knowledge as a copied object; one card per faction. 20 STOREHOUSE — camp supply becomes local
and physical. 21 PIER & PUNT — the inland clamp lifts; the opposite shore is a crossing. 22 COMPTOIR — a finite hold
and purse; the missing verb is *buying*. 23 SHIPYARD & COASTER — a hull you own that carries goods and a team.
24 WINDMILL — the first machine that works while the colony sleeps. Every one is a noun you can point at.

## 7. New ids required from the code
**Items** (all with a producer; ids above 160 are free): CHARCOAL 161 (kiln -> desk fuel, brick, bloomery, powder mill,
foundry, oven, punt, coaster) · FLOUR 162 (quern -> oven, bread, ship 1.0) · BRICK 163 (brick kiln -> block + 13
build costs) · IRON_BAR 164 (bloomery -> ammo, musket, tools, 7 build costs, ship 4.0) · PLANK 165 (saw pit -> boards,
cart, 8 build costs, ship 1.0) · CLOTH 166 (loom -> sail, salve, pigeon slip, blueprint copy, ledger) · CANDLE 167
(chandlery -> 120 s light, lantern input) · LANTERN 168 (600 s light) · SALVE 169 (hospital -> player heal, doctor) ·
STEEL_BAR 170 (foundry -> tools, windmill shaft, shipyard windlass) · PIGEON 171 (coop -> one carried message) ·
STEEL_AXE 172 · STEEL_PICK 173 (foundry -> hand tools) · CART 174 (bench -> job 5, 300 units) · PUNT 175 (pier -> sea
route, 60 units) · PLOUGH 176 (bench -> farmer + hitched horse) · BLUEPRINT 177 (desk completion -> copy, price) ·
MOULD 178 (kiln -> AMMO 52 recipe) · REAMER 179 (bench -> MUSKET 47 recipe) · COASTER 180 (shipyard -> player hull, a
team aboard).
**Existing items the tree finally feeds:** COTTON 14, FLINT 129, LATERITE 124, BLACK_DUST 94, BOOM_DUST 95, GUNPOWDER
96, AMMO 52, MUSKET 47, RAW_HONEY 28, HIGHFLOWER 25, seeds 24/26/87/88/92/93, orphan dishes 67/68/74/75/76, COIN 65,
SCOUT_REPORT 160, PICKAXE 139, plus the food / leaf / stone / clay ids the recipes already name.
**Structure kinds:** SURVEYOR'S DESK 7 (base recipe), EARTH_KILN 8, QUERN 9, BRICK_KILN 10, BLOOMERY 11, QUARRY_SHED
12, SEED_PRESS 13, SAW_PIT 14, OVEN 15, WELL 16, LOOM 17, CHANDLERY 18, PIGEON_POST 19, HOSPITAL 20, STOREHOUSE 21,
PIER 22, FOUNDRY 23, SCRIPTORIUM 24, COMPTOIR 25, SHIPYARD 26, WINDMILL 27, POWDER_MILL 28, GUNSMITH_BENCH 29,
STABLE 30. **New placeable tiles:** DITCH, BOARD TILE, FLAG (2 wood). **New job: 10 MINER** (quarry + every fire
work); job 4 DOCTOR and job 3 RESEARCHER finally get behaviour. **New ship lines:** CHARCOAL 0.9, BREAD 0.8, FLOUR
1.0, BRICK 1.0, PLANK 1.0, IRON_BAR 4.0, CLOTH 3.0, CANDLE 1.5, LANTERN 4.0, STEEL_BAR 8.0.

## 8. Base rule fixes the tree leans on (not cards)
1. **Wheat harvest yields WHEAT 40 + seed only** — bread comes off a fire (`native_app.cpp:1461`).
2. **Coin is earned, never minted**: `ship.sell_all` pays out of a finite purse; the AI courier sells its goods the same way; delete the 100 coin / 200 ammo mint (`npc.cpp:807-808`).
3. **Recruitment is a kit, not a conjure**: a villager walks to the camp chest, takes 1 MUSKET + 100 AMMO + 5 COIN and is enrolled; delete the new-man spawn (`npc.cpp:720-765`) for player and AI. Soldiers, jobs 8/9, teams, war and capture stay base mechanics, assignable at any owned JOBS POST from turn 1.
4. **The menu's job 7 stops pretending to be "miners"**; job 10 MINER exists (`native_app.cpp:1819`).
5. **The player works any structure at `E`** — one recipe table read by the player and by the NPCs (`workbench.cpp:74`).
6. **Chest reach is a radius** (`chest.cpp:120-185`, `maxdist -1`) — no map-wide telepathy.
7. **Research is saved** (`native_app.cpp:1079-1095` misses it today) and the desk + a body at it is the only source of points.
8. **Powder has no skill lottery**: the workbench recipe is turn-1 knowledge; the mill (12) is throughput, not permission.
9. **Save version bumps** (v30 -> v31) for desk state, finished cards, blueprints and the new kinds.

## 9. Ordered implementation (small steps, each playable)
1. **S** `research.cpp` + `native_app.cpp:1079`: save/load card state and finished set (v31); desk machine — one card, parent gate, coin in nearest chest, charcoal burn, words on the panel.
2. **S** `workbench.cpp` + `native_app.cpp:2102`: SURVEYOR'S DESK as base recipe 7; the shared recipe table (player at `E` + NPC) so one table drives both sides; `native_app.cpp:1819` job 10 MINER, jobs 8/9 assignable.
3. **S** `native_app.cpp:1461`, `npc.cpp:807-808`, `npc.cpp:858-862`, `ship.cpp`: wheat drops no bread; delete the coin/ammo mint and the 25 % powder roll; `ship.purse` field drained by `sell_all`.
4. **M** `chest.cpp` `maxdist` real radius; `workbench.cpp` kinds 8-15 with footprints and sprites (kiln, quern, brick kiln, bloomery, quarry shed, seed press, oven, saw pit) + DITCH / BOARD / FLAG tiles; `stones.cpp` FLAG-driven MINER breaking real blocks.
5. **M** recipe + item pass: 161-170, charcoal, bread, flour, brick, iron, plank, board, the six seeds, the five dishes, candle/lantern; new lines in `ship.cpp:90-127`.
6. **M** `npc.cpp:1070-1155`: job 10 worker (quarry + fire work), job 4 DOCTOR with SALVE, job 3 RESEARCHER must stand at the desk, AI desk purchase order; `pigeon.cpp` PIGEON item and carry-release.
7. **M** `farming.cpp`: DITCH connectivity and the 90 s ripeness tile; horse-drawn PLOUGH pass; LOOM, POWDER MILL, GUNSMITH'S BENCH with the MOULD / REAMER check in the musket and ammo recipes.
8. **M** `delivery.cpp`: job 5 carted route on board tiles only; CHANDLERY lights + the night-shift rule (`npc.cpp:1081`); HOSPITAL salve.
9. **L** FOUNDRY + steel tools in `trees.cpp:610` / `stones.cpp`; SCRIPTORIUM blueprint copy; STOREHOUSE local supply.
10. **L** PIER + PUNT: `bp_clamp_inland` lifted while seated, sea routes in `delivery.cpp` / `map.cpp:472`; COMPTOIR finite manifest and buy UI (`native_app.cpp:1690`) with factions 3/4 as counterparties (`factions.hpp`).
11. **L** SHIPYARD + COASTER (a movable hull, a team aboard); WINDMILL belted works running unattended.
Verify each step in the real binary: `./blockproject_native --seed 7` on `DISPLAY=:0`, `BP_TRACE=1`, F12 frame dumps, and an AI rival that reaches the same card from its own coin.

## 10. Deliberately absent
Gunsmithing as knowledge (turn 1), any army / armoury / field-HQ card (soldiers and teams are base rules, §8.3), any
percentage or multiplier, charters, unions, edicts, doctrines, any spawn, the 100-coin / 200-ammo mint, the skill-6.4
powder lottery, diplomacy as research (it is a panel, `EndMVP.md` §1), and MEAT_PIE 77 — the island has no meat animal.
