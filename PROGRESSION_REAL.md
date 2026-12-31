# SettleWest — Progression, the physical version (research design)

Status: **design, not implemented.** Written against the live C++ game (save v30,
`BlockProject/`), the audit in `/tmp/swarm/systems_inventory.md`, and `EndMVP.md`.
Supersedes `PROGRESSION_DESIGN.md`. No card here is a multiplier, a percentage, a
spawn, or a gate on something the player already owns. Every card adds a structure,
a recipe, an item, a job or a verb that physically exists in the 50 km world.

---

## 1. Design tenets

1. **The player already knows guns exist; he cannot MAKE them.** At start
   (`native_app.cpp:1385`, `trees.hpp:33-36`) he has axe + pickaxe, 0 coins, no
   camp; the rival camp has artisan + brewer tables, an ammo chest, 101 coins and
   two musket defenders, and its courier ships 200 AMMO per trip (`npc.cpp:807`).
   Items MUSKET 47 / DOUBLE_SHOT 48 / RIFLE 49 / BOW 50 / ARROW 51 and the whole
   `RangedSystem` exist and are wired to the player's hands (`native_app.cpp:1888-
   1910, 2419`) but **nothing in the world produces them**. So no card "unlocks
   guns": cards build the chain — laterite + charcoal → iron bar → powder mill →
   gunpowder → gunsmith's bench → musket → double-shot → rifle. Knowledge is
   assumed, production is earned. Same everywhere: he knows bread, tables, chests,
   seeds, horses, pigeons — cards give him the *works* that make them.
2. **Every card = one physical object you can walk up to and use:** a building kind
   (`workbench.cpp:3-13`), a recipe with exact inputs and outputs (like
   `npc.cpp:849-955`), a placeable block, or a new verb at an existing fixture
   (campfire, coop, hitching post, jobs post). The card face prints the recipe:
   `EARTH KILN — 20 WOOD -> 10 CHARCOAL`.
3. **Work, materials and coin are consumed in the world.** Points come from a body
   at a desk burning fuel; coin is wages drawn from a chest beside the desk and
   carried in the worker's inventory; recipes eat items that were grown, mined,
   cut or shot. Nothing appears ex nihilo, including knowledge (`BLUEPRINT`).
4. **If a number changes, an object changed it.** A plank road speeds a courier
   because it is under his hooves; a ditch grows a field in 90 s instead of 180 s
   because water is in the soil; a mill doubles bread per wheat because grain was
   ground; a cart carries 300 because it is a cart. The card is never the cause.
5. **Catch-up and rivalry are physical too.** Blueprints survive capture in the
   chests they were stored in; a rival's Double-Shot is visible in his hands and in
   your scout report; his cloth and iron bars appear in the ship's market. Same
   tree, same prices, same desk rules for AI and player.
6. **Wide tree, forked top.** 24 cards, one root, one parent per card, 6 tiers, and
   one mutually exclusive pair (Charter of the Sword / Charter of the Sail).

---

## 2. Starting point and the first 30 minutes

**True at t = 0 (audit).** Player: axe 1, pickaxe 139, 0 coins, 0 food, 0 seeds, 32
empty slots, research 1.0, health 100; no camp, no villagers, no soldiers.
Recipes: 100 wood → workbench; workbench: campfire 41, artisan table 42, brewer
table 43, chest 44, shovel 45, jobs post 53, hitching post 66, pigeon coop 83,
pickaxe 139 — all wood only (`native_app.cpp:2102-2112`). World: every camp native
except one rival European camp on the opposite shore (artisan, brewer, courier,
commander, scout, 7 farmers, 2 musket defenders, 5 primed chests, 101 coins); ship
anchored at the landing. Reachable alone: trees (2, 3, 4, 86, 91, 99-118), wild
plants (wheat/bread 40/8, tobacco 7, berries 29, mushroom 31, cactus 30, agave 32,
cotton 14 on savanna), 20 stone kinds (incl. flint 129, laterite 124), 20 clays
140-159, horses, pigeons. **Dead today:** MUSKET 47, DOUBLE_SHOT 48, RIFLE 49, BOW
50, ARROW 51 have no source; GUNPOWDER 96 only from an artisan with skill ≥ 6.4 and
a 25 % roll (`npc.cpp:855-875`); COTTON 14 has no use; campfire cannot cook; the
player has **no coin income** (ship lists only CIGAR, MEZCAL, LIQUEUR, BEER, DRIED
MUSHROOM — all NPC-made, `ship.cpp:86-88`).

**The one starter fix (not a card).** The ship's cook and galley are the player's first
customers: add **BREAD (base 1.2, was 0.6 in `MARKET`) and CHARCOAL (0.9)** to
`is_initial_market()` (`ship.cpp:86`). Both are what the first card lets him make, so
the opening economy is physical: wheat + wood → fire → bread → walk to the ship →
coins → wages. The rival camp's 101 coins stay the risky shortcut.

| min | what the player does | what he earns |
|---|---|---|
| 0-4 | chop trees (axe, ~19-27 wood a tree), C → WORKBENCH (100 wood) | first object, first recipes |
| 4-7 | workbench: SHOVEL (25), SURVEYOR'S DESK (40) → place desk on the beach | the research building exists **before** any card |
| 7-9 | E on desk → research screen; only FIRE & KILN is buyable (0 coin, 40 pts); press WORK, wood fire burns 10 wood/30 s | first completion inside 10 minutes |
| 9-13 | workbench: EARTH KILN (40 wood + 10 any stone), place, E: 20 wood → 10 CHARCOAL (30 s) | charcoal in a chest, the kiln smokes |
| 13-18 | harvest wild wheat (BREAD + WHEAT 40 + seed), till, plant; campfire: 10 WHEAT + 5 CHARCOAL → 10 BREAD | first cooked food; first crop cycle (180 s) |
| 18-24 | walk to the ship at the landing, SELL bread + spare charcoal (100 % base, `ship.cpp:133`) | first coins (~12 for 10 bread, 18 for 20 charcoal) |
| 24-30 | FLETCHING (0 coin, 60 pts): 6 wood + 5 COTTON → BOW, 2 wood + 1 FLINT → 10 ARROWS; then start SMOKEHOUSE (40/80) | first ranged weapon; wages to a hired hand |

**The research screen.** Opened only at a SURVEYOR'S DESK (E → RESEARCH, or `R`
within 140; elsewhere `R` prints `NO DESK NEARBY`). Keeps the existing pan/zoom
canvas and edges (`research_ui.cpp` `rui.cam_x/zoom`, `thick_line`); 24 cards in 6
tier columns.
- **Card face:** name, a silhouette of the structure, the recipe in one line
  (`BLOOMERY — 10 LATERITE + 5 CHARCOAL -> 2 IRON BAR`), `COIN 60 · POINTS 120`,
  the parent edge as a plank line, grey dotted edges to its children with their
  names (no branch looks like a dead end).
- **Locked cards say why in words:** `NEEDS IRONWORKING`, `NEEDS A CHEST WITH 60
  COIN WITHIN 140 OF THE DESK`, `NOBODY AT THE DESK`, `NO FUEL`.
- **Right panel = THE DESK, live:** who stands there (name, skill), fuel left, coin
  in the chest, wages/min, ETA from real bodies: `ETA 2:40 — 1 WORKS HAND (skill
  0.5) · 12 COAL · 46 COIN`. A **HUD chip** always shows the card, bar, ETA and a
  red `!` + stall reason.
- **Completion:** a toast naming the verb, not the card (`FIRE & KILN — you can
  build an EARTH KILN (40 wood + 10 stone); campfires bake bread.`), a `BLUEPRINT`
  item in the desk's chest, and the new recipe/placement line.

---

## 3. The tech tree (24 cards, 6 tiers, one parent each)

Costs are `coin / points`. **Coin** = the amount that must be in a CHEST within 140
of the desk when the card starts; it drains as desk upkeep (1 coin / 20 s) plus
wages (1 coin / 20 s into each hired NPC's own inventory). **Points** = seconds ×
sum of `max(0.25, research_skill)` of every body at the desk (existing formula,
`native_app.cpp:2436-2439`); the player adds 1.0. New item ids in brackets (§7).

### Tier 1 — Landfall
**1 · FIRE & KILN** — T1 · root · 0 coin / 40 pts
- **Physically:** **EARTH KILN** (kind 8; 40 any wood + 10 any stone). `20 any wood -> 10 CHARCOAL [161]` (30 s/batch, one per kiln; player at E or job 10 WORKS hauling wood from a chest within 140). CAMPFIRE gains `10 WHEAT 40 + 5 CHARCOAL -> 10 BREAD 8` (20 s).
- **Screen / movement:** smoking clay cone, glowing at night; charcoal to a COAL chest, bread to a food chest or pack; both sell at the ship.
- **AI:** builds its own kiln (a villager carries wood to a site, 30 s), its WORKS hand burns, villagers eat the bread, its bloomery later eats the charcoal.
- **Why:** the only zero-coin card and the trunk of everything hot — iron, brick, powder, rations, bread, your first coins.
**2 · FLETCHING** — T1 · parent 1 · 0 coin / 60 pts
- **Physically:** WORKBENCH recipes `6 any wood + 5 COTTON 14 -> 1 BOW 50` (60 s) and `2 any wood + 1 FLINT 129 (or OBSIDIAN 130) -> 10 ARROW 51` (20 s). Shot horses and pigeons now drop `MEAT [175]`.
- **Screen / movement:** bow in the hotbar, arrow count on HUD (`weapons.cpp:23-58` already implements bow 35 dmg, 0.8 s); arrows fly and stick.
- **AI:** its defenders have muskets; the AI uses FLETCHING for hunters on job 1 with bows, whose MEAT its smokehouse cures — an AI without powder still feeds a marching team.
- **Why:** the cheapest new verb in the game (the player can finally fight at range), the only source of raw meat, and the root of scouting and charts.

### Tier 2 — The first workshops
**3 · SMOKEHOUSE** — T2 · parent 1 · 40 coin / 80 pts
- **Physically:** **SMOKEHOUSE** (kind 12; 30 any wood + 10 any stone). `5 any raw food (MEAT 175, BERRIES 29, CACTUS 30, MUSHROOM 31, BANANAS 5) + 2 CHARCOAL -> 5 TRAIL RATION [165]` (40 s). A ration restores 60 hunger (food restores 35) and is the **only** item a soldier or team away from a camp chest can eat (1 per soldier per 300 s marching).
- **Screen / movement:** rack with a smoke column seen far off; rations are a chest good carried by deliverymen and teams; ship line at 1.5.
- **AI:** smokes its own meat and berries; its commanders need rations in the chest before a team may march — same rule as the player.
- **Why:** turns crop and hunt surplus into marching supply: the first card that touches the strategic layer.
**4 · IRONWORKING** — T2 · parent 1 · 60 coin / 120 pts
- **Physically:** **BLOOMERY** (kind 9; 40 any wood + 10 any stone). `10 LATERITE 124 + 5 CHARCOAL -> 2 IRON BAR [162]` (60 s). LATERITE is one of the 20 stone kinds in the stone biome (`stones.cpp`), mined with the starting pickaxe.
- **Screen / movement:** squat furnace with bellows and glow; bars stack in a chest and open a ship market line (base 4.0); every later work building costs bars.
- **AI:** needs a camp in reach of the stone biome; without laterite its iron branch never finishes and its 3rd priority shifts to brick instead.
- **Why:** turns a walk to the stone biome into the metal age; gates guns, carts, mills, piers, gunsmith benches.
**5 · BRICKWORKS** — T2 · parent 1 · 50 coin / 100 pts
- **Physically:** **BRICK KILN** (kind 10; 40 any wood + 10 any clay). `10 any CLAY 140-159 + 5 CHARCOAL -> 10 BRICK [163]` (40 s). BRICK is a placeable 1×1 block (accepted by `blocks.cpp` like stone/clay ids) and the build material for every tier-3+ structure.
- **Screen / movement:** brick kiln with a stacked chimney; brick walls you can physically raise around a camp; brick chests; ship line at 1.0.
- **AI:** its camps get brick-built halls; an AI with bricks spends coin on buildings before soldiers, so you read its intent from the skyline.
- **Why:** the building material of the empire and the answer to "stone and clay are only blocks".

### Tier 3 — Camp industry
**6 · SAW PIT** — T3 · parent 4 · 150 coin / 140 pts
- **Physically:** **SAW PIT** (kind 11; 30 any wood + 2 IRON BAR — the saw must exist as an object). `10 any wood -> 10 PLANK [164]` (20 s). PLANK is a placeable 1×1 **road tile** (`roads_` cell set) and the material of carts, looms, academy, piers.
- **Screen / movement:** trestle, saw, plank pile; plank roads are boards on the ground and every walker (player, NPC, courier, deliveryman, horse) moves 2× on them (`walk_to`, `delivery_move_to`, player movement read the road grid).
- **AI:** lays plank road from its camp to its ship anchor and its border; its courier trips visibly shorten in the ledger.
- **Why:** the first infrastructure verb: wood becomes geometry (roads) and vehicles.
**7 · POWDER WORKS** — T3 · parent 4 · 300 coin / 240 pts
- **Physically:** **POWDER MILL** (kind 13; 40 any wood + 10 IRON BAR). `10 BLACK_DUST 94 + 10 BOOM_DUST 95 + 5 CHARCOAL -> 20 GUNPOWDER 96` (60 s). Sets the faction's `gunpowder_known` without the skill-6.4 / 25 % roll and doubles the artisan's 10+10→10 because the mill grinds. Inputs are physical: BLACK_DUST from BLACK_RESIN 85 (biome 12 crop, artisan 10→10), BOOM_DUST from BOOM_BERRY 89 (biome 13 crop, artisan 10→10).
- **Screen / movement:** mill wheel turned by a horse, grey dust plume; gunpowder is a chest good and a ship line at 8.0.
- **AI:** same building and recipe; it must hold a biome-12 and a biome-13 camp (or buy dust), so its powder works reveals its conquest targets on the territory map.
- **Why:** makes the artisan discovery a building you own, and the gate to ammunition that is not the ship's charity.
**8 · WELL & DITCH** — T3 · parent 5 · 200 coin / 180 pts
- **Physically:** **WELL** (kind 14; 20 BRICK) and **DITCH tiles** (2 BRICK each, placed like blocks). A field within 4 tiles of a ditch that connects orthogonally to a well: (a) grows in **90 s instead of 180 s** (`farming.cpp:44,54` reads the water map), and (b) may be planted with any crop even where `biome_allows_crop` says no (biomes 14/15/16 currently plant nothing) — irrigated soil.
- **Screen / movement:** stone well with a bucket, blue water in ditch tiles, wet dark soil under irrigated fields.
- **AI:** digs ditches from its wells toward its fields; irrigated AI camps visibly field double the crops in the same clock.
- **Why:** a doubled growth clock with a physical cause, and the only way to farm the stone, clay and desert biomes today.
**9 · CARTOGRAPHY** — T3 · parent 2 · 90 coin / 90 pts
- **Physically:** **CHART TABLE** (kind 15; 20 any wood + 5 CHARCOAL). `1 SCOUT_REPORT 160 + 5 PLANK + 5 CHARCOAL -> 1 CHART [171]` (40 s; the report the scout job already brings home, `npc.cpp:600-713`). A CHART records one camp: name, garrison count, and the list of cards its owner knows. **Rule:** a commander may only order an attack on a camp for which a CHART is in a chest at the attacking camp (`npc.cpp:537-571`), and the territory map's tier pips per camp show only charted camps.
- **Screen / movement:** table with a stretched hide/board plan; the chart is an item that goes into a chest, a courier's pack or your hand; M gains a chart layer.
- **AI:** charts before it marches; an AI that cannot afford charts stalls, which is the honest brake on the early snowball.
- **Why:** scouting becomes a supply chain, and you get a readable picture of the rival's tech.
**10 · MUSTER HALL** — T3 · parent 5 · 300 coin / 260 pts
- **Physically:** **MUSTER HALL** (kind 17; 40 BRICK + 20 PLANK). Three changes: (1) recruitment works at **player-owned (conquered) camps**, which `faction_recruit` skips today (`npc.cpp:718-765`); (2) a recruit is **not spawned** — an existing villager walks in and is enrolled as a defender (population −1), consuming `5 COIN + 1 MUSKET 47 + 100 AMMO 52` from the hall's chests and taking the best weapon actually present (musket, later double-shot, then rifle); (3) the jobs menu (`native_app.cpp:1806-1828`) gains **COMMANDER** and **SCOUT** for that camp. Population grows only by births: a camp with a free teepee and 2 spare food stacks produces one child per 2 game-days — never a card.
- **Screen / movement:** plank hall with a musket rack; villagers walk in and come out as defenders carrying the weapon you stored.
- **AI:** its 5-coin conjured soldier (`npc.cpp:720-765`) is replaced by the same rule — it must keep muskets and ammo in the chest, so its gun tech and army size are visibly linked.
- **Why:** makes conquest worth it: your own camps can raise, arm and officer soldiers.

### Tier 4 — Works and war
**11 · CARTS & ROADS** — T4 · parent 6 · 250 coin / 220 pts
- **Physically:** **CART** (`[168]`, SAW PIT: `20 PLANK + 6 IRON BAR -> 1 CART`, 90 s), placed at a HITCHING POST (kind 5) where it appears hitched behind the horse; and job 10 lays road between two flagged posts from a plank chest. A deliveryman/courier with a cart carries **300 units per trip, not 100** (`work_delivery`/`work_rider` load limits), moving 1.3× on road and 0.7× off it.
- **Screen / movement:** wooden cart with wheels and a load box behind the horse; the logistics board shows 300 per trip.
- **AI:** its courier gets a cart as soon as it has planks; its gold per trip jumps, and it starts road-building toward the camps it wants.
- **Why:** the first vehicle — the logistics board becomes throughput, and a cart without roads is slow.
**12 · TEXTILES** — T4 · parent 6 · 260 coin / 220 pts
- **Physically:** **LOOM** (kind 16; 20 PLANK). `10 COTTON 14 -> 10 CLOTH [166]` (30 s; COTTON has no use at all today). CLOTH sells at the ship (base 3.0) and is a material: bandages for the hospital, canvas for charts, sails for the barge.
- **Screen / movement:** warp-weighted loom with hanging cloth; bolts in chests, cloth sails on barges, cloth rolls on hospital cots.
- **AI:** a cotton-biome (savanna) camp builds a loom early; cloth appears in its market list, and its hospital and barge become possible.
- **Why:** turns cotton you already find into money and into the three tier-5 buildings that need cloth.
**13 · GUNSMITHING** — T4 · parent 7 · 450 coin / 360 pts
- **Physically:** **GUNSMITH'S BENCH** (kind 13b; 40 any wood + 10 IRON BAR). `1 IRON BAR + 2 GUNPOWDER + 1 FLINT 129 -> 20 AMMO 52` (40 s) and `3 IRON BAR + 2 GUNPOWDER + 5 any wood -> 1 MUSKET 47` (90 s). The player can hold a musket he made; a camp's ammo chest is topped up by its own bench, so `npc.cpp:807` stops being the only ammo source.
- **Screen / movement:** bench with a barrel in a vice, rack of finished muskets; a musket in the hotbar with the 5 s reload and 90 dmg already implemented (`weapons.cpp:23-58`); muzzle flash in camp defenders' hands.
- **AI:** its ammo chest stops depending on the ship; a war of attrition against it becomes a war against its iron and charcoal.
- **Why:** the card the whole tree aimed at: firearms you make from laterite, charcoal and two biome crops. A bench, a barrel and a pile of dust — not "guns unlocked".
**14 · HORSE MILL** — T4 · parent 8 · 220 coin / 200 pts
- **Physically:** **HORSE MILL** (kind 18; 30 PLANK + 10 IRON BAR); needs an adult horse hitched at a HITCHING POST within 100 and visibly walks it in a circle. `10 WHEAT 40 -> 20 FLOUR [167]` (30 s), then at the campfire `20 FLOUR + 5 CHARCOAL -> 20 BREAD` — twice the bread per wheat, because the grain was ground. FLOUR sells at the ship (2.0).
- **Screen / movement:** millstone, beam, walking horse; flour sacks in a chest, double the loaves per harvest.
- **AI:** its horse-fed mill feeds a bigger camp from the same fields, freeing a farmer for other jobs.
- **Why:** the food chain's efficiency card with a physical cause, and a reason to breed and hitch horses.
**15 · ACADEMY** — T4 · parent 9 · 200 coin / 180 pts
- **Physically:** **ACADEMY** (kind 19; 40 PLANK + 20 BRICK). A villager on job 3 who studies and works at an academy raises that own person's `research_skill` by +0.05 per 30 s up to 2.0 (the `farming_skill` pattern, `npc.cpp:905`); at 2.0 one worker draws 2.0 pts/s (`max(0.25, skill)`), and one academy seats two researchers.
- **Screen / movement:** plank schoolhouse with a slate, two students at a desk; a researcher's name tag shows the rising skill and the desk ETA shortens because a better person stands there.
- **AI:** the rival sends a farmer to its academy instead of hiring; a named scholar you can kill or scatter.
- **Why:** a physical, non-spawning way to speed research: you invest in a building and a person.
**16 · PIGEON POST** — T4 · parent 9 · 120 coin / 120 pts
- **Physically:** every PIGEON COOP (kind 6) becomes a post with a message basket, and a tamed pigeon (`pigeon.cpp`) carries one `SCOUT_REPORT 160` or `MESSAGE [172]`. A scout releases the bird with its report: it flies home (a visible bird, 60 s) and the report lands in the coop's chest, so the scout need not ride back (`npc.cpp:600-713`). The player can send a MESSAGE to a distant camp: a written order a deliveryman reads (`CARRY 20 AMMO TO <camp>`).
- **Screen / movement:** pigeon rising from a scout's hand, crossing the sky, landing at the coop; the report item physically flies to a chest.
- **AI:** its scouts report by bird too, so its scouts are always out; the MESSAGE orders can be intercepted by shooting a bird down.
- **Why:** the first real use for pigeons, and a communication verb that matters as soon as teams and orders exist.
**17 · COMMAND POST** — T4 · parent 10 · 500 coin / 420 pts
- **Physically:** command wing at the MUSTER HALL (kind 23; 30 BRICK + 20 PLANK; needs a muster hall in the camp). A COMMANDER (job 8) forms a **TEAM** from defenders standing in the hall and gives one order: GARRISON 2 / ATTACK camp / SCOUT area / ESCORT courier / DEFEND. A marching team walks there, eats TRAIL RATION 165 and draws AMMO 52 from the post's chests (1 ration + 10 ammo per soldier per day), and an ATTACK order needs a CHART of the target in the post (a material requirement from CARTOGRAPHY, not a tree merge). The player can issue the same orders there.
- **Screen / movement:** table with a chart pinned to it; a column of soldiers forming up and walking out, garrison numbers dropping at the hall; team counters on the territory map.
- **AI:** its commander arithmetic (`(ours - enemy - 2) > 1.5 * enemies`, `npc.cpp:537-571`) becomes "form a team, feed it, chart the target, march"; no AI attack without rations, ammo and a chart in a chest.
- **Why:** the bridge from the FPS layer to the strategic layer: soldiers become a body of men you can see, feed and move.

### Tier 5 — The big works
**18 · PIER & BARGE** — T5 · parent 11 · 350 coin / 300 pts
- **Physically:** **PIER** (kind 22; 30 PLANK + 20 BRICK, only on the shoreline) and **BARGE** (`[169]`; built at a pier: 40 PLANK + 10 IRON BAR + 10 CLOTH sails). A pier is a real anchorage: the faction ship is re-anchored to the water tile beside it (`ship_ax/ay` move, `npc.cpp:250-256`), shortening every route; a BARGE carries **400 units per trip** between pier and ship, crewed by job 7 (courier becomes bargeman when a barge is at the pier).
- **Screen / movement:** plank jetty on piles, flat sail barge sliding between pier and ship, the ship lying at your pier instead of the old beach.
- **AI:** an AI with a pier shortens its loop and ships goods faster; the pier is a visible target on the map.
- **Why:** sea logistics become yours to build: you choose where the ship lies and how much one trip carries. Highest effort, biggest payoff.
**19 · TWO-SHOT** — T5 · parent 13 · 400 coin / 300 pts
- **Physically:** GUNSMITH'S BENCH recipe `1 MUSKET 47 + 2 IRON BAR + 2 GUNPOWDER -> 1 DOUBLE-SHOT 48` (60 s): the gunsmith rebuilds the lock, consuming the musket he made. The item and its 2-round magazine exist (`weapons.hpp` mags[1]=2, 90 dmg, 5 s reload fills two).
- **Screen / movement:** the rebuilt gun in your hands and in a soldier's (issued at the MUSTER HALL); the second shot is a second ball on the HUD and a second reload tick.
- **AI:** its enlisting soldiers take the best weapon in the chest, so a rival with TWO-SHOT fields double-shots — two flashes per reload at 650 units.
- **Why:** the upgrade path is physical and consumes the old weapon: you convert muskets, not stack a buff.
**20 · FIELD HOSPITAL** — T5 · parent 12 · 260 coin / 220 pts
- **Physically:** **HOSPITAL** (kind 21; 30 PLANK + 5 CLOTH). `5 RAW_HONEY 28 + 5 HIGHFLOWER 25 + 5 CLOTH -> 10 SALVE [170]` (40 s). Job 4 **DOCTOR** (a no-op today, `npc.cpp:1070-1155`) becomes real: a doctor walks to any NPC below full health and spends 1 SALVE to heal them over 60 s; the player can apply a salve to himself (E, +40 health).
- **Screen / movement:** cloth cots under a plank roof, a doctor with a pot; wounded defenders get up and go back to the wall; the salve chest empties during a siege.
- **AI:** its garrison heals between battles, so a second attack is a real decision.
- **Why:** makes the doctor job, honey and highflower a working medicine chain, and lets a garrison survive a campaign.
**21 · TRADE POST** — T5 · parent 11 · 350 coin / 300 pts
- **Physically:** **TRADE POST** (kind 24; 30 PLANK + 10 BRICK) at the shore beside a pier/ship or in a camp. A clerk (job 10) carries written PURCHASE ORDERS to the ship and back, so the sell-only ship (`ship.cpp`) now **sells**: `20 FLINT for 30 coin`, `1 IRON BAR for 6 coin`, `10 CLOTH for 12 coin`, `10 AMMO for 20 coin`, and — the catch-up channel — **1 BLUEPRINT of any card a rival knows for 300 coin**. Goods come off the ship in a courier's pack into the post's chest; coins go the other way. Market lines appear for every good any faction has produced.
- **Screen / movement:** plank shed with a scale and ledger; a courier carrying a crate off the ship; a price list where the ship's menu was sell-only.
- **AI:** AI factions place the same orders at the same prices, so a rich rival can buy past a missing biome (iron without a stone biome costs coin).
- **Why:** unlocks missing materials with money instead of conquest, and makes the tech race a trade race with a visible 300-coin price tag.
**22 · RIFLING** — T5 · parent 19 · 600 coin / 480 pts
- **Physically:** GUNSMITH'S BENCH recipe `1 DOUBLE-SHOT 48 + 3 IRON BAR + 4 GUNPOWDER + 5 FLINT 129 -> 1 RIFLE 49` (120 s). Item 49 exists: 3-round magazine, 80 dmg, **1 s reload** instead of 5 (`weapons.hpp` mags[2]=3).
- **Screen / movement:** long-barrelled rifle with a rifling groove on the bench; soldiers issued rifles fire every 1.2 s in field battles instead of 2.4 s.
- **AI:** its best defenders get rifles first; a scout report says `RIFLES IN THEIR RANKS`.
- **Why:** the end of the gun line: a real combat tempo change costing a double-shot + iron + powder + flint per rifle.

### Tier 6 — The Charter (pick ONE, permanently exclusive)

Both cost 700 coin / 500 pts, parent 17 (COMMAND POST). The desk draws a physical
**CHARTER `[173]`** on cloth (20 coin + 5 CLOTH + 10 CHARCOAL); the player or a
courier must **carry it to a camp and put it in that camp's chest to enact it**.
Enacting one marks the other `EXCLUDED` forever with the warning `ONE CHARTER PER
EMPIRE` before the drawing starts.
**23 · CHARTER OF THE SWORD** — T6 · parent 17 · 700 coin / 500 pts
- **Physically:** the camp where it is enacted becomes the empire's **war seat**: its muster hall enlists up to 20 defenders (not 10), and teams formed there may attack any camp within one march of a *charted* camp without a fresh chart (the commander's rule becomes `ours > 1.2 * enemies`, paid for by a real supply check: 100 ammo + 10 rations per soldier in the seat's chests before a team marches). Drilling at a 5-plank drill yard raises each defender's `axe_skill`/`shooting_skill` with use.
- **Screen / movement:** cloth charter nailed to the hall's post; bigger musters, columns marching out of one camp.
- **AI:** an AI enacting the Sword builds one war seat and pushes from it; its armies are visible columns.
- **Why:** you trade sea power for a land army you can actually project.
**24 · CHARTER OF THE SAIL** — T6 · parent 17 · 700 coin / 500 pts
- **Physically:** the camp where it is enacted (needs a PIER) becomes a **free port**: the faction ship anchors there, a barge runs between any two of your piers, an ESCORT-order team can be **embarked on a barge and moved to another pier** (troops at sea), and a foreign merchant barge visits every 2 game-days carrying 20 random goods for sale for coin (a real vessel docking at your pier).
- **Screen / movement:** a foreign barge with a different sail colour, crates carried to the trade post, your team boarding and landing on the far shore.
- **AI:** the AI enacts it, and its trade barge is the moment its goods appear in your ship's market list.
- **Why:** you trade the war seat for sea mobility, foreign trade and the only way to move an army between shores.

---

## 4. The research loop (who, what, where, what if it breaks)

**Who draws.** A body at a SURVEYOR'S DESK (kind 7; **start recipe** 40 any wood, so
the player can work before any card): the player himself (E → WORK, +1.0 pts/s,
cannot fight or sprint while drawing) or job 3 researchers once a Jobs Post (50 wood)
is placed in a camp. NPC rate = `max(0.25, research_skill)`; one active card per
faction, no queue, so choosing is a decision.

**What the desk consumes, physically.** Every 30 s of drawing it takes from a CHEST
within 140 (`chests_->find_with/take`, `chest.cpp:120-185` with a real distance):
**1 CHARCOAL**, or **10 WOOD** if no charcoal exists (a smoky fire). Every 20 s it
takes **1 COIN** as desk upkeep and **1 extra COIN per hired worker into that
worker's own inventory** (his wages; `ITEM_COIN 65` in `npc.inv`, so a dead
researcher's purse dies with him). The card's `coin` cost is what must be in the
chest to start; unspent coin stays if the project is abandoned.

**Interrupts (never silent).** No body → `NOBODY AT THE DESK`; chest empty of coin →
`NO COIN FOR WAGES`; no charcoal or wood → `NO FUEL`; researcher reassigned or dead
→ same stall line, points already drawn stay on the desk. **The desk is a world
object:** an axe hit destroys it and the half-drawn plan (20 % of points survive as
loose notes in the nearest chest, with a confirm prompt first).

**Completion.** One `BLUEPRINT [174]` appears in the desk's chest, a toast names the
verb, the recipe/placement line appears. Blueprints are physical: 30 coin at the
ship, and — the salvage rule — **when a camp is conquered the conqueror learns the
highest-tier card its owner knew that the conqueror lacks** (the drawings were in
that camp's desk) and gets one BLUEPRINT item. That is the only way to learn a card
without drawing it, and it costs a war.

**AI research, same rules.** Each faction has its own desk, chest, coins and
researcher. AI income is the courier's 100 coin per trip and ship sales
(`ship.cpp:133`), so its research is throttled by the same coin it needs for
soldiers (5 coin + a musket) and buildings. AI builds by carrying materials to a
site and building for 30 s (`npc_build_if_needed` calling the existing
`WorkbenchSystem::place`), and puts one farmer on job 10 WORKS and one on job 3.

**Verification hooks.** `BP_TRACE=1` prints `FACTION n LEARNED <CARD>`, `DESK STALLED
<reason>`, `BLUEPRINT SALVAGED <CARD>`; `--shot map` shows a charted camp's card
list; research is saved (save v30 → **31**) per faction, per card.

---

## 5. The AI empires

Same 24 cards, same prices, same desk, same materials, same interrupt rules. No
free techs, no hidden bonus. The rival starts where the player does in *knowledge*
(nothing), with what he lacks: a camp, artisan + brewer tables, an ammo chest, 101
coins, a courier, 2 musket defenders — and the courier conjuring 200 AMMO + 100 COIN
is *removed* (`npc.cpp:807`), replaced by the rival buying ammo at the ship with its
own coins and later making it at a gunsmith's bench.

Priorities (a weight per branch on the same tree; the AI takes the cheapest weighted
available card):

| Faction | Weights | What you see them do |
|---|---|---|
| Mingland (1, England, red) | guns 4, iron 3, land 1, sea 1 | kiln → bloomery → powder mill → gunsmith → two-shot → rifle; its volleys get faster |
| Cance (2, France, blue) | charts 3, war 3, academy 2, guns 1 | chart table, academy, muster hall, command post, Charter of the Sword; columns marching with rations |
| Krain (3, Spain, yellow) | land 4, brick 3, mill 2, war 1 | brickworks, wells and ditches, horse mill, smokehouse, muster hall; green irrigated fields, thick garrisons |
| Tortugal (4, Portugal, green) | sea 4, timber 3, cloth 2, trade 2 | saw pit, roads, carts, textiles, pier & barge, trade post, Charter of the Sail; barge and merchant ship on your coast |

Material reality caps them: Mingland cannot do POWDER WORKS without a biome-12 (black
resin) and a biome-13 (boom berry) camp, so its research push is also a conquest
push you can read off the territory map; Krain cannot build without clay and
laterite; Tortugal cannot sail without cloth.

**How the player sees it (physical, never a hidden number):** the scout report lists
the camp's structures and its owner's cards (`THEIR CAMP HAS: EARTH KILN, BLOOMERY,
GUNSMITH'S BENCH` / `DOUBLE-SHOTS IN THEIR RANKS`); the rival's garrison visibly
carries the weapons it made (two flashes per reload at 650 units); the ship's market
list grows with what the rival's works produce (cloth, flour, iron bars, gunpowder);
the territory map shows tier pips and a blueprint count per charted camp; `BP_TRACE`
prints `FACTION 1 LEARNED TWO-SHOT`.

