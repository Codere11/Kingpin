"""market.py -- THE FREE MARKET: the homeland buys manufactured goods.

Only manufactured products are sellable -- raw leaf, food, wood, seeds and
tools are not -- and hide joins them once Animals is researched. Every good is
anchored at a mid (B) grade price; the grade shifts the price +-5% per step
off B. Demand moves the anchor once a day:

    sold <  100 that day  ->  price x1.05, up to the good's cap
    sold == 100           ->  no change
    sold >  100 that day  ->  price x0.90 for every full 100 sold, down to the
                              good's floor

The two inventories are the player's pack and the ship's hold; the goods are
sold out of the hold.
"""
import economy
import quality

# good -> (anchor, floor, cap) for the MID-GRADE price band.
# The anchor is COIN PER UNIT -- deliberately cheap at the start: ten units of
# the basic goods are one coin, ten bars are ten coin. Demand moves it a day
# at a time; the coin a player is actually paid is always rounded to a whole
# coin (never a decimal) at the payout, and the panel shows the whole-coin
# price for ten units.
# THE VALUE OF WORK.  These are anchors in coin per unit, and the first
# rule is the one the old table broke: a good that takes a longer chain,
# rarer inputs, or a research unlock must be worth more than a handful of
# basic crops.  The old flat 0.1 anchors made almost every product pay one
# coin per ten, whether it was a dried mushroom or a smelted iron bar.
#
# TIERS
#   0.3-0.7   raw gathered goods and plain field crops
#   0.8-1.6   first processing: brewing, drying, simple cooking
#   1.8-3.5   multi-step brewing, baking, chocolate, honey goods
#   4.0-8.0   researched industry: textiles, hide, spice sauce, iron
_ANCHORS = {
    "cigar": 1.0,
    "dried_mushroom": 0.7,
    "beer": 0.9,
    "chili_beer": 2.8,
    "liqueur": 3.0,
    "mezcal": 3.0,
    "chili_mezcal": 4.5,
    "steelka": 0.9,
    "crushed_pipeleaf": 1.0,
    "banana_liqueur": 3.2,
    "cocoa": 1.1,
    "chocolate": 2.4,
    "mead": 1.8,
    "highflower": 0.6,
    "highflower_joint": 1.2,
    "raw_honey": 1.1,
    "honeycomb": 1.2,
    "rose": 0.4,
    "tulip": 0.4,
    "violet": 0.4,
    "daisy": 0.4,
    "poppy": 0.4,
    "steel_ale": 1.4,
    "steelworm": 1.7,
    "bananale": 2.0,
    "braggot": 2.2,
    "chocolate_stout": 2.5,
    "banana_bread": 1.5,
    "honey_toast": 1.5,
    "chili_chocolate": 2.8,
    "honey_cigar": 2.2,
    "highflower_tea": 1.7,
    "berry_tart": 1.9,
    "meat_pie": 2.6,
    "melomel": 2.8,
    "cactus_mead": 2.5,
    "hide": 2.8,
    "iron_bar": 8.0,
    "textile": 5.0,
    "chili": 1.1,
    "sauce": 6.0,
}
# Floor and cap move with the anchor, so a researched good cannot be crashed
# below the value of ordinary field work by a few bulk sales.
GOODS = {good: (base, max(0.08, base * 0.45), base * 1.85)
         for good, base in _ANCHORS.items()}

MID_GRADE = 4          # B, the middle of F..SSS (0..8)
# HARD-COUNTRY GOODS: the ship pays a premium for the second ring's wares.
PREMIUM = {"steelka": 1.35, "crushed_pipeleaf": 1.35,
           "banana_liqueur": 1.35, "cocoa": 1.35, "chocolate": 1.35,
           "mead": 1.35, "highflower": 1.35, "highflower_joint": 1.35,
           "raw_honey": 1.35, "honeycomb": 1.35,
           "rose": 1.35, "tulip": 1.35, "violet": 1.35, "daisy": 1.35,
           "poppy": 1.35, "steel_ale": 1.35, "steelworm": 1.35,
           "bananale": 1.35, "braggot": 1.35, "chocolate_stout": 1.35,
           "banana_bread": 1.35, "honey_toast": 1.35,
           "chili_chocolate": 1.35, "honey_cigar": 1.35,
           "highflower_tea": 1.35, "berry_tart": 1.35, "meat_pie": 1.35,
           "melomel": 1.35, "cactus_mead": 1.35}
GRADE_STEP = 0.05      # +-5% per grade off B
THRESHOLD = 100        # units a day that keep the price still
HISTORY = 40           # how many daily prices the chart remembers


