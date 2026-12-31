"""World model and ground rendering.

Design
------
The world is logically a grid of tiles (``TILE`` px each) so gameplay systems
can later query "what is at tile (tx, ty)?". But the *visual* ground is NOT
drawn per tile. It is a continuous noise field sampled in world space, so
neighbouring pixels always relate to each other and there is no repeating unit
to spot. Scattered detail (tufts, flowers, pebbles) lives on a separate
deterministic lattice, independent of the tile grid, and freely crosses tile
and chunk borders.

Performance
-----------
The smooth colour fields are generated at low resolution (they are low
frequency, so nothing visible is lost) and smoothly upscaled once per chunk.
Crisp per-pixel texture is added by multiplying in a small precomputed grain
texture -- high-frequency grain repeating is imperceptible, unlike repeating
*structure*. Scatter supplies the readable detail.
"""

from __future__ import annotations

import math
import queue
import random
import sys
import threading
from collections import OrderedDict
from dataclasses import dataclass

import numpy as np
import pygame
from palette import rich, dim
from ocean import OceanRule

import biomes
from noise import _hash, fbm, value_noise

# --- world geometry ---------------------------------------------------------
TILE = 32            # logical tile size, used by gameplay, not by the visuals
CHUNK = 256          # ground chunk size in pixels
GEN = 32             # smooth colour fields are generated at GEN x GEN
PAD = 1              # extra low-res samples so chunk borders interpolate cleanly
GRAIN = 256          # full-res grain texture size (== CHUNK)
SCATTER_CELL = 64    # one scatter lattice cell; 1-3 details are placed inside
SCATTER_CHUNK = 256  # scatter is baked into chunk surfaces and blitted

# --- palette ----------------------------------------------------------------
GRASS_DARK = rich((46, 84, 40))
GRASS_LITE = rich((116, 156, 72))
GRASS_DRY = rich((146, 142, 86))
GRASS_DIRT = rich((112, 94, 62))

# --- THE COLONIAL COAST -----------------------------------------------------
# Land to the WEST, endless impassable ocean to the EAST, and a sand beach
# between. The coastline is fBm noise, so it reads as a natural coast with
# bays and headlands -- never a straight ruler line.
COAST_X = 0.0            # legacy anchor; the east shore is east_shore_x() now
SAND_W = 110.0           # beach width in pixels

# --- THE BOUNDED WORLD: 50 km x 50 km (1 block = TILE px = 1 m) ------------
# x, y in [-WORLD_HALF, +WORLD_HALF]; north = -y (cold), south = +y (hot).
# Land is the inner box of half-extent LAND_HALF; the ~2.5 km rim on all four
# sides is impassable sea with a noise-wobbled shoreline.  No rings.
WORLD_HALF = 800000.0    # 25 km: half of the 50 km map
LAND_HALF = 720000.0     # nominal land half-extent (2.5 km sea border)
SHORE_NOISE = 30000.0    # shoreline wander amplitude (~0.94 km)
BEACH = 110.0            # beach width inland from the waterline
WATER = (30, 88, 146)                            # the strong blue water overlay
WATER_ALPHA = 170                                # ...painted over the sea floor
SAND = np.array((202, 178, 130), np.float32)    # warm pixel sand (beach AND sea floor)
ALGAE = (86, 205, 96)                            # bright green algae, under the water


# The shoreline is a slow 1-D noise per side (plus a 2-D shore distance), so
# bays and headlands form independently on the east, west, north and south
# seas.  Scalar answers are memoised: the engine asks for them every frame.
_SHORE_MEMO: dict = {}


def _wobble(t, salt):
    v = fbm(np.float32(0.0), np.asarray(t, np.float32) * 0.000012, int(salt), octaves=3)
    return (v - 0.5) * 2.0


def _scalar_or_array(v, scalar_in):
    return float(v) if scalar_in else v


def east_shore_x(y, seed):
    """The east shoreline x at a given world y."""
    scalar = getattr(y, "ndim", 0) == 0
    if scalar:
        key = ("e", round(float(y), 1), seed)
        got = _SHORE_MEMO.get(key)
        if got is not None:
            return got
    r = LAND_HALF + SHORE_NOISE * _wobble(y, seed + 101)
    out = _scalar_or_array(r, scalar)
    if scalar and len(_SHORE_MEMO) < 200000:
        _SHORE_MEMO[key] = out
    return out


def west_shore_x(y, seed):
    scalar = getattr(y, "ndim", 0) == 0
    r = -LAND_HALF + SHORE_NOISE * _wobble(y, seed + 211)
    return _scalar_or_array(r, scalar)


def south_shore_y(x, seed):
    scalar = getattr(x, "ndim", 0) == 0
    r = LAND_HALF + SHORE_NOISE * _wobble(x, seed + 307)
    return _scalar_or_array(r, scalar)


def north_shore_y(x, seed):
    scalar = getattr(x, "ndim", 0) == 0
    r = -LAND_HALF + SHORE_NOISE * _wobble(x, seed + 401)
    return _scalar_or_array(r, scalar)


def shore_dist(x, y, seed):
    """Signed distance inland from the nearest of the four shores.

    > 0 on land (the distance to the waterline), <= 0 in the sea.
    Scalars in -> float out; arrays in -> float32 array out.  Scalar answers
    are memoised on a 1/4-block grid: the 3-D view asks for the same props'
    shore distance every frame.
    """
    scalar = getattr(x, "ndim", 0) == 0 and getattr(y, "ndim", 0) == 0
    if scalar:
        key = ("d", round(float(x) / 8.0), round(float(y) / 8.0), seed)
        got = _SHORE_MEMO.get(key)
        if got is not None:
            return got
    xs = np.asarray(x, np.float32)
    ys = np.asarray(y, np.float32)
    d = east_shore_x(ys, seed) - xs
    d = np.minimum(d, xs - west_shore_x(ys, seed))
    d = np.minimum(d, south_shore_y(xs, seed) - ys)
    d = np.minimum(d, ys - north_shore_y(xs, seed))
    if scalar:
        out = float(d)
        if len(_SHORE_MEMO) < 500000:
            _SHORE_MEMO[key] = out
        return out
    return d


def is_water(x, y, seed):
    d = shore_dist(x, y, seed)
    if getattr(d, "ndim", 0) == 0:
        return bool(d <= 0.0)
    return d <= 0.0


def is_deep_inland(x, y):
    """True when (x, y) is far enough from every shore that it is certainly
    land -- a cheap no-noise test for the per-detail scatter loops."""
    lim = LAND_HALF - SHORE_NOISE - SAND_W
    return -lim < x < lim and -lim < y < lim