**Catch-up, no cheats.** (1) Blueprint salvage on conquest (§4). (2) The 300-coin
BLUEPRINT purchase at a TRADE POST, same price for AI and player. (3) A wide empire
scatters its coin over soldiers and buildings, not one desk. (4) After the "USA"
event (>80 % of settlements, `EndMVP §6`) research keeps running.

---

## 6. Connection to the strategic layer (EndMVP)

Research is the *supply* half of the strategic layer; every EndMVP feature gets a
physical object from the tree.

- **Diplomacy:** war needs a CHART of the target; an alliance lets allied teams share
  a MUSTER HALL's ammo chest and a COMMAND POST's orders.
- **Teams:** the COMMAND POST is where a team is literally `{men standing in the
  hall}` + `{rations, ammo in the chests}` + `{a chart on the table}`; it walks the
  same plank roads a deliveryman does.
- **Logistics:** courier → cart → barge → trade post (100 → 300 → 400 units per
  trip, piers moving the ship anchor) is a ladder of physical throughput; the ledger
  shows it.
- **Empire metrics:** treasury is coins in chests; manpower is living villagers;
  income is goods that physically reached the ship; war support can read blueprints
  and charted camps.
- **Edicts:** the two Charters are the campaign's only irreversible decisions, both
  enacted by carrying cloth to a camp.
