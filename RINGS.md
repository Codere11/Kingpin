# SettleWest — The Ten Rings

> **Discontinued (2026-12-19).** The ring world structure is gone in BOTH
> games (BlockProject and the Python SettleWest): the map is now a bounded
> 50 km × 50 km world with north-cold / south-hot climate and natural biome
> distribution (see `HANDOVER.md`, "World map"). This file is kept as the
> content inventory for the biomes and their assets/production chains.

This is the working high-level design for the ten-ring progression.

## Core rule

The ring structure is fixed. Biome layout inside each ring is randomized from the world seed, not a constant split.

Every ring is a **biome family**, not a single biome. New biomes are added methodically, several per ring, and the player decides their names and placement.

## Ring overview

| Ring | Theme | Main progression | Boss |
|---|---|---|---|
| 1 | Opening frontier | First settlements, farms, horses, basic survival | None |
| 2 | Wastes and tropics | Expansion, trade, more crops and biomes | None |
| 3 | Black Forest / Blast Forest | Blackwood, resin, explosives, first real raids | Boss 1 |
| 4 | Construction frontier | Better buildings, woods, stone, furniture, ambush/IED tactics | None |
| 5 | Industry | Coal, iron-like materials, steam, rail, human train crews | None |
| 6 | Electronics | Radio, electricity, automated trains, helicopters, electric weapons | Boss 2 |
| 7 | Nuclear wasteland | Radiation, reactors, mutated life, stronger power | None |
| 8 | First magic | Mana plants, light/easy magic, wizards, magical animals | None |
| 9 | Hard magic | Dark/Mordor-like magic, corruption, elite magical war | Boss 3 |
| 10 | Final boss world | Dedicated endgame, army staging, final encounter | End boss |

## Ring 1 — Opening Frontier

Purpose: establish the player, the first three settlements, farming, horses, survival, and basic production.

Known content:

- snow
- forest
- desert
- mixed opening climate
- three starting conquered settlements: Settlement 1, Settlement 2, Settlement 3
- basic crops, wood, stone, hunting, and trade

No boss.

## Ring 2 — Wastes and Tropics

Purpose: expansion and the first real supply networks.

Known content:

- Barren Rocks
- Tropics
- Flower Flats

This ring establishes wider logistics, more crops, and the idea that settlements specialize by biome.

No boss.

## Ring 3 — Black Forest and Blast Forest

Purpose: the first dangerous frontier and the first boss.

Biome layout is randomized inside the ring.

Known content:

- Black Forest
  - blackwood
  - blackberry
  - black resin and orange resin cuts
  - quality-graded resin
- Blast Forest
  - reddish sandy ground
  - boom berries
  - pomegranate-bearing boom trees
  - redwood
  - explosive production chain

Production:

```text
Black Resin -> Black Dust
Boom Berries -> Boom Dust
Black Dust + Boom Dust -> Gunpowder (master invention)
```

Settlement bonus:

- Explosiveness, currently visual only; later it will influence grenade blast radius.

Boss:

- Boss 1

## Ring 4 — The Construction Frontier

Purpose: make bases beautiful and turn building into a full part of the game.

This is not primarily a technology ring. It is a building, materials, profession, and ambush-pressure ring.

The enemies here grow out of the previous ring's explosives:

- IEDs
- ambush tactics
- hidden traps
- sappers and raiders
- attacks on unfinished or exposed bases

Biome count: **at least four**, with randomized layout inside the ring.

### Biome 1 — Colorful Forest (confirmed)

Purpose: **wood only**. This biome exists to provide multiple visually distinct wood types. It is not a furniture, masonry, crop, or construction biome.

Palette direction:

- blossom pink
- soft lilac and deep plum
- honey gold
- warm coral
- sage/teal
- pale sky blue

No neon colours, no muddy grey-purple replacements, and no single flat recolour of an existing tree.

Tree direction:

- several tree species with genuinely different shapes
- pink blossom trees
- purple/lilac canopy trees
- golden-leaf trees
- teal or blue-green trees
- twisted, weeping and tall variants where they fit the palette

Each species gives its **own wood type**:

- logs
- planks

Implemented wood types (20):

- Blossomwood — rose/pink
- Lilacwood — lilac/purple
- Goldenwood — honey/gold
- Tealwood — teal/blue-green
- Meadowwood — light green
- Evergreenwood — dark green
- Amberwood — dark yellow
- Sunwood — light yellow
- Skywood — light blue
- Nightwood — dark blue
- Dark Oak — dark oak brown
- Dark Redwood — dark red-brown
- Light Birch — pale birch
- Apricotwood — light orange
- Copperwood — dark orange
- Wisteriawood — light purple
- Rosewood — dark pink
- Ivorywood — cream
- Walnut — dark brown
- Coralwood — coral