def clamp_inland(x, y, seed, margin):
    """Push a point back onto land by at least `margin`; returns (x, y)."""
    x, y = float(x), float(y)
    for _ in range(2):
        if float(shore_dist(x, y, seed)) >= margin:
            return (x, y)
        de = float(east_shore_x(y, seed)) - x
        dw = x - float(west_shore_x(y, seed))
        ds = float(south_shore_y(x, seed)) - y
        dn = y - float(north_shore_y(x, seed))
        m = min(de, dw, ds, dn)
        if m == de:
            x = float(east_shore_x(y, seed)) - margin
        elif m == dw:
            x = float(west_shore_x(y, seed)) + margin
        elif m == ds:
            y = float(south_shore_y(x, seed)) - margin
        else:
            y = float(north_shore_y(x, seed)) + margin
    return (x, y)


def spawn_point(seed):
    """The landing: the east-shore point nearest mid-latitude (y = 0) that is
    real land (not beach) and still has land 1.25 km north and south of it."""
    for k in range(0, 63):
        base = k * 4000.0
        for sgn in (1.0, -1.0):
            y = base * sgn
            x = float(east_shore_x(y, seed)) - 160.0
            if float(shore_dist(x, y, seed)) <= BEACH:
                continue
            if float(shore_dist(x, y - 40000.0, seed)) < 0.0:
                continue
            if float(shore_dist(x, y + 40000.0, seed)) < 0.0:
                continue
            return (x, y)
    return (float(east_shore_x(0.0, seed)) - 160.0, 0.0)


def ship_anchor(seed):
    """The ship's anchor: offshore just east of the landing. Returns (x, y)."""
    _sx, sy = spawn_point(seed)
    ay = sy + 90.0
    return (float(east_shore_x(ay, seed)) + 120.0, ay)


def coast_x(y, seed):
    """The east shoreline x for a given world y (back-compat name)."""
    return east_shore_x(y, seed)


# plot kinds that count as worked / planted soil (must match crop.py)
_WORKED = ("dirt", "fertile", "plant", "wheat", "berries", "mushroom",
           "agave", "cactus", "cotton", "chili", "hardberry", "pipeleaf",
           "banana", "cocoa")
_PLANTED = ("fertile", "plant", "wheat", "berries", "mushroom", "agave",
            "cactus", "cotton", "chili", "hardberry", "pipeleaf", "banana",
            "cocoa")


