"""Build four seamless ground texture layers from SettleWest art."""
from __future__ import annotations

import os
import sys

import pygame

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import world  # noqa: E402

TEXTURE_BLOCKS = 16         # each mirrored layer is 16x16 blocks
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
    out = []
    for cx, cy in _BIOME_CHUNKS:
        src = g.chunk_surface(cx, cy).subsurface((0, 0, 256, 256)).copy()
        out.append(_mirror(src))
    # Pure ocean layer: never a coastal crop that could contain land pixels.
    water = pygame.Surface((256, 256), pygame.SRCALPHA)
    water.fill(tuple(world.WATER) + (255,))
    rng = pygame.math.Vector2  # keep this file free of extra imports
    for y in range(256):
        shade = 4 if (y // 8) % 2 == 0 else 0
        pygame.draw.line(water, (30 + shade, 88 + shade, 146 + shade),
                         (0, y), (255, y))
    for x in range(0, 256, 32):
        pygame.draw.line(water, (55, 120, 170), (x, 0), (x, 255), 1)
    out.append(_mirror(water))
    return out


if __name__ == "__main__":
    for i, a in enumerate(build()):
        pygame.image.save(a, os.path.join(_HERE, "atlas_%d.png" % i))
    print("wrote %d layers" % len(_BIOME_CHUNKS) + " + ocean")
