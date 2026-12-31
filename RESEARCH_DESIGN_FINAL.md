# SettleWest — Research design (the real one)

Based on the user's specification. Categories: Farming, Artisans, Brewers, Warfare,
Health/Medicine, Endgame. Everything is physical: a card unlocks a thing you build,
make, carry or do — no generic "+5 % this / +10 % that" filler cards (the one
percentage in the design is the user's Fertilizer: fields with fertilizer give up
to +50 % yield).

## Core loop

Conquer a settlement -> designate and organise production -> fight European armies
and natives -> research -> get better at making money -> get better at warfare ->
conquer at least 80 % of the map -> found the USA of this world + Revolutionary War.

## Already researched at start (NOT cards, no research needed)

Shown in the research screen as fixed "KNOWN" chips:

- **GUNSMITHING** — firearms, ammo, musket making is known from turn one.
- **ANIMALS** — horses, riding, fur market.
- **IRONWORKING** — iron bars, iron tools.
- **DIPLOMACY** — interacting with the other European nations (war / peace / alliance).

## Branches and cards

Costs are `coin / research points` (placeholder values, tunable in one table).

### FARMING

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **BIGGER HOES** | 1 | — | 200 / 80 | New tool: a field hoe that works **4 tiles at a time** instead of 1 when the player harvests/tills. |
| **SELECTIVE BREEDING** | 1 | — | 300 / 120 | Breeding pens: keep the best animals for breeding (stamina/speed inherited); fields yield seed of a higher grade each generation. |
| **FERTILIZER** | 2 | SELECTIVE BREEDING | 500 / 200 | **COMPOST** building. Animals produce manure; an **animal handler** job (new job) shovels it into the compost; the compost turns into **FERTILIZER** items; **farmers auto-spread** fertilizer on their fields — up to **+50 % yield**. Needs animals (horses/cattle) and workers, not a button. |

### ARTISANS

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **ARTISAN TRAINING** | 1 | — | 250 / 90 | Artisan bench upgrade: artisans reach higher product grade faster (skill ceiling up, better product grade and price). |
| **CIGARETTES** | 1 | ARTISAN TRAINING | 200 / 80 | New artisan recipe: TOBACCO -> **CIGARETTES** item (fast-selling, cheap, high volume at the ship). |
| **CHEWING TOBACCO** | 1 | ARTISAN TRAINING | 200 / 80 | New artisan recipe: TOBACCO -> **CHEWING TOBACCO** item (another trade good at the ship). |
| **BRANDS** | 2 | CIGARETTES / CHEWING TOBACCO | 400 / 160 | **BRAND** stamps: your goods get a brand mark; branded goods sell at the ship for a higher price (the mark is a real item tag on the chest stack). |
| **COMPANIES** | 3 | BRANDS | 700 / 300 | **COMPANY** charter: a chartered trading company office — your goods are collected at the office and sold in bulk by a clerk (a real clerk NPC job); new trade goods and bigger market limits. |
| **INDUSTRIAL MANUFACTURE** | 4 | COMPANIES | 1000 / 420 | **MANUFACTORY** building: benches become a workshop with multiple artisan slots, batches of 10 -> 10 at a time, goods flow chest -> courier -> ship. |

### BREWERS

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **PUB** (culture-specific name) — Mingland **PUB**, Cance **BISTROT**, Krain **TASCA**, Tortugal **CERVEJARIA** | 1 | — | 300 / 100 | A drinking house: **benches** you place down, worked like a workshop. A worker who drinks there gets a **mood boost** (works better/happier for a while). |
| **ROOF** (pub upgrade) | 2 | PUB | 250 / 100 | Gives the pub a roof (building upgrade) so it works in rain/night; more seats, more workers served. |
| **INDUSTRIAL BREWING** | 3 | PUB | 700 / 300 | **BREWHOUSE**: big-batch brewing (multiple mash -> drink batches at once). |
| **YEAST STUDIES** | 3 | INDUSTRIAL BREWING | 800 / 340 | **YEAST** item: breed yeasts in the brewhouse over several generations; each generation the yeast (and the drink made from it) is better; fully bred yeast **highly increases the price** of the alcohol. |
| **MOLOTOV MANUFACTURE** | 3 | PUB | 500 / 220 | New recipe at the brewer: alcohol + cloth/rag -> **MOLOTOV** (thrown fire-bomb weapon; a new item + throw verb). |

