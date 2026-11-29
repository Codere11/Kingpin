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

TEXTURE_BLOCKS = 16         # 16x16 blocks; mirrored 512px source


def build(seed=20240501):
    pygame.init()
    w = world.World(seed=seed)
    g = world.GroundRenderer(w)
    w.ground = g
    # One land chunk.  Mirroring it makes the repeat seam continuous, so
    # adjacent chunks no longer show a hard texture edge.
    src = g.chunk_surface(-4, -2).subsurface((0, 0, 256, 256)).copy()
    out = pygame.Surface((512, 512), pygame.SRCALPHA)
    out.blit(src, (0, 0))
    out.blit(pygame.transform.flip(src, True, False), (256, 0))
    out.blit(pygame.transform.flip(src, False, True), (0, 256))
    out.blit(pygame.transform.flip(src, True, True), (256, 256))
    return out


if __name__ == "__main__":
    a = build()
    pygame.image.save(a, os.path.join(_HERE, "atlas.png"))
    print("wrote", a.get_size())
