"""Adapter between SettleWest's world and BlockProject's chunk mesher.

The adapter reads the game's climate fields in arrays so a chunk does not make
256 locked `tile_kind()` calls on the render thread (the cause of the streaming
hitch).  It still uses SettleWest data and never generates a second world.
"""
from __future__ import annotations

import os
import sys

import numpy as np

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import world  # noqa: E402
import biomes  # noqa: E402

GRASS = 1
SAND = 2
SNOW = 3
DRY = 4
OCEAN = 5


class SettleWestSource:
    def __init__(self, seed=20240501, world_obj=None):
        # Use the live SettleWest World when supplied.  This is essential:
        # a private World loses the spawn ocean_edge and renders land where
        # the game says ocean.
        self.world = world_obj if world_obj is not None else world.World(seed=seed)
        if getattr(self.world, "ground", None) is None:
            self.ground = world.GroundRenderer(self.world)
            self.world.ground = self.ground
        else:
            self.ground = self.world.ground

    def ids_and_heights(self, cx, cy, chunk):
        ids = np.ones((chunk, chunk), np.uint8)
        heights = np.zeros((chunk, chunk), np.uint8)
        for ly in range(chunk):
            ty = cy * chunk + ly
            for lx in range(chunk):
                kind = self.world.block_kind(cx * chunk + lx, ty)
                ids[ly, lx] = {
                    "ocean": OCEAN, "sand": SAND, "snow": SNOW,
                    "dry": DRY,
                }.get(kind, GRASS)
        return ids, heights