- **USA victory >80 %:** camps are taken by teams that must be fed (TRAIL RATION),
  supplied (AMMO from local powder and gunsmith works or a purchase order), charted
  and moved (roads, pier, barge). A rival cannot win by research alone; it wins by
  turning charcoal, laterite, cotton and black resin into an army that eats.

---

## 7. Implementation plan (by effort, in real files)

**New item ids** (first free is 161; `trees.hpp` beside `ITEM_SCOUT_REPORT=160`;
names in `native_app.cpp:84-110` `item_name()`, icons in `item_icons/`): 161
CHARCOAL, 162 IRON_BAR, 163 BRICK (block), 164 PLANK (block = road tile), 165
TRAIL_RATION (+60 food), 166 CLOTH, 167 FLOUR, 168 CART, 169 BARGE, 170 SALVE, 171
CHART, 172 MESSAGE, 173 CHARTER, 174 BLUEPRINT, 175 MEAT. **Ship market**
(`ship.cpp:57-70`): entries for the above + `is_initial_market()` gains BREAD (1.2)
and CHARCOAL (0.9).

**New workbench kinds** (`workbench.cpp`: enum 3-13, `wb_height()` 12, `footprint()`
14, `collect()` 143, `axe_hit()` item map 131): 7 SURVEYOR'S DESK, 8 EARTH KILN, 9
BLOOMERY, 10 BRICK KILN, 11 SAW PIT, 12 SMOKEHOUSE, 13 POWDER MILL, 14 GUNSMITH'S
BENCH, 15 CHART TABLE, 16 LOOM, 17 MUSTER HALL (+ command wing), 18 HORSE MILL, 19
ACADEMY, 21 HOSPITAL, 22 PIER, 24 TRADE POST. Box placeholders first (like the job
post / coop assets), then `BlockProject/blender/`.

