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


class SettleWestSource:
    def __init__(self, seed=20240501):
        self.world = world.World(seed=seed)
        self.ground = world.GroundRenderer(self.world)
        self.world.ground = self.ground

    def ids_and_heights(self, cx, cy, chunk):
        tx = np.arange(cx * chunk, cx * chunk + chunk, dtype=np.float32) * 32.0 + 16.0
        ty = np.arange(cy * chunk, cy * chunk + chunk, dtype=np.float32) * 32.0 + 16.0
        X, Y = np.meshgrid(tx, ty)
        t = self.world.temperature(X, Y)
        h = self.world.humidity(X, Y)
        snow = biomes.snow_factor_array(t, h)
        sand = biomes.sand_factor_array(t, h)
        ids = np.ones((chunk, chunk), np.uint8)
        ids[sand > 0.35] = SAND
        ids[snow > 0.35] = SNOW
        ids[(ids == GRASS) & (h > 0.70)] = DRY
        heights = np.zeros((chunk, chunk), np.uint8)
        return ids, heights
