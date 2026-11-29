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

    def coast_at(self, y):
        if self.edge is None:
            return None
        yy = np.asarray(y, dtype=np.float64)
        return self.edge if yy.ndim == 0 else np.full(yy.shape, self.edge)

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
        limit = self.edge - max(0.0, float(radius))
        if x > limit:
            body.x = limit
            return True
        return False
