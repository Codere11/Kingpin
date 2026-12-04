# SettleWest crop / biome bonus system

Implementation reference for the native C++ game. This is the checklist for
matching the Python crop, biome, local-style, quality and market rules.

Python source of truth:

- `crop.py`
- `biomes.py`
- `cropgenetics.py`
- `localstyles.py`
- `economy.py`
- `skills.py`
- `quality.py`
- `mind.py`
- `market.py`

## Scope

Implement everything below **except weather/heat resistance**:

- **DO NOT implement drought resistance**
- **DO NOT implement rain resistance**
- **DO NOT implement heat resistance**

Those targets/effects must not appear in native strains, produce, tools or
consumption. All other bonuses remain.

Do not silently replace the excluded effects with unrelated bonuses.

---

# 1. Core crop rules

## 1.1 Crop growth

Every crop uses the same growth time, modified only by farming skill:

- Skill 0: `180 seconds`
- Skill 8: `60 seconds`
- Linear interpolation between them

```text
grow_seconds = 180 + (60 - 180) * (clamp(skill, 0, 8) / 8)
```

Crop stages: `0 = seedling`, `1–2 = growing`, `3 = ripe`.

## 1.2 Harvest amount

Base harvest per crop is listed in §6.

Farmer hand scaling:

```text
yield_scale = 1 + 2 * (clamp(farming, 0, 8) / 8)
```

- Farming 0: `1×`
- Farming 8: `3×`

Apply after base crop yield and barren reduction.

## 1.3 Leaf grade from hand skill

Raw leaf quality comes from the harvester's farming skill:

```text
base = min(8, int(farming))
grade = base + random choice(-1, 0, 0, 0, +1)
grade = clamp(grade, 0, 8)
```

Raw leaf is normally capped at **A / grade 5** before local-strain quality
targets are applied.

---

# 2. Biome crop table

A settlement has a food crop slot and a leaf crop slot.

| Region | Food crop | Leaf crop | Additional legal crops |
|---|---|---|---|
| Snow | Berries | Red mushroom | — |
| Desert | Cactus | Agave | — |
| Ordinary / temperate / forest | Wheat | Tobacco (`plant`) | — |
| Savanna | Wheat | Tobacco (`plant`) | Cotton, chili |
| Woodland | Wheat | Tobacco (`plant`) | Chili |
| Barren ring | Hardberry | Pipeleaf | — |
| Tropics ring | Banana | Cocoa | — |
| Flower Flats | Honeyflower | Highflower | — |
| Black Forest | Ordinary fallback | Ordinary fallback | — |

## 2.1 Planting restrictions

- Snow cannot plant cactus or agave.
- Desert cannot plant berries or mushrooms.
- Cotton is legal only in **savanna**.
- Chili is legal only in **savanna or woodland**.
- Barren, Tropics and Flower Flats use only their special crop pair; do not
  append cotton or chili there.
- Black Forest has no special crop override.

## 2.2 Barren crop penalty

When the harvester is standing in a Barren region:

```text
count = max(1, round(count * 0.50))
```

Apply this before hand-yield scaling.

## 2.3 Tropics

- Native NPC movement speed: `×1.35`
- Crops: banana + cocoa

## 2.4 Biome NPC skill-gain bonuses

- Snow NPC wear `fur`: **melee skill gain ×1.30**
- Desert NPC wear `tuareg`: **ranged skill gain ×1.30**
- Other wear: no multiplier

These affect learning speed, not combat damage directly.

---

# 3. Settlement crop strains

Every **conquered** settlement has a separate strain for each crop. Unconquered settlements do not generate or advance strains.

## 3.1 Target count

Each conquered settlement/crop strain selects **2–3 targets** deterministically:

- 1/3 of strains: 3 targets
- 2/3 of strains: 2 targets

The selection is fixed when the settlement is conquered and persists.

The roll is deterministic from settlement identity + crop.

## 3.2 Common targets

Implement these six targets after removing drought/rain:

| Target | Maximum bonus |
|---|---:|
| Yield | **+35%** |
| Sell / local value | **+50%** |
| Seed yield | **+35%** |
| Mood | **+2.00** |
| Speed | **+50%** |
| Stamina | **+50%** |

Do **not** include drought or rain.

## 3.3 Quality targets

Quality targets exist only for the quality crops:

```text
plant (tobacco)
mushroom
agave
chili
pipeleaf
cocoa
highflower
```