**New jobs** (`npc.cpp:1070-1155` switch; `native_app.cpp:1806-1828` menu + names):
job 10 **WORKS** (walk to the nearest works building with a recipe and materials, run
batches — the artisan/brewer `produce_acc` pattern), job 4 **DOCTOR** made real, jobs
8/9 assignable to owned camps with a muster hall, job 7 label fixed (COURIER, not
"MINERS").

**Ordered build list**

1. **Research core + desk (S).** Rewrite `research.hpp/cpp` to 24 cards
   `{id,name,recipe_line,coin,points,parent,tier}` with `FactionResearch fr[5]`;
   persist (save v30→31, `native_app.cpp:1079-1095`). Kind 7 desk (40 wood), E-menu
   → research, `R` near desk, player WORK toggle, fuel+coin drain from a chest
   within 140, HUD chip with ETA and stall reasons; replace the `conquered`-filtered
   researcher count (`native_app.cpp:2436-2439`) with a per-faction desk scan.
2. **Works system (M).** `works.hpp/cpp`: `{building_kind, inputs[], outputs[],
   seconds}`; player E-menu for kinds 8-16 (copy the workbench button loop,
   `native_app.cpp:2102-2112`); `NpcSystem::work_works` for job 10. Wire cards 1, 3,
   4, 5, 6, 7, 8, 12, 14 — pure recipes plus a block type (BRICK) and a tile set
   (`roads_`, read by `walk_to`, `delivery_move_to`, player movement).
