# Progression practices — strategy / 4X / grand-strategy / colony sims

Research notes for the strategic layer (research ticks, edicts, empire feel).
Dense reference: what works, what fails, concrete game examples, and a checklist.
Not a spec — a lens for judging design choices.

---

## 1. What makes a tech / research system feel good

### Pacing
- A completion must always be visible and near. HoI4 focuses are 30–70 days; Factorio's
  first researches finish in ~2 minutes; Civ VI early techs are 6–12 turns. The
  "one more turn" pull comes from a **short, known ETA always on screen**.
- Rule of thumb: the next completion should land within the current session; the
  next *tier* within 2–3 sessions. If nothing finishes this session, the tree is too slow.
- Research must cost **time** (ticks/days) *and* something scarce (money, scholars,
  a slot). Time alone = waiting; scarcity = choice.
  - EU4: monarch points (money-like, spent on tech *or* ideas *or* dev — the
    opportunity cost is the whole design).
  - HoI4: 2–5 research **slots**; every extra slot is a real decision.
  - Stellaris: **scientists** (leaders) on research + a 3-card draw.
  - RimWorld: one research bench = one project; more benches don't stack.
- Failure mode: "fire and forget". HoI4 is the classic — fill all slots, forget for
  20 years. Countered by slot scarcity, mutually exclusive branches, and timed
  choices (Stellaris 3-card draw forces a decision each pick).

### Choice, branching, exclusivity
- Meaningful choices need **opportunity cost** and **irreversibility**.
  - Endless Legend / Humankind: at each era you pick **one** of a mutually
    exclusive set (Humankind: a culture, changing the whole playstyle). The single
    strongest source of "a research system with a point of view".
  - HoI4 land doctrines: 4 branches, pick one, irreversible → every campaign has
    an identity. Same for Stellaris ascension paths (3, exclusive).
  - Civ V ideologies; Total War: Three Kingdoms reform branches (3 branches, one
    reform every 5 turns).
  - EU4 idea groups: pick 7 of ~20, in order, gated by category slots. Budgeted
    choice > free tree browsing.
- Branching without exclusivity still matters if branches are **thematically
  differentiated** (economy vs. military vs. exploration), not "+5% economy vs +5%
  military".
- A DAG (prerequisites) is the cheapest structure that reads as a tree: Age of
  Empires II tech tree is a pure prerequisite DAG where every node maps to a unit
  or building verb. Frostpunk: ~30 nodes, small enough to hold in your head.

### Unlocks vs. multipliers
- Must feel like **new verbs**: "you can now build X / do Y", not "+10% to a number
  you never see". AoE2: a tech unlocks a unit upgrade you immediately field.
  Factorio: every tech unlocks a building that changes how the factory runs.
- Multipliers are fine **only when the number is already on screen** and the player
  tracks it (SettleWest: crop yield per field, ammo per trip, scout speed).
  Keep them few, keep them readable, avoid +5% filler.
- Civ VI **Eurekas/boosts**: performing the gameplay verb halves the research cost.
  Rewards playing the game rather than watching a bar; also a soft catch-up
  mechanism. Best single idea to borrow for "research tied to verbs".
