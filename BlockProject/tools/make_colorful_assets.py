"""Generate the Ring 4 Colorful Forest item textures and RGB tree map icon.

Run from BlockProject:
    python3 tools/make_colorful_assets.py

The item textures are 64x64 block textures, matching the existing wood icons.
The map icon is a true 16x16 pixel-art tree with four differently coloured
canopy quadrants.
"""
from PIL import Image
import os, random

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ITEM_DIR = os.path.join(ROOT, "item_icons")
MAP_DIR = os.path.join(ROOT, "map_icons")
os.makedirs(ITEM_DIR, exist_ok=True)
os.makedirs(MAP_DIR, exist_ok=True)

# id: (name, bark, wood, light grain, dark grain)
WOODS = {
    99:  ("blossomwood", (92, 58, 72),  (222, 148, 174), (244, 186, 202), (188, 104, 132)),
    100: ("lilacwood",   (70, 50, 84),  (184, 154, 224), (216, 190, 246), (142, 106, 188)),
    101: ("goldenwood",  (102, 70, 36), (230, 190, 94),  (250, 222, 132), (190, 138, 48)),
    102: ("tealwood",    (44, 74, 70),  (112, 196, 174), (152, 224, 202), (58, 142, 122)),
}

def wood_texture(iid, name, bark, wood, light, dark):
    """A 64x64 log/plank texture with bark frame and visible grain."""
    im = Image.new("RGBA", (64, 64), (0, 0, 0, 255))
    px = im.load()
    rng = random.Random(iid * 7919)
    # Two-pixel dark outline, then the bark ring.
    for y in range(64):
        for x in range(64):
            if x < 2 or y < 2 or x >= 62 or y >= 62:
                px[x, y] = (0, 0, 0, 255)
            elif x < 7 or y < 7 or x >= 57 or y >= 57:
                v = rng.randint(-12, 12)
                px[x, y] = tuple(max(0, min(255, c + v)) for c in bark) + (255,)
            else:
                # Vertical plank grain, with a lighter top face feel.
                band = ((x - 7) // 12) % 2
                base = wood if band == 0 else tuple((wood[i] * 8 + bark[i] * 2) // 10 for i in range(3))
                if ((x * 5 + y * 3 + iid) % 17) == 0:
                    base = light
                elif ((x * 7 - y * 2 + iid) % 23) == 0:
                    base = dark
                v = rng.randint(-6, 6)
                px[x, y] = tuple(max(0, min(255, c + v)) for c in base) + (255,)
    # Knot/grain marks, connected and deliberately sparse.
    for _ in range(8):
        x = rng.randint(12, 49)
        y = rng.randint(10, 53)
        for k in range(rng.randint(3, 7)):
            xx = min(60, x + k)
            px[xx, y] = dark + (255,)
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