3. **Starter market (S).** `ship.cpp:86` + BREAD/CHARCOAL entries — what makes the
   first 30 minutes work.
4. **FLETCHING + MEAT (S).** Two workbench recipes; `horse.cpp`/`pigeon.cpp` drop
   MEAT when shot; `RangedSystem` already fires BOW with arrows.
5. **Irrigation (M).** `farming.cpp:44,54`: `bool watered = water_map.count(tile)`;
   growth 90 s and `biome_allows_crop` override on watered tiles; water map from
   WELL + DITCH placements (tile layer like `blocks.cpp`).
6. **Charts + commander gate (M).** CHART TABLE, CHART item; `npc.cpp:537-571` and
   `work_scout` check "is there a CHART for this target in a chest at home"; the
   scout report text gains the target's card list.
7. **Muster hall + recruitment rework (M).** `faction_recruit` (`npc.cpp:718-765`):
   drop the `list_.push_back` spawn, enrol a farmer (role 1), consume `5 COIN + best
   weapon item + 100 AMMO`, require `has_kind_near` (`workbench.cpp:60-62`) of MUSTER
   HALL; births in `settlements.cpp`.
8. **Gunsmithing / powder (M).** Powder mill and gunsmith recipes; drop the 25 % roll
   and skill-6.4 gate once the faction knows POWDER WORKS (`npc.cpp:855-875`); NPC
   weapon id instead of `bool musket` (`npc.cpp:293-296`, `combat()` reads
   `weapons.hpp`); player ammo top-up at a local ammo chest.
