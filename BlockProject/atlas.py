"""Build one continuous ground texture from SettleWest's own land art."""
from __future__ import annotations

import os
import sys

import pygame

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import world  # noqa: E402

TEXTURE_BLOCKS = 8          # 8x8 blocks of 32px pixels


def build(seed=20240501):
    pygame.init()
    w = world.World(seed=seed)
    g = world.GroundRenderer(w)
    w.ground = g
    # A land chunk, not the ocean chunk at the origin.
    src = g.chunk_surface(-4, -2)
    return src.subsurface((0, 0, 256, 256)).copy()


if __name__ == "__main__":
    a = build()
    pygame.image.save(a, os.path.join(_HERE, "atlas.png"))
    print("wrote", a.get_size())