def spec(good: str):
    """(anchor, floor, cap) for a good."""
    return GOODS.get(good, (0.1, 0.03, 0.3))


def per_ten(base: float) -> int:
    """The whole-coin price of ten units at this per-unit anchor, rounded."""
    return int(round(base * 10.0))


def sellable(g):
    """What the homeland will buy right now: hide once Animals is done, iron
    bars once Ironworking is done."""
    out = ["cigar", "dried_mushroom", "beer", "chili_beer", "liqueur",
           "mezcal", "chili_mezcal", "steelka", "crushed_pipeleaf",
           "banana_liqueur", "cocoa", "chocolate", "mead", "highflower",
           "highflower_joint", "raw_honey", "honeycomb", "rose", "tulip",
           "violet", "daisy", "poppy", "steel_ale", "steelworm",
           "bananale", "braggot", "chocolate_stout", "banana_bread",
           "honey_toast", "chili_chocolate", "honey_cigar",
           "highflower_tea", "berry_tart", "meat_pie", "melomel",
           "cactus_mead", "chili"]
    try:
        import research
        if research.state(g, "animals") == "done":
            out.append("hide")
        if research.state(g, "ironworking") == "done":
            out.append("iron_bar")
        if research.state(g, "textiles") == "done":
            out.append("textile")
        if research.state(g, "spice_sauce") == "done":
            out.append("sauce")
    except Exception:
        pass
    return out


def grade_mult(grade: int) -> float:
    """+-5% per grade step off B (grade 4)."""
    return 1.0 + GRADE_STEP * (int(grade) - MID_GRADE)


def unit_price(base: float, grade: int) -> float:
    """Coin for one unit of a good at this anchor price and grade."""
    return base * grade_mult(grade)


def init(g) -> None:
    g.market = {
        "base": {good: spec(good)[0] for good in GOODS},
        "sold_today": {good: 0 for good in GOODS},
        "day": int(getattr(g, "now", 0.0) / economy.DAY_LENGTH),
        "history": {good: [spec(good)[0]] for good in GOODS},
        "price_version": 2,
    }


def migrate(g) -> None:
    """Bring old saves onto the work-based price table.

    The old table anchored almost every finished good at 0.1/unit and was
    persisted in the save.  Without this a player's existing market would
    keep paying one coin per ten forever, no matter what the source table
    says.
    """
    m = getattr(g, "market", None)
    if not isinstance(m, dict) or int(m.get("price_version", 0) or 0) >= 2:
        return
    m.setdefault("base", {})
    m.setdefault("history", {})
    for good, (anchor, _floor, _cap) in GOODS.items():
        m["base"][good] = anchor
        m["history"][good] = [anchor]
    m["price_version"] = 2


def record_sale(g, good: str, count: int) -> None:
    """Count today's sale for the daily demand tick."""
    m = getattr(g, "market", None)
    if m is None:
        return
    m["sold_today"][good] = m["sold_today"].get(good, 0) + int(count)


def sell_value(g, good: str, count: int, grade: int,
               genetics=None) -> float:
    """Coin for selling count units at this grade (the sale is recorded).

    Local alcohol can carry a brewer-extracted crop bonus in its genetics.
    The ship pays that bonus only here, where the actual lot is being sold.
    """
    if good not in sellable(g):
        return 0.0
    record_sale(g, good, count)
    base = getattr(g, "market", {}).get("base", {}).get(good, spec(good)[0])
    mult = 1.0
    try:
        mult *= float(PREMIUM.get(good, 1.0))
    except Exception:
        pass
    if isinstance(genetics, dict):
        try:
            mult += float((genetics.get("bonuses") or {}).get("sell", 0.0))
        except Exception:
            pass
    return unit_price(base, grade) * int(count) * mult


def tick(g) -> None:
    """Once a day, move every anchor price by what actually sold."""
    m = getattr(g, "market", None)
    if m is None:
        return
    day = int(g.now / economy.DAY_LENGTH)
    if day <= m.get("day", -1):
        return
    m["day"] = day
    for good in GOODS:
        _anchor, floor, cap = spec(good)
        sold = int(m["sold_today"].get(good, 0))
        base = float(m["base"].get(good, _anchor))
        if sold < THRESHOLD:
            base = min(cap, base * 1.05)
        elif sold > THRESHOLD:
            drops = sold // THRESHOLD      # every full 100 sold = one -10%
            for _ in range(drops):
                base = max(floor, base * 0.90)
                if base <= floor + 1e-6:
                    break
        m["base"][good] = base
        m["sold_today"][good] = 0
        hist = m["history"].setdefault(good, [])
        hist.append(base)
        if len(hist) > HISTORY:
            del hist[:len(hist) - HISTORY]
