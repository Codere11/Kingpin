"""Build a small block atlas from SettleWest's own ground surfaces."""
from __future__ import annotations

import os
import random
import sys

import pygame

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import world  # noqa: E402

TILE = 32
COLS = 4


def build(seed=20240501):
    pygame.init()
    w = world.World(seed=seed)
    g = world.GroundRenderer(w)
    w.ground = g
    atlas = pygame.Surface((TILE * COLS, TILE * COLS), pygame.SRCALPHA)
    rng = random.Random(seed)
    # Sample real 32px ground squares from several chunks.  These are the
    # same surfaces the main game paints, not placeholder colours.
    n = 0
    # The origin chunk is ocean.  Borrow land chunks from the settled west
    # so the prototype starts on grass/soil, not a blue sea tile.
    for cx, cy in ((-4, -2), (-8, -3), (-2, -6), (-20, -20)):
        if True:
            src = g.chunk_surface(cx, cy)
            for _ in range(4):
                sx = rng.randrange(0, 256 - TILE + 1)
                sy = rng.randrange(0, 256 - TILE + 1)
                tile = src.subsurface((sx, sy, TILE, TILE)).copy()
                atlas.blit(tile, ((n % COLS) * TILE, (n // COLS) * TILE))
                n += 1
    return atlas


if __name__ == "__main__":
    a = build()
    pygame.image.save(a, os.path.join(_HERE, "atlas.png"))
    print("wrote", a.get_size())
