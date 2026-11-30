"""One ocean rule for the whole game.

The ocean edge is fixed once at world load.  Ground material, tree growth,
spawns and body movement all ask this object; no system gets to invent its own
shoreline.
"""
from __future__ import annotations

import numpy as np


class OceanRule:
    def __init__(self, edge: float | None = None):
        self.edge = None if edge is None else float(edge)
        self.seed = 20240501
        self.anchor_y = 0.0
        self.anchor_shape = None

    def set_edge(self, x, y=None, seed=20240501):
        """Anchor the fBm shoreline at the spawn point.

        The old rule stored one x value for every y, which produced a ruler-
        straight coast.  Keep the spawn beach exactly where the spawn chose it,
        but let the coast wander north/south with the existing SettleWest fBm.
        """
        self.edge = float(x)
        self.seed = int(seed)
        self.anchor_y = float(y) if y is not None else 0.0
        try:
            import world as _world
            self.anchor_shape = float(_world.coast_x(self.anchor_y, self.seed))
        except Exception:
            self.anchor_shape = None

    def _shape(self, y):
        if self.anchor_shape is None:
            return None
        try:
            import world as _world
            return _world.coast_x(y, self.seed)
        except Exception:
            return None

    def coast_at(self, y):
        if self.edge is None:
            return None
        sh = self._shape(y)
        if sh is None:
            yy = np.asarray(y, dtype=np.float64)
            return self.edge if yy.ndim == 0 else np.full(yy.shape, self.edge)
        return self.edge + (sh - self.anchor_shape)

    def is_ocean(self, x, y):
        if self.edge is None:
            return False
        xx = np.asarray(x, dtype=np.float64)
        yy = np.asarray(y, dtype=np.float64)
        out = xx > np.asarray(self.coast_at(yy), dtype=np.float64)
        return bool(out) if out.ndim == 0 else out

    def is_land(self, x, y):
        return np.logical_not(self.is_ocean(x, y))

    def can_spawn(self, x, y, margin: float = 40.0) -> bool:
        return bool(self.is_land(float(x) + margin, float(y)))

    def clamp(self, body, radius: float = 0.0) -> bool:
        if self.edge is None:
            return False
        x = float(body.x)
        y = float(getattr(body, "y", self.anchor_y))
        limit = float(self.coast_at(y)) - max(0.0, float(radius))
        if x > limit:
            body.x = limit
            return True
        return False