def _smoothstep(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


@dataclass
class Plot:
    """A tile the player has worked: dug soil, watered soil, or a crop."""
    kind: str                       # "dirt" | "fertile" | "plant"
    planted_at: float | None = None
    grow: float | None = None       # seconds to ripen, set by the planter's skill
    blight: bool = False         # this plant is diseased and will yield nothing


class World:
    """Logical world data. Terrain is procedural and seeded, but tile kinds can
    be overridden later (roads, floors, placed objects)."""

    def __init__(self, seed: int = 20240501) -> None:
        self.seed = seed
        self._overrides: dict[tuple[int, int], str] = {}
        self.plots: dict[tuple[int, int], Plot] = {}
        self.ground = None                                # set by main once built
        self.ocean = OceanRule()
        self.ocean_edge = None                            # compatibility alias
        self.wild_removed: set[tuple[int, int]] = set()   # picked wild plants (legacy)
        self.wild_eaten: dict[tuple[int, int], float] = {}  # tile -> time it grows back
        # PERMANENTLY CLEARED GROUND (a camp's ring, a placed block).  This is
        # derived from the camps and blocks, not state: keeping it apart from
        # wild_eaten means a save never iterates 185,000 camp tiles.
        self.wild_cleared: set[tuple[int, int]] = set()
        self.wild_forced: dict[tuple[int, int], tuple] = {}  # hand-placed wild plants
        self._kind_cache: dict[tuple[int, int], str] = {}    # terrain, once
        self.wild_cells: dict = {}                        # wild-plant cache
        self._lock = threading.Lock()                     # guards plots/overrides

    def temperature(self, x, y):
        """Slow cold->hot field in [0, 1]."""
        return biomes.temperature(x, y, self.seed)

    def humidity(self, x, y):
        """Slow dry->wet field in [0, 1]."""
        return biomes.humidity(x, y, self.seed)

    def tile_kind(self, tx: int, ty: int) -> str:
        """Logical tile type for gameplay/interaction. Cached: the terrain is
        static, and this samples a noise field."""
        with self._lock:
            plot = self.plots.get((tx, ty))
            if plot is not None:
                return "fertile" if plot.kind in _PLANTED else "dirt"
            override = self._overrides.get((tx, ty))
            if override is not None:
                return override
            # the four shore borders override the noise: ocean beyond, sand
            # on the beach band
            _wx = tx * TILE + TILE / 2.0
            _wy = ty * TILE + TILE / 2.0
            _d = float(shore_dist(_wx, _wy, self.seed))
            if _d <= 0.0:
                return "ocean"
            if _d < SAND_W:
                return "sand"
            key = (tx, ty)
            got = self._kind_cache.get(key)
            if got is not None:
                return got
        _wx_c = tx * TILE + TILE / 2.0
        _wy_c = ty * TILE + TILE / 2.0
        if biomes.is_barren(_wx_c, _wy_c):
            got = "dry"                            # bare rock country
            with self._lock:
                self._kind_cache[key] = got
            return got
        if biomes.is_flower_flats(_wx_c, _wy_c):
            got = "grass"                          # flowers grow on grass
            with self._lock:
                self._kind_cache[key] = got
            return got
        if biomes.is_black_forest(_wx_c, _wy_c):
            got = "dry"                            # black forest floor
            with self._lock:
                self._kind_cache[key] = got
            return got
        h = float(biomes.humidity(np.float32(_wx_c),
                                  np.float32(_wy_c), self.seed))
        got = "dry" if h < 0.24 else "grass"       # bare sand in the desert
        with self._lock:
            self._kind_cache[key] = got
        return got

    def set_tile(self, tx: int, ty: int, kind: str) -> None:
        with self._lock:
            self._overrides[(tx, ty)] = kind

    def set_ocean_edge(self, x):
        """Set the load-time shoreline and invalidate every cached terrain decision."""
        self.ocean_edge = float(x)
        with self._lock:
            self._kind_cache.clear()

    @property
    def ocean_edge(self):
        return self.ocean.edge

    @ocean_edge.setter
    def ocean_edge(self, value):
        self.ocean.edge = None if value is None else float(value)

    def set_ocean_edge(self, x, y=None):
        """Set the load-time shoreline and invalidate every cached terrain decision."""
        self.ocean.set_edge(float(x), y, self.seed)
        self.ocean_edge = float(x)
        with self._lock:
            self._kind_cache.clear()

    def coast_at(self, y):
        edge = self.ocean.coast_at(y)
        return coast_x(y, self.seed) if edge is None else edge

    def is_ocean(self, x, y):
        return self.ocean.is_ocean(x, y)

    def is_land(self, x, y):
        return self.ocean.is_land(x, y)

    def can_spawn(self, x, y, margin: float = 40.0) -> bool:
        return self.ocean.can_spawn(x, y, margin)

    def block_kind_array(self, tx0: int, ty0: int, w: int, d: int):
        """Vectorized ground materials for a chunk.

        This is the same World shoreline/biome decision as block_kind(), but
        one numpy pass instead of 256 locked scalar calls.  Chunk generation
        was spending hundreds of milliseconds in the scalar path.
        """
        xs = np.arange(tx0, tx0 + w, dtype=np.float32)
        ys = np.arange(ty0, ty0 + d, dtype=np.float32)
        X, Y = np.meshgrid(xs * TILE + TILE * 0.5,
                           ys * TILE + TILE * 0.5)
        dist = np.asarray(shore_dist(X, Y, self.seed), np.float64)
        ocean = dist <= 0.0
        t = biomes.temperature(X, Y, self.seed)
        h = biomes.humidity(X, Y, self.seed)
        sand = biomes.sand_factor_array(t, h) > 0.35
        snow = biomes.snow_factor_array(t, h) > 0.35
        kinds = np.full((d, w), "grass", dtype="<U5")
        kinds[sand] = "sand"
        kinds[snow] = "snow"
        kinds[(~ocean) & (dist < SAND_W)] = "sand"
        kinds[ocean] = "ocean"
        # Worked soil is still a block material.  Without this the crop
        # sprites existed but the tilled/watered ground looked unchanged.
        try:
            for (ptx, pty), plot in self.plots_in_tile_range(
                    tx0, ty0, tx0 + w - 1, ty0 + d - 1):
                lx, ly = int(ptx) - tx0, int(pty) - ty0
                if 0 <= lx < w and 0 <= ly < d:
                    kinds[ly, lx] = "dirt"
        except Exception:
            pass
        return kinds

    def block_kind(self, tx: int, ty: int) -> str:
        """The one material decision for a block/tile."""
        # Use the same wandering coastline for gameplay and rendering.
        kind = self.tile_kind(int(tx), int(ty))
        if kind in ("ocean", "sand", "dry"):
            return kind
        wx = int(tx) * TILE + TILE * 0.5
        wy = int(ty) * TILE + TILE * 0.5
        try:
            t = float(biomes.temperature(np.float32(wx), np.float32(wy), self.seed))
            h = float(biomes.humidity(np.float32(wx), np.float32(wy), self.seed))
            if float(biomes.snow_factor(t, h)) > 0.35:
                return "snow"
        except Exception:
            pass
        return "grass"

    def keep_on_land(self, body, margin: float = 1.0) -> bool:
        """Clamp a body with the one OceanRule used by every system."""
        return self.ocean.clamp(body, margin)

    # -- player-worked soil -------------------------------------------------
    def plot_at(self, tx: int, ty: int) -> Plot | None:
        with self._lock:
            return self.plots.get((tx, ty))

    def set_plot(self, tx: int, ty: int, kind: str,
                 planted_at: float | None = None,
                 grow: float | None = None) -> None:
        with self._lock:
            self.plots[(tx, ty)] = Plot(kind, planted_at, grow)

    def plot_keys(self):
        with self._lock:
            return list(self.plots.keys())

    def plots_in_tile_range(self, tx0: int, ty0: int, tx1: int, ty1: int):
        with self._lock:
            return [((tx, ty), plot) for (tx, ty), plot in self.plots.items()
                    if tx0 <= tx <= tx1 and ty0 <= ty <= ty1]


class GroundRenderer:
    """Generates and caches ground chunk surfaces, and draws the visible ones."""

    def __init__(self, world: World, max_cached: int = 420) -> None:
        self.world = world
        self.max_cached = max_cached
        self._cache: OrderedDict[tuple[int, int], pygame.Surface] = OrderedDict()
        self._coarse: dict[tuple[int, int], tuple[int, int, int]] = {}
        self._step = CHUNK / GEN
        self._nx = GEN + 2 * PAD
        # low-res sample centres, including one padded sample each side
        self._gx = (np.arange(self._nx, dtype=np.float32) - PAD) * self._step + self._step / 2
        self._grains = self._make_grains()
        # -- background generator -------------------------------------------
        # Chunks are built on a worker thread so no frame ever stalls waiting
        # for terrain. The frame draws whatever is ready and a flat colour
        # placeholder for the rest, and the worker fills the cache behind it.
        self._lock = threading.Lock()
        self._jobs: "queue.PriorityQueue" = queue.PriorityQueue()
        self._queued: set = set()
        self._margin = 3
        self._cam = (0.0, 0.0)          # latest camera centre (for stale jobs)
        self._stop = False
        self._worker = threading.Thread(target=self._worker_loop, daemon=True)
        self._worker.start()

    def _worker_loop(self) -> None:
        while not self._stop:
            try:
                _tier, _d2, cx, cy = self._jobs.get(timeout=0.25)
            except queue.Empty:
                continue
            key = (cx, cy)
            with self._lock:
                if key in self._cache:
                    self._queued.discard(key)
                    continue
                cam = self._cam
            midx = cx * CHUNK + CHUNK / 2.0
            midy = cy * CHUNK + CHUNK / 2.0
            if ((midx - cam[0]) ** 2 + (midy - cam[1]) ** 2) > 2400.0 ** 2:
                with self._lock:          # player moved on: drop the stale job
                    self._queued.discard(key)
                continue
            try:
                surf = self._generate(cx, cy)
            except Exception as exc:
                sys.stderr.write("KINGPIN chunk %r failed: %r\n" % (key, exc))
                surf = None
            with self._lock:
                self._queued.discard(key)
                if surf is not None:
                    self._cache[key] = surf
                    self._cache.move_to_end(key)
                    while len(self._cache) > self.max_cached:
                        self._cache.popitem(last=False)

    def request(self, cx: int, cy: int, d2: float = 0.0, tier: int = 0) -> bool:
        """Ask the worker to build a chunk (no-op if cached or already queued).

        TIER IS THE PRIORITY: 0 = on screen right now, 1 = the near margin the
        player is walking toward, 2 = background (farmer-tilled tiles nobody is
        watching). On-screen ground is always built first.
        """
        key = (cx, cy)
        with self._lock:
            if key in self._cache or key in self._queued:
                return False
            self._queued.add(key)
        self._jobs.put((tier, d2, cx, cy))
        return True

    def get(self, cx: int, cy: int):
        """The finished chunk surface, or None if not built yet (never builds)."""
        key = (cx, cy)
        with self._lock:
            surf = self._cache.get(key)
            if surf is not None:
                self._cache.move_to_end(key)
            return surf

    # -- full-res grain -----------------------------------------------------
    def _make_grains(self) -> list[pygame.Surface]:
        """Subtle multiplicative grain textures (plus flips) chosen per chunk."""
        variants: list[pygame.Surface] = []
        for i in range(4):
            rng = np.random.default_rng(self.world.seed + 1000 + i)
            base = rng.integers(0, 256, size=(GRAIN, GRAIN), dtype=np.uint8)
            vals = (228 + (base % 28)).astype(np.uint8)  # 228..255 -> ~0.89..1.0
            arr = np.repeat(vals[:, :, None], 3, axis=2)
            surf = pygame.surfarray.make_surface(arr.swapaxes(0, 1))
            variants.append(surf)
            variants.append(pygame.transform.flip(surf, True, False))
        return variants

    # -- chunk generation ---------------------------------------------------
    def chunk_surface(self, cx: int, cy: int) -> pygame.Surface:
        surf = self.get(cx, cy)
        if surf is not None:
            return surf
        surf = self._generate(cx, cy)
        with self._lock:
            self._cache[(cx, cy)] = surf
            self._cache.move_to_end((cx, cy))
            while len(self._cache) > self.max_cached:
                self._cache.popitem(last=False)
        return surf

    def _generate(self, cx: int, cy: int) -> pygame.Surface:
        seed = self.world.seed
        X, Y = np.meshgrid(cx * CHUNK + self._gx, cy * CHUNK + self._gx)

        climate = self.world.temperature(X, Y)
        hum = self.world.humidity(X, Y)
        warp = (climate - 0.5) * 260.0
        clump = fbm((X + warp) * 0.018, (Y + warp) * 0.018, seed + 2, octaves=2)

        dark = biomes.blend_array("dark", climate, hum)
        lite = biomes.blend_array("lite", climate, hum)
        # THE SECOND RING: bare grey rock over what the climate would have
        # painted.  The blend is smooth at the border, so the first ring keeps
        # exactly the country it always had.
        _barren = biomes.barren_factor_array(X, Y)[..., None]
        if float(np.max(_barren)) > 0.0:
            _bd, _bl = biomes.barren_colors()
            _bd = np.array(_bd, np.float32)
            _bl = np.array(_bl, np.float32)
            dark = dark * (1.0 - _barren) + _bd * _barren
            lite = lite * (1.0 - _barren) + _bl * _barren
        _trop = biomes.tropics_factor_array(X, Y)[..., None]
        if float(np.max(_trop)) > 0.0:
            _td, _tl = biomes.tropics_colors()
            _td = np.array(_td, np.float32)
            _tl = np.array(_tl, np.float32)
            dark = dark * (1.0 - _trop) + _td * _trop
            lite = lite * (1.0 - _trop) + _tl * _trop
        _flower = biomes.flower_flats_factor_array(X, Y)[..., None]
        if float(np.max(_flower)) > 0.0:
            _fd, _fl = biomes.flower_colors()
            _fd = np.array(_fd, np.float32)
            _fl = np.array(_fl, np.float32)
            dark = dark * (1.0 - _flower) + _fd * _flower
            lite = lite * (1.0 - _flower) + _fl * _flower
        _black = biomes.black_forest_factor_array(X, Y)[..., None]
        if float(np.max(_black)) > 0.0:
            _kd, _kl = biomes.black_colors()
            _kd = np.array(_kd, np.float32)
            _kl = np.array(_kl, np.float32)
            dark = dark * (1.0 - _black) + _kd * _black
            lite = lite * (1.0 - _black) + _kl * _black
        mixv = np.clip(0.44 + 0.56 * clump, 0.0, 1.0)[..., None]
        col = dark * (1.0 - mixv) + lite * mixv
        col = col * (0.90 + 0.18 * clump)[..., None]

        # THE SHORES: the map is land inside the 45 km box, ringed by the sea
        # on all four sides.  Inland chunks (most of them) skip the shore noise
        # entirely by a bounding-box test; only rim chunks sample it, on the
        # same coarse grid as the climate.
        _x0, _x1 = cx * CHUNK, cx * CHUNK + CHUNK
        _y0, _y1 = cy * CHUNK, cy * CHUNK + CHUNK
        _edge_reach = SHORE_NOISE + SAND_W
        _rim = (_x1 > LAND_HALF - _edge_reach or _x0 < -LAND_HALF + _edge_reach
                or _y1 > LAND_HALF - _edge_reach or _y0 < -LAND_HALF + _edge_reach)
        if _rim:
            _sd = np.asarray(shore_dist(X, Y, seed), np.float32)
            _ocean = _sd <= 0.0
            _sand = (~_ocean) & (_sd < SAND_W)
        else:
            _ocean = np.zeros(X.shape, bool)
            _sand = np.zeros(X.shape, bool)
        if _ocean.any():
            # THE SEA FLOOR IS THE SAME SAND AS THE BEACH. The water is a
            # strong blue overlay painted later, over this sand and the algae
            # on it -- so the sea reads as shallow water, not flat blue.
            _sd = (0.92 + 0.14 * np.sin(X * 0.05 + Y * 0.03 + seed * 0.7))[..., None]
            col[_ocean] = (SAND[None, None, :] * _sd)[_ocean]
        if _sand.any():
            _sv = (0.93 + 0.12 * np.sin(X * 0.05 + Y * 0.03 + seed * 0.5))[..., None]
            col[_sand] = (SAND[None, None, :] * _sv)[_sand]

        # Player-made soil edits are painted as CRISP TILES below, after the
        # colour field is scaled.  The old soft blobs bled a whole plot into
        # its neighbours; in the first-person view that read as a tile being
        # tilled from one angle and not another.  A worked square is a square.
        np.clip(col, 0, 255, out=col)
        small = pygame.surfarray.make_surface(col.astype(np.uint8).swapaxes(0, 1))
        big = pygame.transform.smoothscale(small, (self._nx * int(self._step),
                                                   self._nx * int(self._step)))
        surf = big.subsurface(pygame.Rect(int(self._step), int(self._step), CHUNK, CHUNK))

        # crisp per-pixel grain, chosen per chunk so it does not phase-align
        h = (cx * 73856093) ^ (cy * 19349663) ^ seed
        grain = self._grains[(h & 0x7FFFFFFF) % len(self._grains)]
        surf.blit(grain, (0, 0), special_flags=pygame.BLEND_MULT)
        sc = getattr(self, "scatter", None)
        if sc is not None:                  # grass is baked in, generated once
            sc.render_into(surf, cx, cy)
        self._draw_algae(surf, cx, cy)
        self._draw_roads(surf, cx, cy)
        # ...AND THE PLAYER'S OWN WORK, PAINTED CRISP. Everything above is
        # computed on a coarse grid and smooth-scaled, which nobody notices in
        # noise -- but it turned a freshly tilled tile into a blur, because the
        # soil is the one sharp thing on the ground. So the worked tiles are
        # laid on again at full resolution, after the scaling.
        ox, oy = cx * CHUNK, cy * CHUNK
        for (ptx, pty), plot in self.world.plots_in_tile_range(
                ox // TILE - 1, oy // TILE - 1,
                (ox + CHUNK) // TILE + 1, (oy + CHUNK) // TILE + 1):
            sx = ptx * TILE - ox + TILE // 2
            sy = pty * TILE - oy + TILE // 2
            if not (-TILE <= sx <= CHUNK + TILE and -TILE <= sy <= CHUNK + TILE):
                continue
            if plot.kind in _PLANTED:
                base, edge = (86, 62, 40), (58, 40, 26)
            else:
                base, edge = (134, 106, 70), (104, 80, 52)
            r = pygame.Rect(sx - TILE // 2 + 2, sy - TILE // 2 + 2,
                            TILE - 4, TILE - 4)
            pygame.draw.rect(surf, edge, r.inflate(2, 2), border_radius=6)
            pygame.draw.rect(surf, base, r, border_radius=6)
            # a few furrows, so dug earth reads as dug
            for k in range(3):
                yy = r.top + 5 + k * max(3, (r.h - 10) // 3)
                pygame.draw.line(surf, edge, (r.left + 3, yy), (r.right - 3, yy), 1)
        # THE WATER ITSELF: a strong blue overlay over the sea floor (the sand
        # and the algae on it), following the shore. Painted last so it tints
        # everything in the sea and nothing on the land.  The coarse shore
        # mask from above is upscaled nearest-neighbour (the shore is a
        # ~300 px feature, so per-pixel noise buys nothing).
        if _ocean.any():
            _step_i = int(self._step)
            _rep = np.repeat(np.repeat(_ocean.astype(np.uint8), _step_i, axis=0),
                             _step_i, axis=1)
            _off = PAD * _step_i
            _sea = _rep[_off:_off + CHUNK, _off:_off + CHUNK] > 0
        else:
            _sea = np.zeros((CHUNK, CHUNK), bool)
        if _sea.any():
            _ov = np.zeros((CHUNK, CHUNK, 4), np.uint8)
            _ov[..., 0] = WATER[0]
            _ov[..., 1] = WATER[1]
            _ov[..., 2] = WATER[2]
            _ov[..., 3] = np.where(_sea, WATER_ALPHA, 0)
            _ovs = pygame.image.frombuffer(_ov.tobytes(), (CHUNK, CHUNK), "RGBA")
            surf.blit(_ovs, (0, 0))
        return surf

    def _stone(self, surf, x, y, rng, dense=False):
        r = rng.randint(3, 7) if not dense else rng.randint(4, 9)
        shade = rng.randint(118, 172)
        pygame.draw.ellipse(surf, (shade, shade - 8, shade - 18),
                            (x - r, y - r * 0.7, r * 2, r * 1.4))
        pygame.draw.ellipse(surf, (shade + 42, shade + 36, shade + 24),
                            (x - r * 0.5, y - r * 0.4, r, r * 0.8))

    def _draw_algae(self, surf, cx, cy):
        """Bright green algae on the sea floor: scatter-like tufts, but much
        less frequent, and only where there is water."""
        seed = self.world.seed
        rng = random.Random((cx * 73856093) ^ (cy * 19349663) ^ seed)
        for _ in range(9):
            x = rng.randint(0, CHUNK - 4)
            y = rng.randint(0, CHUNK - 6)
            wx = cx * CHUNK + x
            wy = cy * CHUNK + y
            if is_deep_inland(wx, wy) or not is_water(wx, wy, seed):
                continue                # only out in the ocean
            for k in range(rng.randint(2, 3)):
                yy = y + k * 3
                if yy < CHUNK - 3:
                    pygame.draw.line(surf, ALGAE,
                                     (x + (k & 1), yy), (x + 2 + (k & 1), yy + 2), 1)

    def _draw_roads(self, surf, cx, cy):
        """Road/plaza stones, pre-baked per village and looked up by chunk."""
        vill = getattr(self, "villages_v", None)
        if vill is None:
            return
        ox, oy = cx * CHUNK, cy * CHUNK
        nearby = vill.visible(ox - 220.0, oy - 220.0, CHUNK + 440, CHUNK + 440)
        for v in nearby:
            for (x, y, r, shade) in v.stone_chunks().get((cx, cy), ()):
                sx, sy = x - ox, y - oy
                pygame.draw.ellipse(surf, (shade, shade - 8, shade - 18),
                                    (sx - r, sy - r * 0.7, r * 2, r * 1.4))
                pygame.draw.ellipse(surf, (shade + 42, shade + 36, shade + 24),
                                    (sx - r * 0.5, sy - r * 0.4, r, r * 0.8))

    def _coarse_color(self, cx: int, cy: int) -> tuple[int, int, int]:
        """Cheap plausible fill for a not-yet-generated chunk (no black pops).
        The ocean and the beach get their REAL colour even before the chunk is
        built, so the sea is never a black or green gap under the ship."""
        cached = self._coarse.get((cx, cy))
        if cached is not None:
            return cached
        mx = cx * CHUNK + CHUNK / 2.0
        my = cy * CHUNK + CHUNK / 2.0
        _d = float(shore_dist(mx, my, self.world.seed))
        if _d <= 0.0:
            col = tuple(int(v) for v in WATER)
        elif _d < SAND_W:
            col = tuple(int(v) for v in SAND)
        else:
            t = float(self.world.temperature(np.float32(mx), np.float32(my)))
            h = float(self.world.humidity(np.float32(mx), np.float32(my)))
            dark, lite, _spec, _dens = biomes.mix(t, h)
            if biomes.is_barren(mx, my):
                dark, lite = biomes.barren_colors()
            elif biomes.is_tropics(mx, my):
                dark, lite = biomes.tropics_colors()
            elif biomes.is_flower_flats(mx, my):
                dark, lite = biomes.flower_colors()
            elif biomes.is_black_forest(mx, my):
                dark, lite = biomes.black_colors()
            col = (int((dark[0] + lite[0]) * 0.5),
                   int((dark[1] + lite[1]) * 0.5),
                   int((dark[2] + lite[2]) * 0.5))
        self._coarse[(cx, cy)] = col
        return col

    def invalidate_tile(self, tx: int, ty: int,
                        immediate: bool = True) -> None:
        """Rebuild exactly the ground that just changed.

        IMMEDIATE IS FOR THE PLAYER. Building the chunk here, in the frame that
        changed it, is what stops the screen falling back to a coarse blur when
        a man digs a tile -- and for the handful of tiles a player touches it is
        nothing.

        IT IS NOT FOR THE FARMERS. A hundred and sixty of them till, water,
        plant and reap, and every action invalidates a tile: 32 chunk rebuilds
        a second, and _generate is a full 256x256 chunk of fbm, temperature,
        humidity and numpy clip -- ALL OF IT INSIDE A FRAME. That is where the
        frame went. Their ground is queued to the worker thread instead, which
        is what the thread is for, and nobody is watching the field they are
        standing in.
        """
        self._version = getattr(self, "_version", 0) + 1   # so the layer re-composes
        cx = (tx * TILE) // CHUNK
        cy = (ty * TILE) // CHUNK
        pxc = tx * TILE + TILE / 2.0
        pyc = ty * TILE + TILE / 2.0
        radius = TILE * 0.95
        touched = []
        for ox in (-1, 0, 1):
            for oy in (-1, 0, 1):
                kx, ky = cx + ox, cy + oy
                left, top = kx * CHUNK, ky * CHUNK
                nx = min(max(pxc, left), left + CHUNK)
                ny = min(max(pyc, top), top + CHUNK)
                if (nx - pxc) ** 2 + (ny - pyc) ** 2 <= radius * radius:
                    touched.append((kx, ky))
        for key in touched:
            self._cache.pop(key, None)
            self._coarse.pop(key, None)
        if not immediate:
            # the worker thread will rebuild these; the frame keeps its time.
            # TIER 2: these are the fields the farmers are standing in, and
            # nobody is watching -- on-screen ground always jumps the queue.
            for key in touched:
                if key in self._queued:
                    continue
                self._queued.add(key)
                self._jobs.put((2, 0.0, key[0], key[1]))
            sc = getattr(self, "scatter", None)
            if sc is not None:
                sc.invalidate_tile(tx, ty)
            return
        for key in touched:                     # built now, not queued
            try:
                surf = self._generate(key[0], key[1])
            except Exception:
                continue
            with self._lock:
                self._cache[key] = surf
                self._cache.move_to_end(key)
        sc = getattr(self, "scatter", None)
        if sc is not None:
            sc.invalidate_tile(tx, ty)

    def refresh_around(self, x: float, y: float, vw: int, vh: int) -> None:
        """Build the ground under the player NOW -- for loading a save, when
        every worked tile in the world has just changed at once."""
        self._version = getattr(self, "_version", 0) + 1
        self._cache.clear()
        self._coarse.clear()
        for cx, cy in self.visible_chunks(x - vw / 2.0, y - vh / 2.0, vw, vh):
            with self._lock:
                try:
                    self._cache[(cx, cy)] = self._generate(cx, cy)
                except Exception:
                    pass

    # -- visibility / streaming --------------------------------------------
    def visible_chunks(self, cam_x: float, cam_y: float, vw: int, vh: int,
                       margin: int = 0):
        m = margin * CHUNK
        x0 = int(math.floor((cam_x - m) / CHUNK))
        y0 = int(math.floor((cam_y - m) / CHUNK))
        x1 = int(math.floor((cam_x + vw + m) / CHUNK))
        y1 = int(math.floor((cam_y + vh + m) / CHUNK))
        center = ((cam_x + vw / 2) / CHUNK, (cam_y + vh / 2) / CHUNK)
        chunks = [(cx, cy) for cy in range(y0, y1 + 1) for cx in range(x0, x1 + 1)]
        chunks.sort(key=lambda c: (c[0] - center[0]) ** 2 + (c[1] - center[1]) ** 2)
        return chunks

    def ensure_visible(self, cam_x: float, cam_y: float, vw: int, vh: int,
                       margin: int = 2) -> None:
        """Generate every chunk in view (plus a margin) before it is drawn,
        so nothing ever pops in or shows a placeholder."""
        for cx, cy in self.visible_chunks(cam_x, cam_y, vw, vh, margin=margin):
            if (cx, cy) not in self._cache:
                self.chunk_surface(cx, cy)

    def update(self, budget: int, cam_x: float, cam_y: float, vw: int, vh: int,
               margin: int = 3) -> int:
        """Queue up to ``budget`` missing chunks for the worker, ON SCREEN FIRST.

        Whatever the player is looking at (tier 0) is queued before the near
        ring he might walk into (tier 1), so a fast pan or march never shows a
        coarse blur while the worker is busy three chunks ahead of him."""
        ccx = cam_x + vw / 2.0
        ccy = cam_y + vh / 2.0
        with self._lock:
            self._cam = (ccx, ccy)
            if len(self._queued) > 80:         # worker is behind: stop adding
                return 0

            def _gap(c):
                dx = c[0] * CHUNK + CHUNK / 2.0 - ccx
                dy = c[1] * CHUNK + CHUNK / 2.0 - ccy
                return dx * dx + dy * dy

            onscreen = [c for c in self.visible_chunks(cam_x, cam_y, vw, vh, margin=0)
                        if c not in self._cache and c not in self._queued]
            onscreen.sort(key=_gap)
            ring = [c for c in self.visible_chunks(cam_x, cam_y, vw, vh, margin=margin)
                    if c not in self._cache and c not in self._queued]
            _ons = set(onscreen)
            ring = [c for c in ring if c not in _ons]
            ring.sort(key=_gap)
            self._margin = margin
        _n = 0
        for cx, cy in onscreen[:budget]:
            if self.request(cx, cy, 0.0, 0):
                _n += 1
        for cx, cy in ring[:max(0, budget - _n)]:
            if self.request(cx, cy, 0.0, 1):
                _n += 1
        return _n

    def draw(self, screen: pygame.Surface, cam_x: float, cam_y: float,
             vw: int, vh: int) -> None:
        for cx, cy in self.visible_chunks(cam_x, cam_y, vw, vh):
            sx = int(round(cx * CHUNK - cam_x))
            sy = int(round(cy * CHUNK - cam_y))
            surf = self.get(cx, cy)
            if surf is None:
                # ON SCREEN MEANS BUILT NOW, in this very frame, before
                # anything else draws. The StaticLayer bakes this into its
                # cached region, so a coarse placeholder left here would sit
                # on screen for as long as the region is reused -- the
                # "sprint and the ground never fills in" bug. The worker only
                # ever builds the ring ahead of the camera.
                try:
                    surf = self.chunk_surface(cx, cy)
                except Exception:
                    surf = None
            if surf is None:
                screen.fill(self._coarse_color(cx, cy), (sx, sy, CHUNK, CHUNK))
                self.request(cx, cy, 0.0, 0)     # last resort, if generation failed
            else:
                screen.blit(surf, (sx, sy))


class StaticLayer:
    """The ground and everything scattered on it, composed ONCE per region.

    Nothing down there moves, so re-blitting twenty chunks a frame to produce
    the same picture was pure waste. Composed for a region half a screen larger
    than the view, blitted as one surface, recomposed only when the player
    walks out of that region.
    """

    def __init__(self, ground, scatter, margin: float = 0.5) -> None:
        self.ground = ground
        self.scatter = scatter
        self.margin = margin
        self.rect = None
        self.surf = None
        self.version = None
        # MORE THAN ONE REGION KEPT. One cached region meant that walking out
        # of it recomposed the ground and the scatter from scratch -- which is
        # the hitch you feel when you come somewhere new, the camp gate most of
        # all, because every region round it is new.
        self.keep = 1
        self._regions = {}

    def warm(self, x: float, y: float, vw: float, vh: float) -> None:
        """COMPOSE A REGION NOW, so walking into it does not cost a frame."""
        m_x = int(vw * self.margin)
        m_y = int(vh * self.margin)
        need = pygame.Rect(int(x) - m_x, int(y) - m_y, int(vw) + 2 * m_x,
                           int(vh) + 2 * m_y)
        key = (need.x, need.y, need.w, need.h)
        if key in self._regions:
            return
        surf = pygame.Surface((need.w, need.h))
        self.ground.draw(surf, need.x, need.y, need.w, need.h)
        self.scatter.draw(surf, need.x, need.y, need.w, need.h)
        # ...and make it the live region, so the frame it is for is free
        self.surf = surf
        self.rect = need
        self.version = getattr(self.ground, "_version", 0)

    def draw(self, screen, cam_x, cam_y, vw, vh, statics_fn=None,
             entity_band=None) -> None:
        m_x = int(vw * self.margin)
        m_y = int(vh * self.margin)
        need = pygame.Rect(int(cam_x) - m_x, int(cam_y) - m_y,
                           vw + 2 * m_x, vh + 2 * m_y)
        ver = getattr(self.ground, "_version", 0)
        if (self.rect is None or self.version != ver
                or not self.rect.contains(pygame.Rect(int(cam_x), int(cam_y), vw, vh))):
            if self.surf is None or self.surf.get_size() != (need.w, need.h):
                self.surf = pygame.Surface((need.w, need.h))
            self.rect = need
            self.version = ver
            self.ground.draw(self.surf, need.x, need.y, need.w, need.h)
            self.scatter.draw(self.surf, need.x, need.y, need.w, need.h)
        screen.blit(self.surf, (self.rect.x - cam_x, self.rect.y - cam_y))


class Scatter:
    """Deterministic grass tufts / flowers / pebbles drawn over the ground."""

    def __init__(self, seed: int = 20240501, world: "World | None" = None) -> None:
        self.seed = seed
        self.world = world
        self.tufts: list[pygame.Surface] = []
        self.flowers: list[pygame.Surface] = []
        self.pebbles: list[pygame.Surface] = []
        self.snow: list[pygame.Surface] = []
        self.sand: list[pygame.Surface] = []
        self.rocks: list[pygame.Surface] = []
        self.black: list[pygame.Surface] = []
        self._surf: dict = {}          # scatter cell -> (snow factor, sand factor)
        self._chunks: dict = {}
        self._order: list = []
        self._build_sprites()

    def _build_sprites(self) -> None:
        rng = random.Random(self.seed * 7919)
        tuft_colors = [
            (58, 96, 44), (76, 120, 50), (94, 136, 58),
            (48, 84, 38), (110, 146, 66), (66, 104, 46),
        ]
        for i in range(14):
            w, h = rng.randint(9, 17), rng.randint(9, 17)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            pygame.draw.ellipse(surf, (24, 42, 22, 55), (w * 0.12, h - 4, w * 0.76, 4))
            color = tuft_colors[i % len(tuft_colors)]
            for _ in range(rng.randint(4, 8)):
                bx = w * 0.5 + (rng.random() - 0.5) * w * 0.55
                tx = bx + (rng.random() - 0.5) * 5
                ty = h * (0.10 + rng.random() * 0.38)
                pygame.draw.line(surf, color, (bx, h - 2), (tx, ty), 1)
            self.tufts.append(surf)

        for color in [(236, 236, 220), (244, 214, 96), (216, 128, 180), (230, 150, 120)]:
            w, h = 8, 10
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            pygame.draw.line(surf, (70, 110, 48), (w // 2, h - 1), (w // 2, 4), 1)
            pygame.draw.circle(surf, color, (w // 2, 4), 2)
            self.flowers.append(surf)

        for i in range(3):
            w = h = rng.randint(5, 8)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            shade = 118 + i * 20
            pygame.draw.ellipse(surf, (shade, shade, shade + 8), (0, 2, w, h - 2))
            pygame.draw.ellipse(surf, (shade + 30, shade + 30, shade + 34),
                                (1, 2, w * 0.5, (h - 2) * 0.5))
            self.pebbles.append(surf)

        for _ in range(7):                          # snow mounds
            w, h = rng.randint(12, 22), rng.randint(7, 12)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            pygame.draw.ellipse(surf, (196, 206, 222, 120), (0, h * 0.3, w, h * 0.7))
            pygame.draw.ellipse(surf, (233, 240, 250), (1, h * 0.14, w - 2, h * 0.62))
            pygame.draw.ellipse(surf, (250, 252, 255), (2, h * 0.08, w * 0.6, h * 0.42))
            self.snow.append(surf)

        for _ in range(6):                          # sand grains / grit
            w = h = rng.randint(4, 8)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            tan = 196 + rng.randint(0, 40)
            pygame.draw.ellipse(surf, (tan, tan - 26, tan - 82), (0, 1, w, h - 1))
            pygame.draw.ellipse(surf, (min(255, tan + 22), tan - 6, tan - 54),
                                (1, 1, w * 0.5, (h - 1) * 0.5))
            self.sand.append(surf)
        for _ in range(10):                         # barren-rock rubble
            w, h = rng.randint(6, 15), rng.randint(5, 11)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            base = rng.randint(86, 132)
            pygame.draw.ellipse(surf, (base - 34, base - 34, base - 30),
                                (0, h * 0.35, w, h * 0.65))
            pygame.draw.polygon(surf, (base, base, base - 4),
                                [(1, h * 0.7), (w * 0.18, h * 0.22),
                                 (w * 0.55, h * 0.10), (w * 0.86, h * 0.36),
                                 (w - 1, h * 0.72)])
            pygame.draw.line(surf, (min(255, base + 30),) * 3,
                             (w * 0.24, h * 0.36), (w * 0.52, h * 0.24), 1)
            self.rocks.append(surf)
        for _ in range(8):                         # black-forest litter
            w, h = rng.randint(5, 14), rng.randint(4, 10)
            surf = pygame.Surface((w, h), pygame.SRCALPHA)
            shade = rng.randint(28, 54)
            pygame.draw.ellipse(surf, (shade, shade - 2, shade + 2),
                                (0, h * 0.35, w, h * 0.65))
            pygame.draw.polygon(surf, (shade + 14, shade + 10, shade + 18),
                                [(1, h * 0.7), (w * 0.25, h * 0.15),
                                 (w * 0.75, h * 0.25), (w - 1, h * 0.7)])
            self.black.append(surf)

    def _rand(self, cx: int, cy: int, i: int, salt: int) -> float:
        h = (cx * 73856093) ^ (cy * 19349663) ^ (i * 83492791) \
            ^ (salt * 2654435761) ^ (self.seed * 40503)
        h &= 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        h ^= h >> 16
        return (h & 0xFFFFFF) / 0x1000000

    def invalidate_tile(self, tx: int, ty: int) -> None:
        pass

    def render_into(self, surf: pygame.Surface, ccx: int, ccy: int) -> None:
        """Bake this chunk's grass/flower/pebble sprites into a ground chunk."""
        cell = SCATTER_CELL
        ox, oy = ccx * CHUNK, ccy * CHUNK
        x0 = int(math.floor(ox / cell))
        y0 = int(math.floor(oy / cell))
        x1 = int(math.floor((ox + CHUNK) / cell))
        y1 = int(math.floor((oy + CHUNK) / cell))
        n_tufts = len(self.tufts)
        if self.world is not None:
            # One vectorised biome lookup for the whole block (instead of a
            # scalar fBm call per cell), cached per cell.
            need = [(cx, cy) for cy in range(y0, y1 + 1)
                    for cx in range(x0, x1 + 1) if (cx, cy) not in self._surf]
            if need:
                if len(self._surf) > 200000:
                    self._surf.clear()
                cxs = np.array([(cx + 0.5) * cell for cx, _cy in need], np.float32)
                cys = np.array([(cy + 0.5) * cell for _cx, cy in need], np.float32)
                tt = self.world.temperature(cxs, cys)
                hh = self.world.humidity(cxs, cys)
                sf = biomes.snow_factor_array(tt, hh)
                df = biomes.sand_factor_array(tt, hh)
                bf = biomes.barren_factor_array(cxs, cys)
                kf = biomes.black_forest_factor_array(cxs, cys)
                for i, key in enumerate(need):
                    self._surf[key] = (float(sf[i]), float(df[i]), float(bf[i]),
                                       float(kf[i]))
        tilled: set = set()
        if self.world is not None:
            # ONLY THE TILES THIS CHUNK CAN TOUCH. This walked EVERY PLOT IN
            # THE WORLD -- plot_keys() across two hundred kilometres -- and
            # inserted a 3x3 neighbourhood for every one of them, so a single
            # chunk of ground performed hundreds of thousands of set inserts to
            # answer a question about itself. Every tuft it is placing lies
            # inside this chunk, so the only plots that can matter are the ones
            # beside it.
            plot_at = self.world.plot_at
            tx0 = int(math.floor(ox / TILE)) - 1
            tx1 = int(math.floor((ox + CHUNK) / TILE)) + 1
            ty0 = int(math.floor(oy / TILE)) - 1
            ty1 = int(math.floor((oy + CHUNK) / TILE)) + 1
            for ttx in range(tx0, tx1 + 1):
                for tty in range(ty0, ty1 + 1):
                    if plot_at(ttx, tty) is not None:
                        for dx in (-1, 0, 1):
                            for dy in (-1, 0, 1):
                                tilled.add((ttx + dx, tty + dy))
        blit = surf.blit
        for cy in range(y0, y1 + 1):
            for cx in range(x0, x1 + 1):
                snowf, sandf, barrenf, blackf = self._surf.get(
                    (cx, cy), (0.0, 0.0, 0.0, 0.0))
                count = 1 + int(self._rand(cx, cy, 0, 1) * 2.6)
                for i in range(count):
                    wx = (cx + self._rand(cx, cy, i, 2)) * cell
                    wy = (cy + self._rand(cx, cy, i, 3)) * cell
                    if not is_deep_inland(wx, wy) and is_water(wx, wy, self.seed):
                        continue        # the ocean grows seaweed, not grass
                    if tilled:
                        ttx = int(math.floor(wx / TILE))
                        tty = int(math.floor(wy / TILE))
                        if (ttx, tty) in tilled:
                            continue
                    pick = self._rand(cx, cy, i, 4)
                    if blackf > 0.5:
                        sprite = self.black[int(self._rand(cx, cy, i, 5)
                                                * len(self.black))]
                    elif barrenf > 0.5:
                        # BARREN ROCKS: rubble and boulders, not a blade of grass.
                        sprite = self.rocks[int(self._rand(cx, cy, i, 5)
                                                * len(self.rocks))]
                    elif pick < snowf:
                        if self._rand(cx, cy, i, 7) < 0.78:
                            sprite = self.snow[int(self._rand(cx, cy, i, 5)
                                                   * len(self.snow))]
                        else:
                            sprite = self.pebbles[int(self._rand(cx, cy, i, 5)
                                                      * len(self.pebbles))]
                    elif pick < snowf + sandf:
                        if self._rand(cx, cy, i, 7) < 0.72:
                            sprite = self.sand[int(self._rand(cx, cy, i, 5)
                                                   * len(self.sand))]
                        else:
                            sprite = self.pebbles[int(self._rand(cx, cy, i, 5)
                                                      * len(self.pebbles))]
                    elif pick < 0.72:
                        sprite = self.tufts[int(self._rand(cx, cy, i, 5) * n_tufts)]
                    elif pick < 0.87:
                        sprite = self.flowers[int(self._rand(cx, cy, i, 5)
                                                  * len(self.flowers))]
                    elif pick < 0.96:
                        sprite = self.pebbles[int(self._rand(cx, cy, i, 5)
                                                  * len(self.pebbles))]
                    else:
                        sprite = self.tufts[int(self._rand(cx, cy, i, 6) * n_tufts)]
                    blit(sprite, (int(round(wx - ox - sprite.get_width() * 0.5)),
                                  int(round(wy - oy - sprite.get_height() * 0.9))))

    def draw(self, screen: pygame.Surface, cam_x: float, cam_y: float,
             vw: int, vh: int) -> None:
        pass