### WARFARE

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **ARMY TRAINING** | 1 | — | 300 / 120 | Drill ground: soldiers gain experience / better combat stats after training; unlocks team-level drill. |
| **DOUBLE-SHOT** | 2 | ARMY TRAINING | 450 / 180 | Gunsmith bench makes the **DOUBLE-SHOT** musket (two shots before reloading). |
| **TEAM DESIGNATION** | 2 | ARMY TRAINING | 500 / 200 | New **Team designation screen** (a simplified HoI4 division designer): assign soldiers into teams and pick the soldier types you have unlocked. |
| **HEAVY SOLDIERS** | 3 | TEAM DESIGNATION | 500 / 200 | New soldier type **HEAVY** (armour, more health, slower). |
| **SHOTGUN** | 3 | DOUBLE-SHOT | 500 / 220 | Gunsmith recipe: **SHOTGUN** (short range, high damage spread). |
| **COMBAT MEDICS** | 3 | TEAM DESIGNATION + MEDLINE | 600 / 240 | New soldier type **MEDIC** (heals wounded soldiers in a team; see Health). |
| **SNIPER RIFLE** | 4 | SHOTGUN | 800 / 320 | Gunsmith recipe: **SNIPER** rifle (long range, slow reload). |
| **SNIPER SOLDIERS** | 4 | SNIPER RIFLE | 600 / 250 | New soldier type **SNIPER**. |
| **GRENADIER** | 4 | TEAM DESIGNATION | 650 / 260 | New soldier type **GRENADIER** (throws grenades; grenade item craft). |
| **ASSAULT RIFLE** | 5 | SNIPER RIFLE | 1200 / 480 | Gunsmith recipe: **ASSAULT RIFLE** (fast reload, best infantry gun). |

### HEALTH / MEDICINE

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **MEDICINE** | 1 | — | 300 / 120 | **MEDICINE** production: herb/plant + brewer/artisan bench -> **MEDICINE** items (heal the player and NPCs faster). |
| **COMBAT MEDICS** | 3 | MEDICINE + TEAM DESIGNATION | 600 / 240 | **MEDIC** soldier type (same as Warfare row — one card, shared). |

### ENDGAME — a nation of your own

| Card | Tier | Parent | Cost | What it physically unlocks |
|---|---|---|---|---|
| **CONSTITUTION** | 5 | COMPANIES + ARMY TRAINING + PUB | 2000 / 800 | Writes the **CONSTITUTION** document (item carried in your pack; seen in the research screen). |
| **BIRTH OF A NATION** | 5 | CONSTITUTION | 2500 / 1000 | The **national assembly**: your nation is politically ready (needs both this and the Constitution). |
| **DECLARATION OF INDEPENDENCE** | 6 | CONSTITUTION + BIRTH OF A NATION | 3000 / 1200 | **The Revolution.** Effects when completed: (1) **white-peaces** all other European empires; (2) the player **names their new nation** (prompt); (3) **half of your conquered settlements** flip to your **parent country** (your original European power) which is **permanently hostile** until you reconquer all of them back; (4) the Revolutionary War begins. Conquer at least **80 % of the map** to found the **USA of this world** and win (the game continues afterwards). |

## UI / price / point rules

- `research.py` tree stays at 11 cards only as the historical reference; this tree
  replaces it in the C++ game (research.hpp/.cpp table).
- Already-researched items (Gunsmithing, Animals, Ironworking, Diplomacy) are
  displayed as KNOWN chips at the top of the research screen (not buyable cards).
- Coin cost: paid from the chest next to the research desk (or the player's pack
  via the FUND RESEARCHER button, as in the original screen).
- Points: researchers at a research desk in a conquered settlement, one point per
  second per research skill level; the player at the desk gives 1 point/s.
- AI European empires research the SAME tree with the same costs and points
  (they get their own desks; their choice of branch depends on their nation:
  Mingland industry/guns, Cance pubs/artisans, Krain farming/heavy, Tortugal
  brewing/trade).

## Implementation notes (C++)

- `research.hpp/.cpp`: replace the 11-card table with this card list
  (name, branch, tier, cost, points, parents, effect id, unlocked flag).
- `research_ui.cpp`: draw the tree grouped by the 6 branch columns; KNOWN chips
  for the 4 starting techs; locked/shadowed/researching/done/selected states as now.
- Effect hooks: new items (CIGARETTES, CHEWING TOBACCO, BRAND, MOLOTOV, SHOTGUN,
  SNIPER, ASSAULT RIFLE, MEDICINE, YEAST, CONSTITUTION, MANURE, FERTILIZER …),
  new buildings (COMPOST, MANUFACTORY, BREWHOUSE, DRILL GROUND, ASSEMBLY),
  new jobs (ANIMAL HANDLER, CLERK, MEDIC), the Team designation screen,
  team soldier types (REGULAR, HEAVY, GRENADIER, MEDIC, SNIPER), the
  Revolutionary War event (settlement flip, white peace, nation naming) and
  the 80 % USA victory.