They do **not** exist for:

```text
wheat
berries
cactus
cotton
hardberry
banana
honeyflower
```

Quality targets:

| Target | Grade target |
|---|---:|
| Quality S | S / 6 |
| Quality SS | SS / 7 |
| Quality SSS | SSS / 8 |

## 3.4 Strain progression

Every harvest by a farmer on that conquered settlement advances **only the selected targets** on that crop's strain:

```text
progress[target] += 0.005
progress[target] = min(1.0, progress[target])
```

This is **0.5% per harvest per selected target**, not one target per harvest and not every possible bonus.

Targets that were not selected for that settlement/crop never progress.

Track:

- harvest count
- generation count

## 3.5 Local strain name

When average progress across all targets reaches **0.50**:

```text
name = "<Settlement name> <Crop name>"
```

Examples:

```text
Willow Creek Tobacco
Red Bluff Cacao
```

## 3.6 Quality cap / floor

Base crop quality cap is **A / grade 5**.

For each quality target with progress `p`:

```text
unlocked = 5 + floor(p * (target_grade - 5) + 0.5)
```

Quality target acts as a **floor**, not only a ceiling:

```text
grade = max(grade, unlocked)
grade = min(8, grade)
```

Cap:

```text
cap = 5 + round(p * (target_grade - 5))
cap = min(8, cap)
```

Only a quality target can unlock S, SS or SSS.

## 3.7 Yield / seed application

- `yield_mult = 1 + yield_bonus`
- `seed_mult = 1 + seed_bonus`

Apply yield multiplier to the harvested crop count.
Apply seed multiplier to seed yield.

## 3.8 Sell / mood / speed / stamina application

- Sell bonus: add to market sale value.
- Mood bonus: scaled into the mood gained when the produce is consumed.
- Speed bonus: temporary speed effect when applied to the correct produce.
- Stamina bonus: applies to max stamina / stamina where Python applies it.

No weather/heat resistance is part of these targets.

---

# 4. Portable crop genetics

A harvested crop lot carries a copy of the strain:

- crop
- source settlement
- target list
- progress
- harvest count
- generation
- local name
- quality cap
- computed bonuses

Important: the lot must not contain a pointer to the settlement. Copy the data.

---

# 5. Tree-fruit genetics

Tropical palm fruit uses a separate deterministic local strain.

## 5.1 Banana

- Target: **Speed**
- 62% chance to have the target
- Progress: random `0.05–1.00`
- Display name: `Tropics Banana`

## 5.2 Cocoa

- Target: **Stamina**
- 62% chance to have the target
- Progress: random `0.05–1.00`
- Display name: `Tropics Cocoa`

## 5.3 Tree-fruit caps

Use the same common target maximums as §3.2.

No weather resistance target is generated.

---

# 6. Crop-specific base yields

One ripe crop yields:

| Crop | Yield |
|---|---|
| Wheat | Bread `3–6` |
| Wheat grain | Grain `2–4` |
| Berries | Berries `4–8` |
| Cactus | Cactus fruit `2–4` |
| Tobacco/plant | Tobacco `4–8` |
| Red mushroom | Red mushroom `4–8` |
| Agave | Agave `4–8` |
| Cotton | Cotton `5–10` |
| Chili | Chili `4–8` |
| Hardberry | Hardberries `2–4` |
| Pipeleaf | Pipeleaf `2–4` |
| Banana | Bananas `2–5` |
| Cocoa | Cocoa `2–4` |
| Honeyflower | Raw honey `2–4` |
| Highflower | Highflower `2–4` |

Wheat also produces grain separately, and the grain receives the strain yield
multiplier.

---

# 7. Crop-specific artisan products

| Leaf crop | Artisan product |
|---|---|
| Tobacco (`plant`) | Cigar |
| Red mushroom | Dried mushroom |
| Agave | Mezcal |
| Pipeleaf | Crushed pipeleaf |
| Cocoa | Chocolate |
| Highflower | Highflower joint |

---

# 8. Crop-specific brewer mash products

| Mash | Drink |
|---|---|
| Wheat | Beer |
| Berries | Liqueur |
| Agave | Mezcal |
| Hardberries | Steelka |
| Bananas | Banana liqueur |
| Raw honey | Mead |

---

# 9. Strain extraction into artisan / brewer products

A maker copies the crop strain into the finished article.