9. **Cart, pigeon post, hospital (M).** Cart at the hitching post + load limits in
   `work_delivery`/`work_rider`; pigeon flight entity + coop deposit; doctor + salve.
10. **Academy (S).** `research_skill` growth at an academy (`farming_skill` pattern,
    `npc.cpp:905`).
11. **Trade post buy orders (M/L).** Ship buy list; purchase-order struct + clerk
    carrying coins to the ship and goods back; BLUEPRINT sale.
12. **Pier, barge, ship re-anchor (L).** Shore placement, `ship_ax/ay` move, a
    floating barge entity between pier and ship, 400-unit load.
13. **Command post, teams, charters (L).** Depends on `EndMVP` teams: teams as a
    struct over `Npc` members, orders, ration/ammo consumption, charter enactment.
14. **Debug (S).** `BP_TRACE` lines LEARNED / STALLED / SALVAGED; `--shot map` prints
    charted camps; `BP_DUMP` lists each camp's structures and cards.

---

## 8. Why this is not filler — checklist every card passes

1. **Does it add a verb the player performs within 10 minutes?** Walk-up-and-use at a
   structure (kiln, bench, table, loom), a placement (brick, ditch, plank road, pier,
   hall), a craft (bow, musket, cart, salve, charter) or a hand action (draw at a
   desk, release a pigeon, enact a charter): `FIRE & KILN` → light a kiln in minute
   10; `GUNSMITHING` → fire a musket you cast yourself.