- Prefer **one node = one clear effect**, previewable in one sentence.
- Unlocks that obsolete existing work need a warning (AoE2 age-up: don't build
  more Feudal archers if you're 1 minute from Castle).

### Costs
- Express cost in the game's own verbs: gold, days, scholars, building slot.
  EU4 = monarch points (+ ahead-of-time penalty), HoI4 = slot-time + research
  speed modifiers, Frostpunk = wood/steel/**steam cores** (a genuinely scarce
  resource), RimWorld = bench time + items (techprints).
- **Multiple acquisition channels keep research alive**: RimWorld gets tech from
  research *and* quests *and* traded techprints; XCOM researches captured alien
  gear; Civ VI boosts. Hard-gating everything behind a single "science" number
  makes a rival's tech unreachable and the world feel static.

### Prerequisites
- Show edges and say *why* a node is locked ("requires Gunpowder") — never a bare
  grey box. Show what a node unlocks **downstream** so the branch visible.

---

## 2. Layered progression (character / settlement / empire)

Three layers, each with its own timescale and its own feeling of "getting stronger":

| Layer | Examples | Feels like | Timescale |
|---|---|---|---|
| Player / character | FPS gear & skill, Mount & Blade, Kenshi, Stellaris leaders, RimWorld pawn skills | *I* got better; mastery | seconds |
| Settlement / base | Factorio throughput, RimWorld colony, Anno tiers, Frostpunk city, SettleWest camp | *my place* works better | minutes–session |
| Empire / nation | Civ tech+wonders, EU4 ideas/institutions, HoI4 focuses+doctrine, Stellaris traditions | *we* are a power; strategy | whole campaign |

- **Each timescale needs a visible reward.** Second-to-second: action feedback
  (sound, hit, level-up ding). Per session: a new building, a promoted soldier, a
  finished tech. Per campaign: an era, a victory condition. If one timescale has no
  reward, that layer feels dead.
- **Layers must feed each other** (output of one = input of another):
  - Stellaris: leaders (character) → science → tech (empire) → better ships.
  - RimWorld: pawn skills (character) → bench speed (base) → unlocks (empire-ish).
  - Anno 1800: satisfying needs (base) upgrades population tiers (empire
    progression with *no* research at all — good proof progression can be built
    on the core loop alone).
  - SettleWest: scouting/conquest (FPS+strategic) → more settlements → more
    scholars/buildings → tech ticks → multipliers the existing systems read →
    stronger teams → more conquest. That loop is the whole MVP; make it explicit
    in UI text.
- **"Progress" the player feels**: every layer should be visible from the others.
  A tech that raises ammo per trip must show up in the courier ledger and in the
  camp chest; a captured camp must visibly change the map colour and the income
  number. Cross-layer feedback is what makes progression feel like *empire* growth
  instead of three unrelated games.

---

## 3. AI / rival empires progressing

- **Readable tech level beats hidden tech level.** Civ VI shows the AI's era and
  known techs in diplomacy/trade; EU4 shows tech level in the ledger and — key —
  gives you a **neighbour bonus** (cheaper tech per neighbour ahead of you), which
  *literally tells you someone is ahead*. Stellaris diplomacy shows relative tech
  as Inferior/Equivalent/Superior.
- **Tension moments** should arrive as *world events*, not graph state:
  - "Cance now fields Gunpowder muskets" as a scout-report line when you scout
    their camp (SettleWest already has scouts + scout reports + camp naming —
    that's the natural channel). Same for a log line when any faction completes.
  - HoI4: spies report new enemy equipment → fear is specific ("new tanks"), not
    "they are 8% ahead".
  - Make the spike **kinetic**: a tech whose effect the player can feel in combat
    (musket damage, team strength) is a tension moment; "+10% ship speed" isn't.
- **Catch-up / anti-snowball, done visibly:**
  - EU4: neighbour bonus + **institutions** (tech cost penalty for being behind
    institutions, free spread from neighbours) + ahead-of-time penalty on leaders.
    Self-correcting and on-screen.
  - Stellaris: tech cost scales up with empire sprawl — big empires research
    slower. Anti-snowball by rule, not by secret bonus.
  - Civ VI Eurekas: skill-based discount (everyone can halve cost by playing well).
  - RimWorld: techprints/quests let a small colony leapfrog.
  - Avoid the HoI4/Civ-Diety model of **invisible AI cheats** (free techs, +%
    research). If you must, state the difficulty modifier on the setup screen.
- **Readable rival identities**: if each of the 4 factions trends to a different
  tech (Cance→Gunpowder, Krain→Shipbuilding, Tortugal→Agronomy/Cartography), the
  player can infer threats from the map and diplomat dialogue. Rival tech becomes
  a *language* for the political map, not noise.
- AI must play by the **same rules** the player sees (same costs, same
  prerequisites, same tick rate) so that observing the AI teaches the player.
- If the AI can win by an 80% settlement threshold (SettleWest "USA"), its
  research must be legible enough that the player can say *why* it won.

---

## 4. Feedback & legibility (UI patterns)

- **Shape of the screen**: choose one and stay consistent.
  - DAG/graph: Civ VI, Factorio, Frostpunk — edges show prerequisites; good for
    ≤50 nodes.
  - Category rows of cards with slots on top: HoI4 — good when research is
    parallel and slot-bound.
  - Card draw: Stellaris (3 cards) — good when you want a decision every pick.
  - One-time group modal: EU4 idea groups — good for "purchase a bundle of 7".
  - For SettleWest's 4 techs: a flat panel of 4 cards with a preview of the
    affected number is enough; don't build a graph for 4 nodes.
- **Every node must show**: name; one-line effect in a gameplay verb ("+20% crop
  yield per field", not "+20% Agronomy"); cost (gold + days + scholars/slots);
  ETA at current scholar count; prerequisites with reason when locked; and what it
  unlocks further down.
- **Grey-out with a reason string** ("needs 2 scholars", "needs Gunpowder"), never
  an unexplained disabled button.
- **Completion notification**: a toast/line that names the *new verb*, not the
  tech: "Agronomy: camp fields now yield 20% more" — plus a click-through to the
  affected panel. Never just "+1 tech".
- **"What changed" summaries**: on load and after a completed tech, one short
  list. Also useful for rivals: "Since last session: Cance researched Gunpowder."
- **Progress at a glance**: a persistent HUD chip (icon + progress bar + ETA) so
  the player never has to open the research screen to know the timer.
- **Preview numbers in place**: show the before → after value next to the number
  the tech modifies, with an arrow, at the point of purchase.
- **SettleWest hooks**: reuse the existing surfaces — the territory map filter
  (rival tech level), the scout report text, the logistics ledger (ammo per trip
  after Shipbuilding), the existing `BP_TRACE`/event-log convention for
  "X researched Y" lines so behaviour is verifiable in the real binary.

---

## 5. Common pitfalls

- **Dead-end techs**: a node with nothing after it, or whose unlock is already
  obsolete/unused. Every node must unlock something still relevant or lead to one.
- **Filler multipliers** ("+5% …"): Civ V had filler techs nobody remembers.
  Acceptable only as connectors to a real unlock, never as the whole node.
- **Set-and-forget research**: if the optimal play is "queue everything, forget",
  there is no decision. Add slot scarcity, exclusive branches, or a per-pick draw.
- **Number inflation**: stacked % modifiers become unreadable and unholy (Civ VI
  science bloat). Keep the modifier count small, show the total in one place, and
  prefer new verbs/buildings over +%.
- **Research divorced from gameplay verbs**: a tech modifying a stat the player
  never perceives, or a tree that is a separate minigame bolted beside the game.
  Fix by making research consume the game's resources (gold/scholars) and reward
  actions (Eurekas), and by *ticking it inside the settlements the player cares
  about* rather than in a vacuum.
- **Too many nodes for the campaign length**: Civ VI (~200) is fine over 40 hours;
  Frostpunk (~30) fits a 6-hour campaign; a 3-hour slice wants 10–20. Nodes ≈
  1.5 × sessions.
- **Obvious-best branch**: if one branch dominates (Civ V Rationalism, one HoI4
  doctrine), choice is fake. Test each branch against "would a competent player
  ever skip it?".
- **One acquisition channel**: research-only gates make AI tech feel like cheating
  and leave no alternative play. Add scouting, capture, trade, or quest channels.
- **No catch-up → decided by minute 20**: runaway leader snowballs; the last
  third of the campaign is a formality.
- **Surprise obsolescence**: a tech or age that invalidates what the player just
  built, with no warning.
- **Unreadable rival progress**: tech differences that exist only in numbers the
  player can't see → the AI feels random when it suddenly wins a fight.
- **Interrupts**: define what happens when the settlement providing scholars is
  lost or the gold runs out — pause with a reason, don't silently reset progress.

---

## 6. Checklist — questions to ask of any research design

1. Does every node change a **verb** the player performs within the next 10 minutes?
2. Can the player name what they are working toward and its **ETA** without opening a menu?
3. Is every choice a real **opportunity cost** (gold, days, or a slot/scholar that could do something else)?
4. Is there at least one **mutually exclusive** decision per campaign (doctrine/era/idea-group style)?
5. Is the cost expressed in the game's own **verbs** (gold, scholars, days) and shown before committing?
6. Does the total node count fit the **campaign length** (~1.5 × sessions)?
7. Does a rival's progress appear **in the world** (map, scout report, combat), not only in a screen?
8. Is catch-up **automatic and visible** (neighbour bonus, Eureka-style discounts) rather than hidden AI cheats?
9. On completion, does the player learn **what changed** in one sentence, in gameplay terms?
10. Are multipliers reserved for numbers **already on screen**, with unlocks used everywhere else?
11. Can the player see **downstream** unlocks, so no branch looks like a dead end?
12. Does each layer's progress feed another layer's **input**, and is that link visible in UI text?
13. Is there always a **near completion** ("one more turn") running during a session?
14. Is the AI held to the **same rules** the player sees, and can the player infer the AI's plan from its tech?
15. When the supply of research (settlement/scholars/gold) is cut, is the **interrupt** handled with a clear reason and no silent loss?

---

### Applied to SettleWest's MVP (4 techs: Gunpowder, Agronomy, Cartography, Shipbuilding)
- Keep it 4 cards, not a graph; each card shows cost in gold/days, ETA from
  scholars in owned settlements, and the affected number (field yield, scout
  speed, ammo per trip, musket damage).
- One exclusive choice is affordable: e.g. a single "doctrine" pick per empire
  (Army / Navy / Settlement) that makes the 4 techs feel like a build, not a list.
- Tick research **inside owned settlements** (scholars = job like artisan/brewer)
  so losing a camp hurts research visibly — the interrupt is the drama.
- Report rival completions through the existing scout report + event log; make
  Gunpowder the "rival just got rifles" moment (visible in combat feel).
- Shipbuilding/Cartography pay off in the logistics ledger and the courier; make
  that number visibly change when the tech lands.