```text
skill 0–4: extraction = 0.75
skill 8:   extraction = 1.50
between 4 and 8: linear
```

Equivalent formula:

```text
if skill <= 4:
    mult = 0.75
else:
    mult = 0.75 + 0.75 * ((skill - 4) / 4)
```

Use this for:

- alcohol / brewing
- cigars
- dried mushrooms
- other artisan goods

Every bonus in the portable genetics is multiplied by `extraction`.

The finished article keeps:

- source settlement
- source crop
- display name
- scaled bonuses
- quality cap
- maker skill
- extraction multiplier

It is marked **special** when any scaled bonus is **≥0.15**.

Special products get an additional **×1.35 sale multiplier**.

---

# 10. Crop-specific quality and market values

Grades:

```text
F E D C B A S SS SSS
```

Base sale multipliers:

| Grade | Sell multiplier |
|---|---:|
| F | 0.34 |
| E | 0.50 |
| D | 0.75 |
| C | 1.00 |
| B | 1.50 |
| A | 2.00 |
| S | 3.00 |
| SS | 4.00 |
| SSS | 6.00 |

Tool-specific quality effects:

- durability: `1 + 0.35 * grade`
- price: `1 + 0.60 * grade`

---

# 11. Hard-country market premium

Apply **×1.35** to these goods in the ship/hard-country market:

```text
steelka
crushed_pipeleaf
banana_liqueur
cocoa
chocolate
mead
highflower
highflower_joint
raw_honey
honeycomb
rose
tulip
violet
daisy
poppy
steel_ale
steelworm
bananale
braggot
chocolate_stout
banana_bread
honey_toast
chili_chocolate
honey_cigar
highflower_tea
berry_tart
meat_pie
melomel
cactus_mead
```

This premium is separate from quality grade multipliers and separate from a
special local-strain multiplier.

---

# 12. Local-style production

Local styles are extra products made when the producer is good and the local
ingredient is available.

Requirements for artisan and brewer styles:

- producer farming/artisan skill **≥ 6.4**
- extra ingredient must be in a chest within **140 units**
- **25% chance** per eligible extra ingredient
- consume that extra ingredient when the variant is produced
- a master may know only **one invented style at a time**
- a style can be discovered by only one living master; settlements store the known style
- the ship market must hide the local-style combination until a master has invented it

Do not make a style if the extra ingredient is unavailable.

## 12.1 Bread styles

| Extra | Variant |
|---|---|
| Bananas | Banana bread |
| Raw honey | Honey toast |
| Berries | Berry tart |
| Cooked meat | Meat pie |

## 12.2 Artisan styles

| Base | Extra | Variant |
|---|---|---|
| Chocolate | Chili | Chili chocolate |
| Cigar | Raw honey | Honey cigar |
| Highflower joint | Raw honey | Highflower tea |

## 12.3 Brewer styles

| Base | Extra | Variant |
|---|---|---|
| Beer | Hardberries | Steel ale |
| Beer | Bananas | Bananale |
| Beer | Raw honey | Braggot |
| Beer | Cocoa | Chocolate stout |
| Mezcal | Hardberries | Steelworm |
| Mead | Berries | Melomel |
| Mead | Cactus fruit | Cactus mead |

---

# 13. Local-style consumption effects

Implement these exact effects. **No heat resistance.**

| Item | Effect |
|---|---|
| Banana bread | Mood +8 for 600s |
| Honey toast | Mood +5 for 600s |
| Braggot | Mood +10 for 600s |
| Chocolate stout | Mood +5; speed ×1.10 for 600s |
| Berry tart | Mood +6 for 600s |
| Meat pie | Mood +5; +15 health |
| Chili chocolate | Mood +5; +10 stamina |
| Honey cigar | Mood +12 for 600s |
| Highflower tea | Stamina boost ×1.10 for 600s; mood +4 |
| Melomel | Mood +10; speed ×1.05 for 180s |
| Cactus mead | **+20 stamina; mood +4** — **NO heat resistance** |
| Steel ale | 50% damage resistance for 180s |
| Steelworm | Permanent 30% damage resistance, once |
| Bananale | Permanent base speed ×1.30, once |

Player versions:

