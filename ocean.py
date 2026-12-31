"""One ocean rule for the whole game.

The world is the bounded 50 km map: land inside the 45 km box, impassable sea
on all four sides with a noise-wobbled shore (``world.shore_dist``).  Ground
material, tree growth, spawns and body movement all ask this object; no system
gets to invent its own shoreline.
"""
from __future__ import annotations

import numpy as np


class OceanRule:
    def __init__(self, edge: float | None = None):
        self.edge = None if edge is None else float(edge)
        self.seed = 20240501
        self.anchor_y = 0.0
        self.anchor_shape = None
        self.active = edge is not None

    def set_edge(self, x, y=None, seed=20240501):
        """Record the landing and the world seed.

        The shore is no longer anchored at x: it is the rim of the bounded
        map.  The landing (x, y) is kept for callers that ask where the
        player woke up.
        """
        self.edge = float(x)
        self.seed = int(seed)
        self.anchor_y = float(y) if y is not None else 0.0
        self.active = True
        try:
            import world as _world
            self.anchor_shape = float(_world.east_shore_x(self.anchor_y, self.seed))
        except Exception:
            self.anchor_shape = None

    def coast_at(self, y):
        """East shoreline x at y (many callers only ever looked east)."""
        if not self.active:
            return None
        import world as _world
        return _world.east_shore_x(y, self.seed)

    def shore_dist(self, x, y):
        import world as _world
        return _world.shore_dist(x, y, self.seed)

    def is_ocean(self, x, y):
        if not self.active:
            return False
        d = self.shore_dist(x, y)
        if getattr(d, "ndim", 0) == 0:
            return bool(float(d) <= 0.0)
        return np.asarray(d) <= 0.0

    def is_land(self, x, y):
        return np.logical_not(self.is_ocean(x, y))

    def can_spawn(self, x, y, margin: float = 40.0) -> bool:
        """True when (x, y) is at least `margin` inland from every shore."""
        if not self.active:
            return True
        return bool(float(self.shore_dist(float(x), float(y))) > float(margin))

    def clamp(self, body, radius: float = 0.0) -> bool:
        """Keep a body on land, `radius` away from every shore."""
        if not self.active:
            return False
        import world as _world
        x = float(body.x)
        y = float(getattr(body, "y", self.anchor_y))
        nx, ny = _world.clamp_inland(x, y, self.seed, max(0.0, float(radius)) + 1.0)
        moved = (nx != x) or (ny != y)
        body.x = nx
        if hasattr(body, "y"):
            body.y = ny
        return moved