All twenty use authored 64x64 plank textures with board seams, wavy grain, pores and knots. The same texture is used for the inventory icon, held wood cube and placed plank block; the colour is the wood tone, not a flat painted fill.

Map icon:

- **RGB tree**
- 16x16 pixel-art tree
- four canopy quadrants, each a different colour:
  - rose
  - lilac
  - gold
  - teal
- one shared trunk
- used on both the full map and minimap

Explicitly not part of this biome:

- wheat or tobacco farming
- furniture production
- masonry
- glass or clayworking
- a special settlement style
- biome-specific ambush rules

Ring 4's IED and ambush pressure is ring-wide, not a feature of the Colorful Forest.

### Biome 2 — Masonry (implemented)

The second Ring 4 biome is the stone/masonry biome.

- Ground is a non-mineable mottled mixture of all stone colours.
- No settlements.
- No trees.
- No plants or crops.
- Dense, randomised stone clumps rise from the ground.
- Each clump contains **14–35 stone blocks**.
- Clumps are real heaps, not flat slabs: 13-column footprints stacked 1–4 blocks high.
- The clumps are mineable with a **pickaxe**.
- The ground itself is never mineable.

Implemented stones (20):

```text
Sandstone       Limestone       Travertine      Dolomite
Quartzite       Laterite        Granite         Basalt
Slate           Shale           Flint           Obsidian
Soapstone       Serpentine      Gneiss          Tuff
Pumice          Marble          Conglomerate    Breccia
```

Each stone has a Blender-authored 64x64 stone texture used by the item icon, the clump blocks and placed building blocks.

Masonry as a profession and construction branch is unlocked through **research**, not automatically by entering the biome.

### Biome 3 — Clay (implemented)

The third Ring 4 biome is the clay biome. It follows the same resource logic as Masonry.

- Non-mineable mottled clay ground.
- No settlements.
- No trees or plants.
- Dense randomised clay clumps.
- Each clump contains **14–35 blocks**.
- Clumps are stacked **1–4 blocks high**, not flat slabs.
- Mineable with a **pickaxe**.

Implemented clays (20):

```text
Terracotta      Red Clay        Rust Clay       Ochre Clay
Peach Clay      Chocolate Clay  Umber Clay      Buff Clay
Cream Clay      Kaolin Clay     Sand Clay       Grey Clay
Slate Clay      Blue Clay       Sage Clay       Olive Clay
Lavender Clay   Rose Clay       Graphite Clay   Black Clay
```

Each clay has a Blender-authored 64x64 matte texture used by the item icon, the clump blocks and placed building blocks.

Glassworking and clayworking as professions and construction branches are unlocked through **research**, not automatically by entering the biome.

### Biome 4 — TBD

The fourth biome is not yet defined. It must be decided before Ring 4 content work begins.

A ruined/salvage biome remains a candidate because it would carry Ring 4's IED/ambush pressure and provide salvaged brick/timber, but it is **not confirmed**.

### Research and professions

These are research unlocks, separate from the Colorful Forest biome:

- furnishings/furniture
- masonry
- glassworking
- clayworking

Biome resources supply the raw materials. Research unlocks what can be made from them.

Working profession concepts:

- carpenter
- mason
- furnisher/joiner
- glassworker
- clayworker
- quarry worker

Final names and exact research-tree placement are TBD.

### Shared Ring 4 building content (research-gated)

- stairs
- slabs
- railings
- doors
- windows
- roofs
- floors
- furniture
- decorative building pieces

These are unlocked through research rather than being tied to the Colorful Forest.

Construction progression:

- better walls and foundations
- stone and brick construction
- wooden interior design
- mixed-material buildings
- furnishings unlocked through research
- glass and clay building pieces unlocked through research
- player-built bases that are visually distinct by biome

No boss.

## Ring 5 — Industry

Purpose: turn settlements into an industrial economy.

Themes:

- coal
- iron-like materials
- steel
- steam power
- rails
- trains
- factories

Core systems:

- coal deposits and coal mining
- iron-like ore and processing
- steel production
- rail tracks and stations
- cargo trains
- train crews/drivers
- industrial buildings
- coal-fired power

At this stage trains are **not automatic**. They need workers, maintenance, fuel, and rail infrastructure.

Progression:

```text
coal + iron -> steel -> rails -> stations -> freight trains
```

No boss.

## Ring 6 — Electronics

Purpose: make communication and automation change how the entire game is played.

Themes:

- electricity
- radio
- automatic dispatch
- helicopters
- electric weapons

Core systems:

- electrical grids
- power storage
- radio towers and radio coverage
- instant settlement and army communication inside coverage
- paper orders, couriers and pigeons remain necessary outside coverage
- trains become automatically managed when connected to radio/rail control
- helicopter pads
- helicopters
- electric weapons and powered defenses

