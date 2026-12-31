# SettleWest — Progression Design (research, tech race, empire growth)

Status: **design, not implemented.** Written against the C++ game at save ver 30
(`BlockProject/`), the 11-card tree from `research.py` / `research.hpp`, and the
plan in `EndMVP.md`. Everything below is implementable in the current systems
(camps, jobs, chests, courier, scout, commander, coin, ammo, crops,
artisan/brewer, ship market, conquest, territory map).

Vocabulary: **player** = you the colonist (FPS body) inside the **player's faction**
(one of Mingland / Cance / Krain / Tortugal, `settlements.player_faction`).
**Empire** = a faction's whole set of camps: the player's camps are
`conquered=true`, an AI empire's are the rest with `faction==1..4`. **Card** = one
research node. **Bench** = a workbench placed in a camp. **Insight** = a one-time
−35 % point discount earned by doing a gameplay verb.

## 1. Design pillars
1. **Research is done by people you can see, in camps you can lose.** Points come
   from `job==3` researchers standing at a bench inside owned camps (and the player
   at a bench). Reassigning a job, losing a camp, or pulling the bench visibly
   stalls the bar with a reason — never a silent reset (PRACTICES §5 "Interrupts").
2. **One project per empire. Coin *or* soldiers, not both.** No queue, no parallel
   slots: one active card per empire. Its coin cost is paid from the same camp coin
   chest that pays 5-coin recruits (`faction_recruit`) — every tech is literally
   troops you did not raise. The AI pays the same price.
3. **Every card changes a number already on screen, or adds a verb.** Ammo per
   courier trip (200), scout speed, field yield, soldiers per camp (10), reload
   (5 s musket), musket damage (26), soldier health (147.5), player health (100),
   market price. No "+5 % Agronomy". One card = one sentence previewable before buying.
