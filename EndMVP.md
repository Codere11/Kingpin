# SettleWest — End MVP

The MVP is the vertical slice where all three layers exist and talk to each other.

## The three layers

### 1. FPS layer (mostly works)
- First-person world: 50 km island, 24 biome regions, organic coast, ocean around.
- Ground LOD, lighting/sky/sun/moon/stars, distance fog, per-biome textures.
- Blender trees (full mesh + LOD), voxel foliage, camps, crops, chests, workbenches.
- Combat: axe/bow/firearms, NPCs, animals, horses, pigeons, ship.
- Map (M): biomes, logistics, **territory** (political view).

### 2. Settlement management layer (basics work)
- Native camps: fields, beds, campfire, villagers (food + leaf crops).
- European (faction) camps: biome crops, 2x farms, artisan + brewer production chain for the biome's leaf + food, chests per category, ammo chest next to the campfire, courier camp <-> ship (ammo + gold in, manufactured goods out), 10 soldiers (recruited for 5 gold each from the faction pool).
- Player-side: zone designations, job assignment, chests, fields, building — basics already exist.

### 3. Strategic layer (the missing piece — this MVP adds it)
- **Diplomacy**: Declare War / Offer Peace / Offer Alliance / Break Alliance.
- **Team management** (HoI4-style "divisions" -> here **teams**): soldiers are grouped into teams with orders.
- **Empire feel**: a mix of HoI4 and Total War with our own flavour.
- **Logistics lives here**: faction-level routes, stockpiles, supply.
- **AI progress**: NPCs conquer, research and develop over time.
- **Win condition ("USA")**: one European empire gets > 80% of all settlements
  -> the "United States of <Empire>" is proclaimed, that empire wins — the game
  keeps running afterwards.

---

## What already exists (reusable, C++ game)

- Factions = 4 European powers (Mingland / Cance / Krain / Tortugal) + natives;
  every settlement has an owner; faction colours, faction sprite sheets,
  faction names; player belongs to one power, a rival owns a camp on the
  opposite shore.
- City naming: first European nation to scout a settlement names it (unique
  funny names per power's language style, 10x name pool), scout report item.
- Per-settlement economy: biome crops, farmers, artisan + brewer + chests,
  gold/ammo stock, gold -> soldier recruitment (max 10), courier camp <-> ship.
- Scout + commander + attack/conquest: scouts find targets, commander decides
  `(ours - enemy - 2) > 1.5 * enemy` and sends `ceil(1.5 * enemy)` soldiers;
  killing all defenders flips the settlement; captured camps get a commander +
  a scout and keep expanding (conquest chain).
- Territory map view (Voronei cells per settlement, coloured by owner).
- 10 musket soldiers per European camp exist de-facto (individual NPCs with
  `attack_target`), just not modelled as units.

## What the MVP still needs

### 1. Diplomacy (data + AI + UI) — the foundation
- State per faction pair: `NEUTRAL / WAR / ALLIED / TRUCE(timer)` + relations
  score.
- Actions: Declare War, Offer Peace, Offer Alliance, Break Alliance.
- AI acceptance: peace when losing (lost camps, war exhaustion), alliance when
  sharing an enemy + decent relations; breaking an alliance costs relations /
  prestige.
- Gate: you can only attack (player or AI) a faction you are at WAR with;
  soldiers do not march on allies; allied teams can join your attacks.

### 2. Teams (HoI4 "divisions" -> teams)
- Replace loose `attack_target` soldiers with explicit units:
  `Team { id, home, members[], strength, ammo, morale, order }`.
- Orders: **Garrison (2 stay)**, **Attack(camp)**, **Scout(area)**,
  **Escort(courier)**, **Defend**.
- Teams are the unit of the strategic map: counters near settlements on the
  territory map, drag-and-drop assignment like the logistics orders.
- Strength = men * ammo * morale; attrition when out of ammo / supply.
- AI uses the same team API: the existing commander logic becomes "form a team
  of ceil(1.5 * enemy) if (ours - enemy - 2) > 1.5 * enemy".

### 3. Empire layer (HoI4 / Total War mix, light)
- National metrics per faction: **treasury** (existing coins), **income**
  (goods to ship + taxes), **manpower**, **war support / stability** (wins,
  losses, war duration, food).
- A few decisions / edicts (Total War style): tax rate, conscription,
  trade focus — each with trade-offs.
- **Research / progress**: per-faction tech levels ticking with scholars /
  buildings in owned settlements: Gunpowder, Agronomy (+yield), Cartography
  (+scout speed), Shipbuilding (+ammo per trip) — small multipliers the
  existing systems read.

### 4. Strategic logistics (lives in the strategic layer)
- Generalise the per-camp courier into **routes**: capital/ship <-> each
  settlement, per-settlement stockpiles (ammo, gold, goods).
- Ledger panel: stocks and route status.
- Teams consume ammo from the local stockpile (already true via the ammo
  chest). War makes sea lanes matter: shipping gold/ammo to the front,
  escort teams.

### 5. Settlement management (player side)
- Per-settlement overview panel: population, jobs (artisan / brewer / farmers),
  production per day, stocks, garrison / teams, building slots (workbench,
  chest, ammo box), zone designations.
- Data already exists — mostly UI glue.

### 6. Victory — the "USA" event
- Count settlements per European faction (all owners, including the player's).
- When one crosses **> 80%**: dynamic event
  *"THE UNITED STATES OF <FACTION> IS PROCLAIMED"*.
  - player's faction -> victory banner / score screen
  - rival -> defeat banner
- Set an `usa_faction` flag (saved) so it triggers once; the simulation keeps
  running afterwards (post-victory politics, holdouts, allies).

### 7. Layer glue
- One shared world state (factions, wars, teams, treasury, tech) read by:
  - NPC AI (conquest through teams + diplomacy),
  - map (territory + teams),
  - HUD / menus (diplomacy, teams, empire panels),
  - FPS layer (wars change who is hostile on sight).

## Build order

1. **Diplomacy** state + AI + minimal panel (war / peace / alliance / break) —
   gates the existing attacks.
2. **Teams**: wrap the existing soldiers; AI commander uses teams; map
   counters; player assignment panel.
3. **Empire metrics + edicts + USA victory event** (cheap, gives the loop a
   goal).
4. **Strategic logistics**: routes / ledger.
5. **Research ticks**.

Every step keeps the game playable; steps 1 and 2 refactor what already
exists rather than rewriting it.