Communication progression:

```text
No radio coverage:
    paper order -> courier / rider / pigeon -> recipient

Radio coverage:
    instant order dissemination
```

Trains:

```text
Ring 5: crews required
Ring 6: automatic dispatch where radio/rail control exists
```

Boss:

- Boss 2

## Ring 7 — Nuclear Wasteland

Purpose: high-risk power and environmental warfare.

Themes:

- radiation
- ruined industry
- reactors
- contamination
- mutants
- stronger electricity

Core systems:

- radiation zones
- protective gear
- reactors
- much stronger electrical output
- irradiated resources
- mutated enemies and animals
- contaminated terrain and logistics
- heavy energy equipment

This is where electricity becomes the backbone of the late-game military.

No boss.

## Ring 8 — First Magic

Purpose: introduce magic as a real system, not as electric weapons with a different colour.

Themes:

- mana-bearing plants
- light/easy magic
- wizard attacks
- magical animals
- new resources

Core systems:

- mana plant crop/resource
- magic research branch
- wizard NPC/job
- spells
- cooldowns and mana costs
- magical beasts
- magical equipment
- magic-based settlement bonuses

Magic should create different choices:

- healing and support
- shields
- crowd control
- magical farming
- magical animal handling
- wizard units with limited supply

No boss.

## Ring 9 — Hard/Dark Magic

Purpose: the hostile magical counterpart to Ring 8.

If Ring 8 is light/easy magic, Ring 9 is the Mordor-like magical war zone.

Themes:

- dark magic
- corruption
- hostile spellcasters
- elite magical armies
- anti-magic or counter-magic
- ruined magical landscapes

Core systems:

- harder magic enemies
- corruption or magical hazard
- dark magic resources
- elite magical units
- magical siege
- counter-magic equipment or research

Boss:

- Boss 3

## Ring 10 — The Final Boss World

Purpose: a dedicated endgame, not another ordinary settlement ring.

Ring 10 should be built around:

- final approach
- army and logistics staging
- final region or arena
- the final encounter
- resolution of the industrial, electrical, nuclear, and magical systems

The final boss is intentionally undecided.

It could be:

- a giant dragon
- a machine-god
- a mana reactor
- a colonial world-engine
- the thing that created the rings
- something else that emerges from the finished world

The world should be built first; the final boss should then emerge from it.

## Boss cadence

```text
Ring 3  — Boss 1
Ring 6  — Boss 2
Ring 9  — Boss 3
Ring 10 — End boss
```

Rings 4, 5, 7 and 8 advance systems, factions, biomes and technology without a major boss.

## Order and communication evolution

```text
Rings 1–5:
    paper orders
    couriers
    mounted signal riders
    pigeons

Ring 6:
    radio coverage enables instant orders
    physical orders remain outside coverage
    trains can be automatically dispatched

Later rings:
    radio can be countered, jammed, or lost
    magical communication may appear in the magic rings
```

## Research relationship

Research feeds every ring:

- construction and furniture
- rail and steam
- electricity and radio
- nuclear power
- magic
- vehicles
- weapons
- settlement defense
- army organization

Research should unlock new systems and choices, not just higher numbers.

## Post-Ring 10

After the ten fixed rings, two directions are available:

1. Add more rings and more bosses.
2. Open the **Shattered Frontier**:
   - randomized remix of existing biomes, factions, resources and boss variants
   - fixed boss lairs and major landmarks as anchors
   - escalating postgame threat

## Content checklist for every new ring

A ring is not complete until it has:

- 3–4 full biomes
- at least one rare sub-biome
- biome-specific trees and plants
- new crops and resources
- cross-ring crafting combinations
- new enemy types and behaviors
- settlement style
- ring gate
- research tier
- map integration
- save/load support
- performance checks
- boss or major landmark when applicable

## Status

Implemented:

- Rings 1–3
- Ring 4 Colorful Forest
  - wood-only biome
  - 20 distinct wood species
  - grained plank textures reused by inventory, held cubes and placed blocks
  - RGB tree map icon
- Ring 4 Masonry
  - 20 stone types with Blender textures
  - non-mineable mixed stone ground
  - 14–35 block mineable clumps
  - no trees, plants or settlements
  - pickaxe mining
- Ring 4 Clay
  - 20 clay types with matte Blender textures
  - non-mineable mixed clay ground
  - 14–35 block mineable clumps
  - 1–4 block vertical clumps
  - no trees, plants or settlements
  - pickaxe mining
- Black Forest
- Blast Forest inside Ring 3
- first three conquered settlements
- logistics and delivery
- horses and pigeons
- early gunpowder chain and Explosiveness display

Design only:

- Ring 4 remaining content: Glass research and the fourth biome
- Rings 5–10
- final boss identity