4. **The tech race happens in the world, not in a menu.** Scout reports carry a
   rival's tech tier and newest card; rival soldiers shoot faster, march in bigger
   teams, scout farther; a rival completion prints an event line ("CANCE ADOPTED
   TWO-SHOT"). The territory map shows tier pips per camp. AI obeys the same table,
   same costs, same points.
5. **Research is fed by the FPS loop, not bolted beside it.** Scouting, harvesting,
   mining, shooting, courier trips, gunpowder batches, raising horses and conquest
   are *insights* that cut a card's point cost, and capturing a camp lets you
   salvage one of its owner's cards. A player who never opens the research screen
   still advances it by playing.

## 2. The tech tree
11 original cards kept and reworked to the C++ systems; 3 EndMVP cards added
(Agronomy, Cartography, Shipbuilding); one exclusive top-tier **Charter**. 15 cards
+ 3 charters ≈ 18 nodes for a ~10-session campaign. Card ids are stable enums;
`coin` is paid once at start, `pts` are research points. Rate: 1 researcher =
`max(0.25, research_skill)` pts/s (existing formula, `native_app.cpp` ~2438). A day
is 900 s. Times assume 1–2 researchers at skill 1.0.

### Tier I — Landfall (500–600 coin, 100–150 pts)
- **`animals` ANIMALS** (500 coin, 100 pts, no prereq). Horse herds can be mounted
  and bred for your faction (hitch post, wheat breeding already exist); the ship
  market opens HIDE/LEATHER; unlock HIDE ARMOR. Insight: *tame or kill 3 wild horses*.
- **`agronomy` AGRONOMY** (600, 150, no prereq) [EndMVP]. Camp field harvests yield
  **+1 unit per field** (`harvest_at` / `crop_yield_bonus`); crops grown in a
  conquered camp get **+1 quality grade floor** (`crop_quality_floor`).
  Insight: *harvest 20 crops from your camps*.
- **`cartography` CARTOGRAPHY** (600, 150, no prereq) [EndMVP]. Scouts ride **×1.5
  faster** (`speed*30` → `*45`) and observe **6 s → 3 s**; the scout report gains
  **enemy tech tier + garrison count**; the territory map shows tier pips per camp.
  Insight: *deliver 2 scout reports*.

### Tier II — Foundation (1500–2500 coin, 250–300 pts)
- **`hide_armor` HIDE ARMOR** (1500, 250, req animals). Player `max_health`
  **100 → 160**; camp defenders `health` **147.5 → 185**; leather becomes an artisan
  good sold at the ship. Insight: *survive a battle while below 40 health*.
- **`ironworking` IRONWORKING** (2000, 300, req hide_armor). Workbench recipe **2
  stone/black dust → 1 IRON BAR**; iron bars are a high-value courier cargo;
  pickaxe/axe **+25 %** swing yield (`axe_hit`, `stones.cpp`). Opens GUNSMITHING,
  INDUSTRY. Insight: *mine 3 stone clumps*.
- **`shipbuilding` SHIPBUILDING** (1800, 300, req cartography) [EndMVP]. Courier
  trip carries **200 → 300 ammo** and **100 → 150 coin** (`work_rider` phase 2),
  trip **−20 %** time; soldiers top up at the ammo chest below **50** rounds
  instead of 30. The card whose effect shows up in the courier ledger.
  Insight: *complete 3 courier trips*.
- **`gunsmithing` GUNSMITHING** (2500, 300, req ironworking). Sets
  `gunpowder_known_`; workbench recipes: **50 AMMO** (2 iron bar + 1 gunpowder),
  **MUSKET** (3 iron bar + 1 gunpowder, item 47); camp ammo chests refill from
  **local** gunpowder batches instead of only the ship. Opens TWO-SHOT.
  Insight: *have an artisan finish 1 gunpowder batch*.

### Tier III — Branching (1800–2500 coin, 350–400 pts) — the real fork
- **`industry` INDUSTRY** (2500, 400, req ironworking). Workbench makes GEARS from
  iron bars; a camp holding **5 gears** in a chest runs its artisan table **2×
  faster** (`produce_acc`); unlocks a second workbench per camp. Opens TEXTILES,
  SPICE SAUCES. Insight: *place 3 workbenches*.
- **`two_shot` TWO-SHOT** (2500, 400, req gunsmithing). Player gets
  **ITEM_DOUBLE_SHOT** (2-round mag, 5 s reload fills both, dmg 90 — items 47/48/49
  already exist in `weapons.cpp`); camp soldiers' `attack_cd` **3.2 s → 2.4 s**.
  Opens RIFLE. Insight: *fire 30 shots from a musket*.
- **`textiles` TEXTILES** (2500, 400, req industry). Artisan table turns **cotton →
  TEXTILES** (3× cotton price at the ship); required for REINFORCED ARMOR.
  Insight: *harvest 40 cotton*.
- **`spice_sauce` SPICE SAUCES** (1800, 350, req industry). Artisan/brewer chain
  turns **chili + honey + mushroom → SAUCE** (4× base price); every 10 sauce shipped
  = +1 insight on any card. Insight: *brew 10 drinks*.

### Tier IV — Military (4000–5000 coin, 600–800 pts)
- **`rifle` RIFLE** (4500, 600, req two_shot). Player gets **ITEM_RIFLE** (reload
  **5 s → 1 s**, gun_cd 1 s, dmg 80, 3-round mag); camp soldiers do **26 → 40**
  damage per shot. Card warns: *armoury stops making muskets*. Opens ARMY.
  Insight: *kill 5 enemies with a musket*.
- **`reinforced_armor` REINFORCED ARMOR** (4000, 600, req textiles + ironworking).
  Player takes **40 % less** musket damage; soldiers `health` **185 → 250** (one
  extra hit); the garrison of 2 counts as **+3** in the commander's arithmetic.
  Insight: *have 2 soldiers survive a battle*.
- **`army` ARMY** (5000, 800, req rifle + reinforced_armor). Unlocks the
  **BARRACKS** at a camp: recruitment cap **10 → 14** per camp, cost **5 → 4 coin**,
  and **you can now recruit at your own camps** (`faction_recruit` today skips
  `conquered` camps). Opens the CHARTER pick. Insight: *conquer a camp*.

### Tier V — Charter (pick ONE, irreversible, 6000 coin, 900 pts, req `army`)
The other two become state `EXCLUDED` forever, with the reason "YOU CHOSE CHARTER
OF THE SAIL" (PRACTICES §1 exclusive branches).
- **`charter_sword` CHARTER OF THE SWORD** (land). Recruitment cap **14 → 20** per
  camp; your commander attacks at `(ours − enemies − 2) > 1.25 × enemies` instead
  of 1.5 ×; every captured camp keeps a **+2** garrison.
- **`charter_sail` CHARTER OF THE SAIL** (sea). Courier loads **+50 %** ammo/coin;
  ship market pays **+20 %**; courier routes between any two owned camps; rival
  ships' holds can be raided (they lose ammo/coin).
- **`charter_hearth` CHARTER OF THE HEARTH** (colony). Every owned camp gets **+1
  researcher job slot** and **+25 %** field yield; newly conquered camps arrive
  with **16 villagers and 4 soldiers**.

Every card also shows what it *opens downstream* (PRACTICES §1):
`IRONWORKING → GUNSMITHING → TWO-SHOT → RIFLE`,
`INDUSTRY → TEXTILES → REINFORCED ARMOR`, `CARTOGRAPHY → SHIPBUILDING`,
`RIFLE + REINFORCED ARMOR → ARMY → CHARTER`.

## 3. Player research loop

### Earning points
- **Researchers (job 3)** in any owned camp: `max(0.25, research_skill)` pts/s each,
  existing formula. A researcher must have claimed a **bench** in that camp (reuse
  `WorkbenchSystem::claim`, like `work_artisan`); no bench, or the bench taken by
  an artisan → "NO BENCH IN THIS CAMP". Assigning a researcher at the jobs post
  takes a body away from farmers/artisans/loggers — the camp's own output is the price.
- **The player at a bench**: within ~2.5 m of a research bench, press E →
  `+0.5 × player.research_skill` pts/s and `research_skill` slowly grows (the skill
  already exists in the save). "I'm working on it myself" becomes an FPS verb.
- **Insight (Eureka-style, one-time −35 % points)**: each card names one verb (see
  the list above). Doing it while the card is unlocked (or before) marks the card
  "INSIGHT EARNED — 35 % OFF" and clamps its cost. Progress shows on the card
  ("HARVEST 20 CROPS 11/20").
- **Salvage on conquest**: taking a camp from a European empire that knows more
  tech than you grants one salvage: pick one card that empire knows, **−50 %**
  points. One per captured camp. A second acquisition channel, and it makes
  conquest a research strategy (PRACTICES §1).

### Pacing
- With 2 researchers (skill ~1.0): Tier I 50–75 s, Tier II ≈ 3 min, Tier III ≈ 4
  min, Tier IV ≈ 6 min, Charter ≈ 8 min; at 1 researcher roughly double. **Every
  session contains 1–2 completions; the next tier lands within 2–3 sessions**
  (PRACTICES §1). A day is 900 s, so Tier II ≈ two in-game days.
- Coin pacing: Tier I 500–600 = 4–6 courier trips (100 coin each) or a few ship
  sales; Tier IV 4500 = 900 soldiers' worth of 5-coin recruits.
- **Abandon cost**: switching the active card keeps 50 % of its points ("the
  researcher's notes"); a pivot is possible, never free.

### What the player does in-between (verbs, made explicit in UI text)
1. Place a **bench** in a camp; assign the **researcher** job at the jobs post.
2. Keep the camp's **coin chest** fed (courier trip, cook, artisan, sell at the
   ship) and decide gold for research vs 5 coins for a soldier.
3. Chase the **insight verb** of the card you're on: mine, harvest, hunt horses,
   shoot, scout, conquer.
4. **Scout the rival** to read the tech race.
5. React to the world: if the rival jumps to RIFLE, switch to REINFORCED ARMOR and
   pay the 50 % abandon.

### Decisions that matter
- **Branch**: military (GUNSMITHING → TWO-SHOT → RIFLE) vs economy (INDUSTRY →
  TEXTILES/SAUCES → REINFORCED ARMOR) vs reach (CARTOGRAPHY → SHIPBUILDING +
  AGRONOMY + ANIMALS). Money can eventually buy all of them — **time and the single
  slot cannot**, and the rival is on the same clock.
- **Coin vs troops**: every coin in the research chest is a soldier not raised.
- **Which camp loses a farmer** to become a researcher.
- **Insight vs ETA**: chase the −35 % or brute-force with more researchers.
- **The CHARTER**: one of three, irreversible, defines your empire identity.

### Surfacing
- **Persistent HUD chip** (`native_app.cpp` HUD, top-right under the bars):
  `RESEARCH  TWO-SHOT  182/400  ▲3.2/s  ETA 68s` + a thin bar; when stalled:
  `PAUSED — NO BENCH IN SETTLEMENT 4` / `PAUSED — NO RESEARCHER` / `PAUSED — CAMP 4
  LOST`. The player never has to open the screen (PRACTICES §4).
- **R** opens the existing pan/zoom card screen (`research_ui.cpp`): the 15 cards +
  3 charters on the same world-space layout (rects recomputed). Each card shows:
  name; one-line effect **with before → after** ("AMMO PER TRIP 200 → 300"); coin +
  points + **ETA at current rate**; prerequisite with reason when locked; the
  insight bullet with progress; a `RIVALS KNOW: CANCE` chip per faction. A top
  strip is a **race board**: your tier vs the three rivals' known tier, rivals only
  visible once scouted (unknown = `???`).
- **Completion**: toast + event-log line naming the *new verb*, never "tech
  complete": "SHIPBUILDING: your couriers now carry 300 ammo a trip". Card flips
  green and is stamped, a short chime plays, and the changed number is visible
  within 10 s (next courier load, next reload, next harvest). `BP_TRACE=1` prints
  the same line.
- **What changed**: on load, one short list — "Since last session: you finished
  TEXTILES; Cance adopted TWO-SHOT".

### Interrupts (never silent)
If the researcher dies, is reassigned, the camp is captured, or the bench is
removed: the card **pauses**, keeps its banked points, and the chip states why.
Coin is spent at *start*, so an empty chest only blocks starting a new card ("NEED
2500 COIN — CAMP CHEST HAS 640").

## 4. AI empires' research

### How they research
- **Same rules**: same 15 cards, same coin cost, same points, same tick formula.
  AI camps staff 1 artisan, 1 brewer, 1 courier, 1 commander, 1 scout and the rest
  farmers, so the AI *converts one farmer to job 3* via `sync_jobs` once its coin
  chest holds ≥ 300 coin (and a second researcher at ≥ 3 camps). Points are
  `Σ max(0.25, research_skill)` of those NPCs (~1 pt/s each).
- **Pays from its coin chests**: the same coins that buy 5-coin soldiers, so an AI
  that is researching visibly has a thinner garrison — readable off a scout report.
- **Starts behind**: at start an AI empire owns 1 camp (the rival on the opposite
  shore) → 1 researcher → a Tier I card every ~2–3 min, Tier II every ~5–8 min. The
  other two powers have no camp: when a power completes **CARTOGRAPHY** and still
  owns < 2 camps, it founds a **landfall colony** — a sea expedition takes the
  nearest unclaimed native camp (or founds one near `bp_ship_anchor`). That is how
  the sleeping powers enter the race, and it gives CARTOGRAPHY a visible effect.
- **Personality bias** (weights in its card choice; rival tech is a language,
  PRACTICES §3): **Cance → military** (gunsmithing → two_shot → rifle → army →
  charter_sword); **Krain → industry** (ironworking → industry → textiles →
  reinforced_armor → charter_hearth); **Tortugal → sea/land** (agronomy, cartography
  → shipbuilding → animals → charter_sail); **Mingland → balanced** (agronomy →
  ironworking → gunsmithing → army, charter of its strongest neighbour). All of them
  weigh the *player's* known cards: if you have RIFLE, a military AI rushes
  REINFORCED ARMOR.

### What AI tech actually does in the field
Same effect reads as the player's: `work_rider` ammo/coin per trip (SHIPBUILDING),
`work_scout` speed/observe (CARTOGRAPHY), `harvest_at`/`crop_quality_floor`
(AGRONOMY, charter_hearth), `faction_recruit` cap 10→14 and cost 5→4 (ARMY),
soldier `attack_cd` 3.2→2.4 s (TWO-SHOT), soldier damage 26→40 (RIFLE), soldier
`health` 147.5→185→250 (HIDE/REINFORCED ARMOR), `commander_decide` need 1.5→1.25
and garrison credit +3 (charter_sword / REINFORCED ARMOR). "The enemy is stronger"
is always a specific, nameable change.

### How the player sees it (legibility)
- **Scout report** gains `TECH TIER 3 — TWO-SHOT` and `GARRISON 8` (report text,
  `ScoutReport`, `BP_TRACE`); with CARTOGRAPHY reports also give the garrison count
  and tier.
- **World event line**: any empire's completion prints "CANCE ADOPTED RIFLE — their
  soldiers reload in 1 s" (toast + log; `BP_TRACE: RESEARCH fac=2 card=rifle done`).
- **Field feel**: TWO-SHOT and RIFLE are kinetic — your health bar drops faster
  under a rival volley; bigger teams march; bigger caps mean more counters.
- **Territory map**: tech-tier pips (1–5) beside each rival camp icon; the leading
  empire's pips get a gold ring — the map *is* the race board.
- **Research screen**: race-board strip and `RIVALS KNOW` chips.

### Catch-up / anti-snowball (visible, not hidden cheats)
- **Neighbour bonus** (EU4): each card costs **−10 % points per rival empire that
  already knows it**, cap −40 %, printed on the card ("CANCE KNOWS THIS: −20 %").
- **Sprawl penalty** (Stellaris): **+5 % points per owned camp above 3**, printed
  on the card ("EMPIRE OF 6 CAMPS: +15 %"). Big empires research slower.
- **Insight** (−35 %) applies to AI and player alike; whoever plays the verb gets it.
- **Salvage** on conquest: −50 % on one known card per captured camp.
- No invisible AI bonuses; a difficulty modifier, if ever added, is printed on the
  setup screen.

### Hooks into war / teams / diplomacy (the layer built next in `EndMVP.md`)
- **Teams**: RIFLE sets per-man firepower, TWO-SHOT rate of fire, REINFORCED ARMOR
  morale loss per casualty, charter_sword the AI attack threshold (1.25×) and
  garrison; escort teams inherit SHIPBUILDING's bigger ammo loads. Team strength =
  men × ammo × morale now has a tech term.
- **Diplomacy**: a rival ahead by ≥ 1 tier is more expansionist (declares war while
  it has the edge); a rival behind sues for peace sooner and accepts alliances more
  readily. An alliance shares research — the lagging ally gets 20 % of the leader's
  points per second ("MINGLAND SHARES NOTES: +0.4/s"): a reason to ally and to
  break it. A truce can later be bought with a card.
- **USA victory**: the banner names the winner's tech tier ("CANCE UNITED THE ISLAND
  — TECH TIER 4"), so the player can say *why* it won.

## 5. Anti-boring rules
**Avoid**
- *Set-and-forget*: no queue, one active card per empire; coin, a job slot and a
  bench are all scarce. The optimum is never "start everything and leave".
- *Dead cards*: every card changes a live number or opens a downstream card (the
  two chains above). ANIMALS and SPICE SAUCES are economic doors, not dead ends.
- *Flat +5 %*: no bare percentages; multipliers only on numbers already on screen
  (ammo per trip, reload seconds, field yield, health, coins), previewed before→after.
- *Research divorced from verbs*: no separate "science" resource — points come from
  researchers you assign, a bench you place, and verbs you perform.
- *Obvious-best branch*: military wins fights fastest, economy funds the next card
  fastest, sea sees and reaches fastest. Test "would a competent player skip this?"
  — RIFLE without REINFORCED ARMOR loses to a musket volley; ARMY without
  SHIPBUILDING starves its own ammo chest. The CHARTER answers "which is best": you
  only get one.
- *Surprise obsolescence*: RIFLE and ARMY print "armoury will stop making muskets".
- *Unreadable rivals*: scout tier, event lines, map pips, race board.
- *Too many nodes*: 18 for ~10 sessions (PRACTICES §5: nodes ≈ 1.5 × sessions).
- *Silent reset*: paused cards keep points and say why.

**Make choices feel real**
- Trade-offs: coin vs soldiers (same chest); researcher vs farmer (same camp);
  research bench vs artisan table (same workbench, `WorkbenchSystem::claim`);
  insight vs ETA; one slot; one charter.
- Alternate costs: insight verbs (time in the world), salvage (conquest), alliance
  note-sharing (diplomacy), and later a card bought in a peace deal.
- Timed pressure: the AI's completion line is the clock; a rival's tier jump turns
  the next card into a response.
- Knowledge behind scouting: a rival's cards, garrison and tier appear only when a
  scout report comes home — exploring has information value.

## 6. Implementation plan (C++)
### 6.1 Data structures — `research.hpp` / `research.cpp` (rewrite)
- `struct ResearchCard { int id; const char* key; const char* name; int tier; const char* effect; int coin; float points; int req1, req2; int charter; /* -1 none, 0..2 exclusive */ float insightFrac; const char* insightVerb; }` — static table of 15 cards + 3 charters, indexed by a `CardId` enum (`RC_ANIMALS … RC_CHARTER_HEARTH`) so code reads `research.has(f, RC_RIFLE)`.
- `struct CardState { uint8_t st; float pts; uint8_t insightDone; int insightProgress; }` — `st`: 0 shadow (prereq), 1 buyable, 2 researching, 3 done, 4 excluded (other charter).
- `struct FactionResearch { int active; float pts; float rate; const char* stall; CardState card[N]; int salvage; }`, one per faction: `FactionResearch fac_[5]` (0 natives, 1..4 powers).
- `class ResearchSystem` API: `faction(int f)`, `state(f,i)`, `start(f,i)`, `coin_cost(f,i)`, `need(f,i)` (points after neighbour/sprawl/insight), `update(f,dt,researchers,skillSum)`, `add_points(f,p)`, `salvage(f,i)`, `has(f,CardId)`, `tier(f)`, `newest(f)`, `save/load`, `static const int N=18`.
### 6.2 Effect reads (where `has()` is consulted)
- `npc.cpp`: `work_rider` ammo 200→300 (+50 % sail), coin 100→150, trip time; `work_scout` speed ×1.5, observe 6→3 s, add `tech_tier`/`garrison` to `ScoutReport` (extend struct + its save block + the `SCOUT` trace); `faction_recruit` cap 10→14→20, cost 5→4, drop the `s->conquered` skip once `has(pf,RC_ARMY)`; resupply threshold 30→50; field battles `attack_cd` 3.2→2.4, damage 26→40, defender health 147.5→185→250; `commander_decide` need 1.5→1.25 + garrison credit. Add `NpcSystem::set_research(ResearchSystem*)` like `set_delivery`.
- `settlements.cpp`: `harvest_at`/`crop_yield_bonus` (+1 per field with `RC_AGRONOMY`, +25 % hearth), `crop_quality_floor` (+1 grade), set `gunpowder_known_` on `RC_GUNSMITHING`.
- `native_app.cpp`: player `max_health` (`RC_HIDE_ARMOR`), workbench recipes gated on `RC_GUNSMITHING`/`IRONWORKING`/`INDUSTRY`/`TEXTILES`/`SPICE_SAUCE`, weapon items 47/48/49 available on `RC_GUNSMITHING`/`TWO_SHOT`/`RIFLE`, damage-taken reduction (`RC_REINFORCED_ARMOR`), HUD chip, notices, bench E-interaction.
- `map.cpp`: territory view draws tier pips per camp and a gold ring for the leader; fold the tiers into `terr_sig_` so the cache invalidates on completion.
- `ship.cpp`: market unlock/price modifiers for leather, textiles, sauce (`RC_ANIMALS`, `RC_TEXTILES`, `RC_SPICE_SAUCE`, `charter_sail`).
### 6.3 Save format
- `research.save(o)`/`load(i)` right after `settlements.save(o)` in `save_game`/`load_game` (~1083–1110): per faction active card, banked points, all `CardState`, salvage count, insight counters. Derived values (tier, newest, rate, discounts) are recomputed.
- **Bump `ver` 30 → 31** in `save_game` and the three `ver<30` checks (`read_save_seed`, `save_game`, `load_game`); old slots are rejected as today. (Research is not saved at all in the current build — this fixes it.)
### 6.4 UI — `research_ui.cpp` / `research_ui.hpp`
- Recompute `research_card_rects` for 18 cards (3/4/4/3 + a merge into 3 charters; the existing `add_split`/merge edge code extends naturally); edges follow the prereq table.
- `draw_research_ui(ren,W,H,research,player_faction,ui,player_coin,researchers,skillSum,...)`: per card add coin (with discount reason), points + ETA (`(need-pts)/max(0.01f,rate)`), `RIVALS KNOW` chips, insight bullet + progress, effect before→after, state 4 "EXCLUDED — YOU CHOSE X"; top strip = race board; bottom info line = stall reason + "START (PAYS FROM CAMP COIN CHEST)" replacing FUND (pay from the selected camp's coin chest, or the player's coins at the bench).
- HUD chip lives in `native_app.cpp`'s HUD block (~2582): bar + ETA + stall reason; toasts via a new `std::vector<Notice>{text,age}` drawn top-centre with `draw5`.
### 6.5 AI loop — `npc.cpp`
- `ai_research_tick(dt)` on the existing 1 s `recruit_timer_` tick, for each `f != player_faction`: ensure researcher jobs via `sync_jobs` (1 researcher if a coin chest holds ≥ 300 coin and ≥ 1 camp; 2 at ≥ 3 camps); sum `max(0.25, research_skill)` of its job-3 NPCs → `research.update(f,...)`; when idle pick the next state-1 card by personality weights among those the coin chest can pay for and `start(f,i)` deducting `chests_->take(...,ITEM_COIN,coin)` (same mechanic as `faction_recruit`); CARTOGRAPHY landing: spawn the landfall colony at the nearest unclaimed camp. `commander_decide` traces the enemy tier.
### 6.6 Debug / trace (verifiable in the real binary)
- `BP_TRACE=1`: add `RESEARCH fac=%d start card=%s coin=%d pts=%.0f rate=%.2f`, `RESEARCH fac=%d card=%s done tier=%d`, `INSIGHT fac=%d card=%s`; add `tier=%d newest=%s` to the `SCOUT` line and the `--shot map` .txt dump.
- `BP_RESEARCH=1` still opens the screen; `BP_RESEARCH_FACTION=N` previews a rival's known set in the race board for screenshots.
### 6.7 Ordered build list
| # | effort | what | files |
|---|---|---|---|
| 1 | S | Per-faction `ResearchSystem` + 18-card table + `has()`/`tier()` + save/load + ver 31 | `research.hpp/.cpp`, `native_app.cpp` |
| 2 | S | HUD chip, stall reasons, completion toast, `RESEARCH` trace | `native_app.cpp`, `research_ui.cpp` |
| 3 | S | Pay from camp coin chest; researcher claims a bench | `native_app.cpp`, `npc.cpp` |
| 4 | S | The 4 EndMVP effects: ammo/coin per trip, scout speed+observe, yield/quality, `gunpowder_known_` | `npc.cpp`, `settlements.cpp` |
| 5 | M | Player effects: health, items 47/48/49 gating, craft recipes (ammo/musket/iron bar/gears/textiles/sauce) | `native_app.cpp`, `workbench.cpp` |
| 6 | M | Insight counters + triggers (harvest, mine, courier, gunpowder, shots, kills, capture, horses, brew) | `research.cpp`, `native_app.cpp`, `npc.cpp` |
| 7 | M | AI loop: researcher jobs, coin-paying, personality picker, CARTOGRAPHY landfall | `npc.cpp`, `research.cpp` |
| 8 | M | Race legibility: scout report tier/garrison, rival lines, race board, map pips | `npc.cpp`, `research_ui.cpp`, `map.cpp` |
| 9 | M | Neighbour bonus + sprawl penalty + salvage-on-capture | `research.cpp`, `npc.cpp` |
| 10 | L | CHARTERS: cap/cost, attack threshold, garrison, routes/raid, hearth yields/jobs, colonist counts | `npc.cpp`, `settlements.cpp`, `native_app.cpp`, `delivery.cpp` |
| 11 | L | Diplomacy/teams hooks: alliance note-sharing, tech-edge war/peace weighting, team strength reads | `npc.cpp` + the new diplomacy/team module |

Build 1–4 first: they make the loop verifiable in `BP_TRACE` and the real HUD
before the tree grows. Every step leaves the game playable (EndMVP build order).

## 7. What great looks like (the ideal 10 minutes)
You land on the east shore with your camps, a coin chest that trickles 100 coin
per courier trip, and a rival camp on the far shore. You place a workbench, open
the jobs post, and move one farmer to *researcher* — three fields lose their
keeper and the amber HUD chip appears: `RESEARCH AGRONOMY 34/150 ▲1.0/s ETA 116s`.
The card says *harvest 20 crops −35 %*; you go harvest your own fields and watch
11/20 … 20/20 tick — the bar jumps and the ETA halves. Two minutes later the card
flips green with a chime and a line naming the verb: "AGRONOMY: every field in your
camps now yields one more unit." You fill the coin chest, pay 600 for CARTOGRAPHY,
send the scout out; it rides faster, is home in half the time, and reports "CANCE —
TECH TIER 2 — TWO-SHOT. Garrison 6." Forty seconds later the log prints the line
you feared: "CANCE ADOPTED TWO-SHOT — their soldiers fire twice before reloading."

So you take the fork: IRONWORKING (which opens guns) against the cheaper SPICE
SAUCES (which pays for the next card) — and 500 coin in the research chest against
the two soldiers it would have bought — and you go back into the world because
*mining three stone clumps* knocks a third off IRONWORKING. Two sessions later your
couriers start carrying 300 ammo a trip and the ledger proves it; the first time a
rival volley bounces off reinforced hide, you are the one out-teching them — and
the gold ring on the territory map has moved to your camps.