| Item | Player effect |
|---|---|
| Banana bread | Food |
| Chocolate stout | Speed ×1.10 for 600s |
| Berry tart | Food |
| Meat pie | Restore 45 satiety; +15 health |
| Chili chocolate | +10 stamina |
| Honey cigar | No mechanical player effect |
| Highflower tea | Stamina boost ×1.10 for 600s |
| Melomel | Speed ×1.05 for 180s |
| Cactus mead | +20 stamina — no heat resistance |
| Steel ale | 50% damage resistance for 180s |
| Steelworm | Permanent 30% damage resistance, once |
| Bananale | Permanent speed ×1.30, once |

Crop-strain mood consumption rules:

- Drink base mood gain: **+5**
- Food/smoke base mood gain: **+10**
- Strain mood bonus adds:

```text
base_mood * strain_mood_bonus
```

So a +2.00 mood strain adds `+10` mood on food/smoke and `+5` on drinks.

Banana-liqueur speed strain:

- If the consumed banana liqueur has a positive speed bonus, grant a speed
  boost for **180s**.

Chocolate stamina strain:

- First cocoa-derived chocolate with a stamina bonus increases max stamina
  once, by `min(0.50, stamina_bonus)`.
- Refill stamina to the new maximum.
- Mark the taster as having received it.

---

# 14. Persistence requirements

Save/load must include:

- each settlement's crop strains:
  - crop
  - targets
  - progress
  - harvest count
  - generation
  - local name
- item/stack genetics and grades
- settlement/local names
- market price history if already present
- NPC last crop genetics and stock genetics where implemented
- horse/field systems must not be broken by the new save version

Bump the native save version when adding this data.

---

# 15. Native implementation touchpoints

Likely C++ files:

- `settlements.hpp/.cpp`
  - crop strain storage and save/load
- `native_app.cpp`
  - crop harvest yields
  - quality application
  - local-style production
  - market premium and grade pricing
- `npc.cpp`
  - farming skill, harvest grade, strain advance
  - crop genetics attached to harvested stacks
- `quality.hpp`
  - grade multipliers and merge helpers
- `chest.cpp`
  - local-style ingredient lookup and consumption
- `workbench.cpp`
  - artisan/brewer local style triggers if benches own production

Reuse existing native item IDs and Blender/2D icons. Do not invent duplicate
crop or product items.

---

# 16. Required verification checklist

Do not call this complete until all of these are checked:

- [ ] Snow grows berries + mushroom only.
- [ ] Desert grows cactus + agave only.
- [ ] Savanna grows wheat + tobacco + cotton + chili.
- [ ] Woodland grows wheat + tobacco + chili.
- [ ] Barren grows hardberry + pipeleaf.
- [ ] Tropics grows banana + cocoa.
- [ ] Flower Flats grows honeyflower + highflower.
- [ ] Barren harvest is exactly half, minimum 1.
- [ ] Farming 8 gives exactly 3× harvest.
- [ ] Farming 8 crop growth is exactly 60s.
- [ ] Raw leaf grade base is A/5.
- [ ] Quality targets only appear for the seven quality crops.
- [ ] Strains select 2–3 targets, 1/3 three-target and 2/3 two-target.
- [ ] Only conquered settlements generate/advance strains.
- [ ] Every harvest advances only the selected targets by 0.5%.
- [ ] Local name appears at 0.50 average progress.
- [ ] Quality floor/cap calculations match Python.
- [ ] Banana target is Speed; cocoa target is Stamina.
- [ ] Palm fruit 62% target chance.
- [ ] Artisan/brewer extraction is 0.75 at skill≤4 and 1.50 at skill8.
- [ ] Special local product threshold is any scaled bonus ≥0.15.
- [ ] Hard-country premium is ×1.35 for exactly the listed goods.
- [ ] Local styles require skill≥6.4, ingredient within 140, and 25% chance.
- [ ] All local-style effects match §13.
- [ ] Cactus mead has **no heat resistance**.
- [ ] No drought resistance exists anywhere.
- [ ] No rain resistance exists anywhere.
- [ ] Save/load preserves every strain, grade, target and local product.
- [ ] Round-trip save/load comparison passes.
- [ ] No crop item is duplicated or orphaned.
- [ ] Market price = base × grade × hard-country premium × special-strain bonus.
- [ ] Existing horses, NPC sleep, fields and chests still work after save version bump.

---

# 17. Explicit exclusions

The following Python bonuses are **deliberately not implemented**:

- drought resistance
- rain resistance
- heat resistance

If any of these appear in native code, remove them.
