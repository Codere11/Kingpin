"""research.py -- the research tree, bought with market coin and worked by
researchers behind the desk.

A card costs coin to START, and then needs RESEARCH POINTS to finish: each
second of a researcher's work gives one point per skill level. The first
card, Animals, needs 100 points.
"""

# THE PRICE OF PROGRESS.  Research is deliberately a long-term coin sink:
# every card's coin cost is five times the old table.  Research POINTS are
# unchanged -- that is the researchers' work, not the purchase price.
CARDS = [
    {"id": "animals", "name": "Animals", "cost": 500, "icon": "hide",
     "desc": "Unlocks the Fur market, and the ability to ride horses.",
     "points": 100},
    {"id": "hide_armor", "name": "Hide Armor", "cost": 1500, "icon": "hide_armor",
     "desc": "Stitched hide you can wear. Doubles your health.",
     "points": 100, "requires": "animals"},
    {"id": "ironworking", "name": "Ironworking", "cost": 2500, "icon": "iron_bar",
     "desc": "Smelt iron ore into iron bars at the forge.",
     "points": 300, "requires": "hide_armor"},
    {"id": "gunsmithing", "name": "Gunsmithing", "cost": 2500, "icon": "musket",
     "desc": "Unlocks ammo and Musket.",
     "points": 0, "requires": "ironworking"},
    {"id": "industry", "name": "Industry", "cost": 2500, "icon": "gear",
     "desc": "Unlocks gears, with which you can later build machines.",
     "points": 0, "requires": "ironworking"},
    {"id": "two_shot", "name": "Two-Shot", "cost": 2500, "icon": "musket",
     "desc": "A better musket, shoots two bullets without reloading.",
     "points": 300, "requires": "gunsmithing"},
    {"id": "textiles", "name": "Textiles", "cost": 2500, "icon": "textile",
     "desc": "Allows to produce and sell textiles, made from cotton.",
     "points": 300, "requires": "industry"},
    {"id": "spice_sauce", "name": "Spice sauces", "cost": 1500, "icon": "sauce",
     "desc": "Allows production and sale of New World spice sauces.",
     "points": 300, "requires": "industry"},
    {"id": "reinforced_armor", "name": "Reinforced armor", "cost": 4000, "icon": "reinforced_armor",
     "desc": "Reinforced armor made with iron plates and textiles.",
     "points": 500, "requires": "textiles"},
    {"id": "rifle", "name": "Rifle", "cost": 4000, "icon": "rifle",
     "desc": "A proper modern rifle, much shorter reload time.",
     "points": 500, "requires": "two_shot"},
    {"id": "army", "name": "Army", "cost": 5000, "icon": "army_stars",
     "desc": "Unlocks the Barracks, which allow you to raise an army to defend your lands and conquer new ones.",
     "points": 800, "requires": ["rifle", "reinforced_armor"]},
]


def init(g) -> None:
    g.research_cards = {c["id"]: None for c in CARDS}   # None | "researching" | "done"
    g.research_active = None      # the card id currently earning points
    g.research_points = 0.0       # points earned toward the active card


def get_card(g, card_id: str):
    for c in CARDS:
        if c["id"] == card_id:
            return c
    return None


def _reqs_done(g, c) -> bool:
    """All prerequisites of a card are done (a string or a list of them)."""
    req = c.get("requires") if c is not None else None
    if not req:
        return True
    if isinstance(req, str):
        req = [req]
    return all(state(g, r) == "done" for r in req)


def state(g, card_id: str) -> str:
    """'shadow' (prerequisite not done), 'locked', 'researching' or 'done'."""
    v = g.research_cards.get(card_id)
    c = get_card(g, card_id)
    if not _reqs_done(g, c):
        return "shadow"
    if v is None:
        return "locked"
    if v == "done":
        return "done"
    return "researching"


def researchers(g):
    """Every assigned researcher, nearest first."""
    pools = []
    seen = set()
    try:
        camps = list(getattr(g, "player_camps", ()) or ())
        if getattr(g, "player_camp", None) is not None:
            camps.append(g.player_camp)
        for camp in camps:
            for n in getattr(camp, "researchers", ()) or ():
                if getattr(n, "alive", True) and id(n) not in seen:
                    seen.add(id(n))
                    pools.append(n)
    except Exception:
        pass
    # Native/conquered researchers can also be in the global people register.
    for n in getattr(g, "_native_people", ()) or ():
        if (getattr(n, "alive", True)
                and (getattr(n, "native_role", "") == "researcher"
                     or getattr(n, "job", "") == "researcher")
                and id(n) not in seen):
            seen.add(id(n))
            pools.append(n)
    px = float(getattr(getattr(g, "player", None), "x", 0.0) or 0.0)
    py = float(getattr(getattr(g, "player", None), "y", 0.0) or 0.0)
    pools.sort(key=lambda n: (float(getattr(n, "x", 0.0)) - px) ** 2
                              + (float(getattr(n, "y", 0.0)) - py) ** 2)
    return pools


def researcher(g):
    found = researchers(g)
    return found[0] if found else None


def researcher_coin(g) -> int:
    r = researcher(g)
    return max(0, int(getattr(r, "coins", 0) or 0)) if r is not None else 0


def fund(g, card) -> bool:
    """Put the missing research fee into the assigned researcher's wallet."""
    r = researcher(g)
    if r is None:
        return False
    need = max(0, int(card.get("cost", 0)) - int(getattr(r, "coins", 0) or 0))
    if need <= 0:
        return True
    if g.inventory.count_of("coin") < need:
        return False
    g.inventory.consume("coin", need)
    r.coins = int(getattr(r, "coins", 0) or 0) + need
    return True


def start(g, card) -> bool:
    """Consume the card fee from the assigned researcher's own wallet."""
    c = get_card(g, card["id"])
    if not _reqs_done(g, c):
        return False
    r = researcher(g)
    if r is None:
        return False
    cost = int(c.get("cost", 0))
    if int(getattr(r, "coins", 0) or 0) < cost:
        return False
    r.coins = int(getattr(r, "coins", 0) or 0) - cost
    g.research_cards[card["id"]] = "researching"
    g.research_active = card["id"]
    g.research_points = 0.0
    return True


def add_points(g, n: float) -> None:
    """A researcher's work lands here. When the active card is full, it finishes."""
    if g.research_active is None:
        return
    c = get_card(g, g.research_active)
    if c is None:
        return
    g.research_points += n
    if g.research_points >= c["points"]:
        g.research_cards[g.research_active] = "done"
        g.research_active = None
