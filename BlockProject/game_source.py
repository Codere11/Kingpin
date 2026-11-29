"""Adapter between SettleWest's world and BlockProject's chunk mesher.

BlockProject never owns a second terrain generator.  This file is the only
place that translates SettleWest tiles into block material IDs.
"""
from __future__ import annotations

import sys
import os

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


class SettleWestSource:
    def __init__(self, seed=20240501):
        self.world = world.World(seed=seed)
        self.ground = world.GroundRenderer(self.world)
        self.world.ground = self.ground

    def ids_and_heights(self, cx, cy, chunk):
        ids = np.ones((chunk, chunk), np.uint8)
        heights = np.zeros((chunk, chunk), np.uint8)
        for ly in range(chunk):
            ty = cy * chunk + ly
            for lx in range(chunk):
                tx = cx * chunk + lx
                try:
                    kind = self.world.tile_kind(tx, ty)
                except Exception:
                    kind = "grass"
                if kind in ("ocean", "marsh"):
                    mid = DRY
                elif kind == "sand":
                    mid = SAND
                elif kind == "dry":
                    mid = DRY
                else:
                    # Use the real climate snow factor, so the snow biome
                    # uses snow texture while ordinary grass stays grass.
                    try:
                        t = float(self.world.temperature(tx * 32 + 16,
                                                         ty * 32 + 16))
                        mid = SNOW if biomes.snow_factor(t, 0.0) > 0.35 else GRASS
                    except Exception:
                        mid = GRASS
                ids[ly, lx] = mid
        return ids, heights
