"""Generate the Ring 4 Colorful Forest item textures and RGB tree map icon.

Run from BlockProject:
    python3 tools/make_colorful_assets.py

The item textures are 64x64 block textures, matching the existing wood icons.
The map icon is a true 16x16 pixel-art tree with four differently coloured
canopy quadrants.
"""
from PIL import Image
import os, math, random

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ITEM_DIR = os.path.join(ROOT, "item_icons")
MAP_DIR = os.path.join(ROOT, "map_icons")
os.makedirs(ITEM_DIR, exist_ok=True)
os.makedirs(MAP_DIR, exist_ok=True)

# id: (name, bark/dark edge, wood base, light grain, dark grain)
WOODS = {
    99:  ("blossomwood", (172, 92, 120),  (214, 132, 158), (244, 180, 198), (154, 76, 104)),
    100: ("lilacwood",   (136, 96, 184),  (178, 142, 218), (214, 180, 240), (118, 78, 164)),
    101: ("goldenwood",  (178, 126, 40),  (222, 176, 82),  (248, 214, 130), (154, 104, 28)),
    102: ("tealwood",    (58, 142, 122),  (102, 190, 166), (146, 220, 194), (42, 118, 102)),
    103: ("meadowwood",  (112, 168, 76),  (158, 210, 112), (196, 232, 150), (88, 140, 58)),
    104: ("evergreenwood", (30, 88, 54),  (56, 126, 76),   (92, 160, 100), (22, 70, 42)),
    105: ("amberwood",   (148, 100, 24),  (196, 148, 44),  (230, 184, 80),  (120, 78, 16)),
    106: ("sunwood",     (204, 176, 68),  (244, 224, 124), (255, 244, 170), (176, 146, 48)),
    107: ("skywood",     (86, 140, 194),  (132, 188, 230), (180, 220, 248), (66, 116, 168)),
    108: ("nightwood",   (34, 52, 104),   (58, 82, 146),   (90, 118, 180),  (22, 36, 78)),
    109: ("dark oak",    (64, 44, 30),    (104, 78, 52),   (142, 110, 74),  (48, 32, 22)),
    110: ("dark redwood", (90, 28, 28),   (132, 50, 42),   (172, 72, 54),   (68, 20, 22)),
    111: ("light birch",  (184, 170, 136), (226, 216, 184), (246, 240, 214), (156, 140, 110)),
    112: ("apricotwood", (212, 138, 64),  (246, 182, 112), (255, 214, 158), (184, 112, 48)),
    113: ("copperwood",  (142, 60, 24),   (190, 100, 42),  (224, 136, 60),  (116, 44, 18)),
    114: ("wisteriawood", (150, 116, 190), (196, 166, 228), (226, 202, 246), (124, 88, 164)),
    115: ("rosewood",    (126, 38, 78),   (174, 66, 108),  (210, 98, 140),  (100, 26, 62)),
    116: ("ivorywood",   (200, 184, 146), (238, 228, 194), (254, 246, 224), (172, 154, 118)),
    117: ("walnut",      (74, 52, 34),    (112, 86, 54),   (148, 116, 74),  (56, 38, 26)),
    118: ("coralwood",   (198, 88, 70),   (242, 130, 108), (255, 168, 142), (168, 66, 54)),
}

def wood_texture(iid, name, bark, wood, light, dark):
    """A 64x64 plank texture: staggered boards, wavy grain, pores and knots."""
    im = Image.new("RGBA", (64, 64), (0, 0, 0, 255))
    px = im.load()
    rng = random.Random(iid * 7919)
    for y in range(64):
        board = y // 16
        local = y % 16
        joint = (board * 19 + 11) % 48
        for x in range(64):
            # Board-to-board colour variation, then long wavy grain.
            base = []
            for k in range(3):
                base.append((wood[k] * 8 + bark[k] * 2) // 10 if board % 2 else wood[k])
            wave = (math.sin((x + board * 13) * 0.20) * 0.5 +
                    math.sin((x + board * 7) * 0.071) * 0.5)
            shade = int(wave * 9) + rng.randint(-3, 3)
            grain = (int((x * 5 + y * 2 + board * 11) % 19 == 0) +
                     int((x * 3 - y + board * 7) % 31 == 0))
            c = base
            if grain == 1:
                c = light
            elif grain == 2:
                c = dark
            # A subtle board seam in the middle of each board, never on the
            # texture edge: placed planks must meet without a dark "tooth"
            # line at every block boundary.
            if local == 8:
                c = dark
            elif local == 9:
                c = light
            # Staggered end joint.
            if x == joint or x == joint + 1:
                c = dark
            # Sparse elongated pores.
            if (y % 7 == 2 and (x + board * 9) % 29 < 6):
                c = dark
            # Knots: concentric rings, actual wood figure rather than noise.
            kx = (board * 17 + iid * 3) % 52 + 6
            ky = board * 16 + 8
            dx, dy = x - kx, y - ky
            kd = dx * dx + dy * dy
            if kd < 10:
                c = dark
            elif kd < 24:
                c = wood
            elif kd < 38:
                c = light
            out = tuple(max(0, min(255, q + shade)) for q in c)
            px[x, y] = out + (255,)
    im.save(os.path.join(ITEM_DIR, f"{iid}.bmp"))
    im.resize((256, 256), Image.Resampling.NEAREST).save(os.path.join(ITEM_DIR, f"{iid}.png"))
    print("wood", iid, name)

for iid, data in WOODS.items():
    wood_texture(iid, *data)


def rgb_tree_icon():
    # 16x16. Four canopy quadrants, each a different colour, on one trunk.
    # R=rose, L=lilac, G=gold, T=teal; lowercase is the shaded edge.
    art = [
        ".....RR..LL.....",
        "...RRRRR.LLLL...",
        "..RRRRRRLLLLLL..",
        "..RRRRRRLLLLLL..",
        "...RRRRRLLLLL...",
        "....rRR.LLLL....",
        "...GGGGGTTTTT...",
        "..GGGGGGTTTTTT..",
        "..GGGGGGTTTTTT..",
        "...GGGGGTTTTT...",
        "....gGG.TTTT....",
        ".......BB.......",
        ".......BB.......",
        ".......BB.......",
        "......bBBb......",
        "................",
    ]
    colors = {
        "R": (236, 148, 178, 255),
        "r": (188, 98, 134, 255),
        "L": (190, 148, 230, 255),
        "l": (140, 94, 188, 255),
        "G": (244, 198, 88, 255),
        "g": (196, 144, 46, 255),
        "T": (90, 200, 174, 255),
        "t": (48, 146, 126, 255),
        "B": (122, 78, 44, 255),
        "b": (72, 44, 28, 255),
        ".": (0, 0, 0, 0),
    }
    assert len(art) == 16 and all(len(row) == 16 for row in art)
    im = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    px = im.load()
    for y, row in enumerate(art):
        for x, ch in enumerate(row):
            px[x, y] = colors[ch]
    im.save(os.path.join(MAP_DIR, "rgbtree.bmp"))
    im.resize((256, 256), Image.Resampling.NEAREST).save(os.path.join(MAP_DIR, "rgbtree.png"))
    print("map rgbtree")

rgb_tree_icon()
