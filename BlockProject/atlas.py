"""Build one continuous, mirror-tileable ground texture from SettleWest art."""
from __future__ import annotations

import os
import sys

import pygame

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import world  # noqa: E402

TEXTURE_BLOCKS = 16         # 16x16 blocks per biome tile

# One land chunk per broad ground family.  These are real GroundRenderer
# surfaces from SettleWest, not generated placeholder colours.
_BIOME_CHUNKS = ((-4, 0), (-8, 0), (12, -2), (-20, -20))


def _mirror(src):
    out = pygame.Surface((512, 512), pygame.SRCALPHA)
    out.blit(src, (0, 0))
    out.blit(pygame.transform.flip(src, True, False), (256, 0))
    out.blit(pygame.transform.flip(src, False, True), (0, 256))
    out.blit(pygame.transform.flip(src, True, True), (256, 256))
    return out


def build(seed=20240501):
    pygame.init()
    w = world.World(seed=seed)
    g = world.GroundRenderer(w)
    w.ground = g
    out = pygame.Surface((1024, 1024), pygame.SRCALPHA)
    for i, (cx, cy) in enumerate(_BIOME_CHUNKS):
        src = g.chunk_surface(cx, cy).subsurface((0, 0, 256, 256)).copy()
        tile = _mirror(src)
        out.blit(tile, ((i % 2) * 512, (i // 2) * 512))
    return out


if __name__ == "__main__":
    a = build()
    pygame.image.save(a, os.path.join(_HERE, "atlas.png"))
    print("wrote", a.get_size())