2. **Does it add a physical object you can point at?** 16 structure kinds, placeable
   blocks/tiles (brick, ditch, plank road), hand items (bow, musket, double-shot,
   rifle, cart, barge, chart, charter, blueprint, salve, ration), moving bodies
   (pigeon, barge, merchant ship, marching team).
3. **Does it add a chain with named inputs → outputs and a worker?** Every card's
   first bullet is a recipe line (`10 LATERITE + 5 CHARCOAL -> 2 IRON BAR`; `10
   BLACK_DUST + 10 BOOM_DUST + 5 CHARCOAL -> 20 GUNPOWDER`; `10 COTTON -> 10 CLOTH`;
   `5 RAW_HONEY + 5 HIGHFLOWER + 5 CLOTH -> 10 SALVE`); the worker is you at E or job
   10 WORKS / job 4 DOCTOR / job 7 courier / job 8 commander, walking to the object
   with the goods in hand.
4. **Does it change what NPCs do?** AI camps build the same structures, assign the
   same jobs, eat the bread and rations, draw muskets from the chest, march on charted
   targets, sail barges; your villagers graduate from wood-choppers to burners,
   smiths, weavers, doctors and officers.
5. **No "+5 %", no passive number, no spawn.** Every changed number has a visible
   physical cause: road under the hooves (2×), water in the soil (180 → 90 s), a
   millstone (1 wheat → 2 bread), a cart (100 → 300 units), a barge (400), a
   better-skilled person (0.25 → 2.0), a rifle's reload (5 → 1 s), a rebuilt lock
   (1 → 2 rounds). No card creates a person, an item, a coin or a point from nothing.
