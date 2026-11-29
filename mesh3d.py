"""mesh3d.py -- a tiny low-poly software renderer for the first-person view.

It is deliberately small: enough geometry to make trees, houses, workbenches
and held items read as objects in space, not painted cards.  It does not own
game state and it does not decide what is solid.

The near ground is still a textured image from view3d; this module adds the
world above it, depth-sorted far-to-near, with simple sun shading and fog.
"""

from __future__ import annotations

import math
import random

import numpy as np
import pygame

# Keep in step with view3d.  The internal frame is small; scaling up is the
# point.
IW, IH = 280, 158
FOCAL = IW / (2.0 * math.tan(math.radians(78.0) * 0.5))
NEAR = 18.0
DRAW_DIST = 5200.0
EYE_Z = 56.0

_SCALED_SPRITES = {}


def _scaled_sprite(image, dw, dh):
    """Cache nearest-neighbour sprite scaling.

    The 3D view scales hundreds of tiny scatter sprites every frame.  Pygame's
    transform.scale was being called for the same image/size repeatedly, which
    was pure waste; cache the result by image identity and target size.
    """
    key = (id(image), int(dw), int(dh))
    got = _SCALED_SPRITES.get(key)
    if got is not None:
        return got
    try:
        got = pygame.transform.scale(image, (int(dw), int(dh)))
    except Exception:
        return image
    if len(_SCALED_SPRITES) > 1024:
        _SCALED_SPRITES.clear()
    _SCALED_SPRITES[key] = got
    return got


_LIGHT = (-0.38, -0.42, 0.82)
_LLEN = math.sqrt(sum(v * v for v in _LIGHT))
_LIGHT = tuple(v / _LLEN for v in _LIGHT)


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _norm(v):
    n = math.sqrt(_dot(v, v))
    if n < 1e-8:
        return (0.0, 0.0, 1.0)
    return (v[0] / n, v[1] / n, v[2] / n)


def _rot_z(p, cx, cy, a):
    c, s = math.cos(a), math.sin(a)
    x, y = p[0] - cx, p[1] - cy
    return (cx + x * c - y * s, cy + x * s + y * c, p[2])


def _shade(color, normal, depth, night=False):
    d = abs(_dot(normal, _LIGHT))
    f = 0.60 + 0.48 * d
    r, g, b = color[:3]
    r, g, b = r * f, g * f, b * f
    if night:
        r, g, b = r * 0.58, g * 0.62, b * 0.72
    fog = max(0.0, min(0.66, (depth - 1200.0) / 5200.0))
    fr, fg, fb = (42, 48, 62) if night else (188, 194, 186)
    r = r * (1.0 - fog) + fr * fog
    g = g * (1.0 - fog) + fg * fog
    b = b * (1.0 - fog) + fb * fog
    return (max(0, min(255, int(r))),
            max(0, min(255, int(g))),
            max(0, min(255, int(b))))


def _box(cx, cy, z, w, d, h, color, rot=0.0):
    """Six quads, in world coordinates, with the base at z."""
    hw, hd = w * 0.5, d * 0.5
    b = [(-hw, -hd, 0.0), (hw, -hd, 0.0), (hw, hd, 0.0), (-hw, hd, 0.0)]
    t = [(x, y, h) for (x, y, _z) in b]
    pts = [(cx + x, cy + y, z + zz) for (x, y, zz) in b + t]
    if rot:
        pts = [_rot_z(p, cx, cy, rot) for p in pts]
    quads = [
        (0, 1, 2, 3), (7, 6, 5, 4),
        (0, 4, 5, 1), (1, 5, 6, 2),
        (2, 6, 7, 3), (3, 7, 4, 0),
    ]
    return [(tuple(pts[i] for i in q), color) for q in quads]


def _cylinder(cx, cy, z, r, h, sides, color, rot=0.0, top=True):
    out = []
    a0 = rot
    ring0 = []
    ring1 = []
    for i in range(sides):
        a = a0 + i * (2.0 * math.pi / sides)
        x, y = math.cos(a) * r, math.sin(a) * r
        ring0.append((cx + x, cy + y, z))
        ring1.append((cx + x, cy + y, z + h))
    for i in range(sides):
        j = (i + 1) % sides
        out.append(((ring0[i], ring0[j], ring1[j], ring1[i]), color))
    if top:
        out.append((tuple(reversed(ring1)), color))
    return out


def _octa(cx, cy, cz, rx, ry, rz, color):
    p = [(cx, cy, cz + rz), (cx + rx, cy, cz), (cx, cy + ry, cz),
         (cx - rx, cy, cz), (cx, cy - ry, cz), (cx, cy, cz - rz)]
    # 0 top, 1 east, 2 south, 3 west, 4 north, 5 bottom
    faces = ((0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 1),
             (5, 2, 1), (5, 3, 2), (5, 4, 3), (5, 1, 4))
    return [(tuple(p[i] for i in f), color) for f in faces]


def _cone(cx, cy, z, r, h, sides, color, rot=0.0):
    apex = (cx, cy, z + h)
    base = []
    for i in range(sides):
        a = rot + i * (2.0 * math.pi / sides)
        base.append((cx + math.cos(a) * r, cy + math.sin(a) * r, z))
    out = []
    for i in range(sides):
        out.append(((base[i], base[(i + 1) % sides], apex), color))
    out.append((tuple(reversed(base)), color))
    return out


def _roof(cx, cy, z, w, d, h, color, rot=0.0):
    hw, hd = w * 0.5, d * 0.5
    b = [(-hw, -hd, 0.0), (hw, -hd, 0.0), (hw, hd, 0.0), (-hw, hd, 0.0)]
    # a simple gabled roof: ridge runs along x
    ridge0 = (0.0, -hd, h)
    ridge1 = (0.0, hd, h)
    pts = [(cx + x, cy + y, z + zz) for (x, y, zz) in b]
    r0 = (cx + ridge0[0], cy + ridge0[1], z + ridge0[2])
    r1 = (cx + ridge1[0], cy + ridge1[1], z + ridge1[2])
    if rot:
        pts = [_rot_z(p, cx, cy, rot) for p in pts]
        r0 = _rot_z(r0, cx, cy, rot)
        r1 = _rot_z(r1, cx, cy, rot)
    return [
        ((pts[0], pts[1], r0), color),
        ((pts[2], pts[3], r1), color),
        ((pts[1], pts[2], r1, r0), color),
        ((pts[3], pts[0], r0, r1), color),
    ]


class Scene:
    """Projected geometry plus billboards, sorted far-to-near."""

    def __init__(self, fwd, right, up, ex, ey, night=False):
        self.fwd = fwd
        self.right = right
        self.up = up
        self.ex = float(ex)
        self.ey = float(ey)
        self.night = bool(night)
        self.ops = []
        self.ground_ops = []
        self.native_scatter = []

    def _cam(self, p):
        dx, dy, dz = p[0] - self.ex, p[1] - self.ey, p[2] - EYE_Z
        return (self.right[0] * dx + self.right[1] * dy + self.right[2] * dz,
                self.up[0] * dx + self.up[1] * dy + self.up[2] * dz,
                self.fwd[0] * dx + self.fwd[1] * dy + self.fwd[2] * dz)

    def _clip(self, pts):
        out = []
        for i in range(len(pts)):
            a, b = pts[i], pts[(i + 1) % len(pts)]
            ina, inb = a[2] >= NEAR, b[2] >= NEAR
            if ina:
                out.append(a)
            if ina != inb:
                t = (NEAR - a[2]) / (b[2] - a[2])
                out.append((a[0] + (b[0] - a[0]) * t,
                            a[1] + (b[1] - a[1]) * t, NEAR))
        return out

    def _project(self, p):
        if p[2] <= 0.01:
            return None
        # pygame's polygon path is unhappy with numpy scalars; keep the
        # projection in plain Python floats.
        return (float(IW * 0.5 + FOCAL * p[0] / p[2]),
                float(IH * 0.5 - FOCAL * p[1] / p[2]))

    def add_face(self, world_pts, color, ground=False, outline=None, layer=0):
        if len(world_pts) < 3:
            return
        # normal from the original world points
        n = _norm(_cross(_sub(world_pts[1], world_pts[0]),
                         _sub(world_pts[2], world_pts[0])))
        cam = [self._cam(p) for p in world_pts]
        cz = sum(p[2] for p in cam) / len(cam)
        if cz > DRAW_DIST or max(p[2] for p in cam) < NEAR:
            return
        cl = self._clip(cam)
        if len(cl) < 3:
            return
        pts = [self._project(p) for p in cl]
        pts = [p for p in pts if p is not None]
        if len(pts) < 3:
            return
        # skip degenerate slivers
        area = 0.0
        for i in range(len(pts)):
            x0, y0 = pts[i]
            x1, y1 = pts[(i + 1) % len(pts)]
            area += x0 * y1 - x1 * y0
        if abs(area) < 1.5:
            return
        # A face very close to the eye can project to enormous screen
        # coordinates.  pygame will grind on those; the visible part is just
        # a wall filling the frame, which the sky/ground already supplies.
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        if min(xs) > IW + 60 or max(xs) < -60 or \
                min(ys) > IH + 60 or max(ys) < -60:
            return
        if max(abs(v) for v in xs + ys) > 12000.0:
            return
        op = (cz, "face", pts, _shade(color, n, cz, self.night), outline)
        if ground:
            # Ground layers are drawn in explicit layers before depth:
            # natural terrain first, then exact worked tiles, then target.
            self.ground_ops.append((layer,) + op)
        else:
            self.ops.append(op)

    def add_shadow(self, x, y, rx, ry=None):
        # Actor/tree shadows were removed by request.  The ground contact
        # anchor is the sprite/tree base itself, not a separate dark polygon.
        return

    def add_sprite(self, image, x, y, world_h=50.0, ax=None, ay=None):
        # Use the full image bottom as the ground anchor.  Art-specific AY
        # values are torso anchors, not feet anchors, and made animals hover
        # or sink depending on the projected scale.
        return self.add_float_sprite(image, x, y, 0.0, world_h, ax,
                                     image.get_height())

    def add_float_sprite(self, image, x, y, z, world_h=50.0, ax=None, ay=None):
        base = self._cam((x, y, z))
        top = self._cam((x, y, z + world_h))
        if base[2] <= NEAR or top[2] <= NEAR:
            return
        sx = float(IW * 0.5 + FOCAL * base[0] / base[2])
        sy = float(IH * 0.5 - FOCAL * base[1] / base[2])
        tx = float(IW * 0.5 + FOCAL * top[0] / top[2])
        ty = float(IH * 0.5 - FOCAL * top[1] / top[2])
        sh = abs(sy - ty)
        if sh < 1.0 or base[2] > DRAW_DIST:
            return
        if ax is None:
            ax = image.get_width() * 0.5
        if ay is None:
            ay = image.get_height()
        scale = sh / float(max(1, image.get_height()))
        dw = max(1, int(image.get_width() * scale))
        dh = max(1, int(image.get_height() * scale))
        if sx < -dw or sx > IW + dw or sy < -dh or sy > IH + 80:
            return
        self.ops.append((base[2], "sprite", image, sx, sy, dw, dh,
                         ax * scale, ay * scale))

    @staticmethod
    def _draw_face_run(screen, ops):
        """Draw a run of already-projected faces.

        The optional native rasterizer receives exactly these screen-space
        triangles.  If it is unavailable, Pygame draws the same polygons.
        """
        if not ops:
            return
        try:
            import numpy as _np
            import native_raster as _nr
            tris = []
            for op in ops:
                if op[1] == "face":
                    pts, color = op[2], op[3]
                else:
                    pts, color = op[3], op[4]
                if len(pts) < 3:
                    continue
                r, g, b = float(color[0]), float(color[1]), float(color[2])
                p0 = (float(pts[0][0]), float(pts[0][1]))
                for i in range(1, len(pts) - 1):
                    p1 = (float(pts[i][0]), float(pts[i][1]))
                    p2 = (float(pts[i + 1][0]), float(pts[i + 1][1]))
                    tris.append(((p0[0], p0[1], r, g, b),
                                 (p1[0], p1[1], r, g, b),
                                 (p2[0], p2[1], r, g, b)))
            if tris and _nr.raster(screen, _np.asarray(tris, dtype=_np.float32)):
                # Outlines are rare and thin; keep them on the Pygame path.
                for op in ops:
                    if op[1] == "face":
                        outline = op[4]
                    else:
                        outline = op[5]
                    if outline is not None:
                        if op[1] == "face":
                            pygame.draw.polygon(screen, outline, op[2], 1)
                        else:
                            pygame.draw.polygon(screen, outline, op[3], 1)
                return
        except Exception:
            pass
        for op in ops:
            if op[1] == "face":
                _d, _k, pts, color, outline = op
                pygame.draw.polygon(screen, color, pts)
                if outline is not None:
                    pygame.draw.polygon(screen, outline, pts, 1)
            else:
                _layer, _d, _k, pts, color, outline = op
                pygame.draw.polygon(screen, color, pts)
                if outline is not None:
                    pygame.draw.polygon(screen, outline, pts, 1)

    def draw(self, screen, include_faces=True, include_sprites=True):
        # Worked ground is a surface under everything else, even when a
        # crop/character is at almost the same depth.
        self.ground_ops.sort(key=lambda op: (op[0], -op[1]))
        self._draw_face_run(screen, self.ground_ops)
        if self.native_scatter:
            try:
                import native_raster as _nr
                _nr.raster_scatter(screen, self, self.native_scatter)
            except Exception:
                pass
        self.ops.sort(key=lambda op: op[0], reverse=True)
        run = []
        for op in self.ops:
            if op[1] == "face":
                if include_faces:
                    run.append(op)
                continue
            if not include_sprites:
                continue
            if run:
                self._draw_face_run(screen, run)
                run = []
            _d, _k, image, sx, sy, dw, dh, ax, ay = op
            try:
                pic = _scaled_sprite(image, dw, dh)
                screen.blit(pic, (int(sx - ax), int(sy - ay)))
            except Exception:
                pass
        if run:
            self._draw_face_run(screen, run)


# ---------------------------------------------------------------------------
# world geometry
# ---------------------------------------------------------------------------
def _cache(g):
    c = getattr(g, "_v3_mesh_cache", None)
    if not isinstance(c, dict):
        c = g._v3_mesh_cache = {}
    return c


def _add_faces(scene, faces):
    for pts, color in faces:
        scene.add_face(pts, color)


def _tree_faces(t):
    x, y = float(t.x), float(t.y)
    if getattr(t, "felled", False):
        return _cylinder(x, y, 0.0, max(3.0, t.canopy_r * 0.10),
                          max(8.0, t.canopy_r * 0.25), 6, (112, 82, 52))
    r = max(8.0, float(getattr(t, "canopy_r", 20.0)))
    h = max(84.0, r * 4.30)
    species = getattr(t, "species", "broadleaf")
    rng = random.Random(int(x * 17 + y * 31) & 0xFFFFFFFF)
    trunk_r = max(2.8, r * 0.075)
    trunk_h = h * 0.62
    if species == "cactus":
        green = (46, 112, 58)
        dark = (28, 74, 42)
        faces = _box(x, y, 0.0, trunk_r * 1.8, trunk_r * 1.8, trunk_h * 1.10, green)
        for k in range(3):
            ang = k * 2.0 * math.pi / 3.0 + 0.4
            ox, oy = math.cos(ang) * trunk_r * 1.7, math.sin(ang) * trunk_r * 1.7
            faces += _box(x + ox, y + oy, trunk_h * 0.35,
                          trunk_r * 0.9, trunk_r * 0.9, trunk_h * 0.55, dark, ang)
        return faces
    if species in ("palm", "banana_palm", "cocoa_palm"):
        wood = (112, 82, 52) if species != "blackwood" else (50, 40, 34)
        faces = _cylinder(x, y, 0.0, trunk_r, h * 0.86, 6, wood)
        leaf = (50, 118, 54) if species != "cocoa_palm" else (62, 88, 46)
        for k in range(7):
            a = k * (2.0 * math.pi / 7.0) + 0.3
            lx, ly = x + math.cos(a) * r * 0.45, y + math.sin(a) * r * 0.45
            ex_, ey_ = x + math.cos(a) * r * 1.15, y + math.sin(a) * r * 1.15
            faces.append((((x, y, h * 0.80), (lx, ly, h * 0.94),
                           (ex_, ey_, h * 0.55), (x + math.cos(a) * 3,
                                                  y + math.sin(a) * 3,
                                                  h * 0.72)), leaf))
            # a second leaf surface gives the frond volume
            faces.append((((x, y, h * 0.78), (ex_, ey_, h * 0.53),
                           (lx, ly, h * 0.86)), leaf))
        if species == "cocoa_palm":
            for k in range(3):
                a = k * 2.0 + 1.0
                faces += _octa(x + math.cos(a) * 5, y + math.sin(a) * 5,
                               h * 0.62, 4, 4, 5, (128, 74, 38))
        return faces
    if species in ("conifer",):
        snowy = bool(getattr(t, "snowy", False))
        leaf = (34, 86, 48) if not snowy else (48, 92, 58)
        snow = (234, 241, 249)
        faces = _cylinder(x, y, 0.0, trunk_r, h * 0.78, 6, (92, 66, 42))
        # Boughs visibly leave the trunk and carry their own needle clusters;
        # no floating cone skirts.
        tiers = 5
        for k in range(tiers):
            f = k / float(max(1, tiers - 1))
            z = h * (0.20 + 0.60 * f)
            rr = r * (1.0 - 0.58 * f)
            drop = h * (0.075 - 0.025 * f)
            for j in range(6):
                a = j * (2.0 * math.pi / 6.0) + k * 0.31
                ux, uy = math.cos(a), math.sin(a)
                bx, by = x + ux * trunk_r, y + uy * trunk_r
                tx, ty = x + ux * rr, y + uy * rr
                faces.append((((bx - uy * 1.2, by + ux * 1.2, z + 1.5),
                               (tx, ty, z - drop),
                               (tx, ty, z + 2.0),
                               (bx + uy * 1.2, by - ux * 1.2, z + 1.5)),
                              (38, 72, 42)))
                faces += _octa(tx, ty, z - drop * 0.2,
                               max(3.0, r * 0.18), max(3.0, r * 0.16),
                               max(4.0, r * 0.20), leaf)
                if snowy:
                    faces += _octa(tx, ty, z + 1.2,
                                   max(2.2, r * 0.13), max(2.0, r * 0.11),
                                   max(1.6, r * 0.055), snow)
        faces += _cone(x, y, h * 0.68, r * 0.34, h * 0.30, 7,
                       leaf if not snowy else (198, 220, 220))
        return faces
    # broadleaf / blackwood / ironwood
    if species == "blackwood":
        wood, leaf = (36, 30, 28), (34, 44, 38)
        leaf2 = (46, 58, 46)
    elif species == "ironwood":
        wood, leaf = (94, 84, 74), (54, 82, 60)
        leaf2 = (70, 96, 72)
    else:
        wood, leaf = (104, 72, 44), (44, 100, 50)
        leaf2 = (64, 126, 58)
    faces = _cylinder(x, y, 0.0, trunk_r, trunk_h, 6, wood)
    # a few low-poly crowns, not one perfect ball
    for k in range(4):
        a = k * 1.7 + rng.uniform(-0.25, 0.25)
        rr = r * rng.uniform(0.44, 0.64)
        ox = math.cos(a) * r * rng.uniform(0.18, 0.42)
        oy = math.sin(a) * r * rng.uniform(0.18, 0.42)
        cz = h * (0.62 + 0.12 * k)
        faces += _octa(x + ox, y + oy, cz, rr, rr * 0.86, rr * 0.93,
                       leaf if k % 2 == 0 else leaf2)
    return faces



def voxel_animal_faces(kind, x, y, facing=(1.0, 0.0), phase=0.0,
                       baby=False, coat="brown"):
    """Blocky Minecraft-ish animals built from world-space boxes."""
    import math
    fx, fy = facing
    if abs(fx) + abs(fy) < 0.01:
        fx, fy = 1.0, 0.0
    rot = math.atan2(fy, fx) - math.pi / 2.0
    z = 0.0
    bob = math.sin(phase * 2.0) * (0.6 if not baby else 0.35)
    out = []
    k = str(kind)
    if k == "horse":
        cols = {"brown": (126,88,56), "black": (58,58,64),
                "white": (232,230,222), "palomino": (196,152,78)}
        c = cols.get(str(coat), cols["brown"])
        dark = tuple(max(0, v - 34) for v in c)
        light = tuple(min(255, v + 26) for v in c)
        hoof = (48, 38, 30)
        leather = (72, 42, 30)
        mane = (48, 34, 22)
        sock = (208, 194, 168)
        side = (-fy, fx)  # local right side
        # barrel, chest, rump and belly
        out += _box(x, y, z+20+bob, 46, 22, 24, c, rot)
        out += _box(x+fx*20, y+fy*20, z+22+bob, 16, 20, 20, c, rot)
        out += _box(x-fx*21, y-fy*21, z+22+bob, 10, 20, 21, dark, rot)
        out += _box(x, y, z+17+bob, 38, 15, 9, light, rot)
        # stepped, forward-sloping neck instead of a vertical llama column
        neck = (
            (20, 34, 13, 17, 18),
            (25, 42, 12, 16, 17),
            (30, 50, 11, 15, 15),
            (35, 56, 10, 14, 13),
        )
        for nx, nz, nw, nd, nh in neck:
            out += _box(x+fx*nx, y+fy*nx, z+nz+bob, nw, nd, nh, c, rot)
        # long horizontal head, cheek, jaw and muzzle
        hx, hy = x+fx*39, y+fy*39
        out += _box(hx, hy, z+57+bob, 13, 22, 14, c, rot)
        out += _box(hx+fx*7, hy+fy*7, z+56+bob, 11, 12, 10, light, rot)
        out += _box(hx+fx*14, hy+fy*14, z+53+bob, 9, 9, 8, dark, rot)
        out += _box(hx+fx*18, hy+fy*18, z+52+bob, 7, 5, 6, (64, 46, 34), rot)
        # cheek/jaw blocks make the head read as horse, not llama
        out += _box(hx+fx*2, hy+fy*2, z+53+bob, 11, 9, 7, dark, rot)
        out += _box(hx+fx*12, hy+fy*12, z+50+bob, 8, 8, 5, c, rot)
        # eyes with white glint, on both sides
        for es in (-1, 1):
            exx = hx+fx*2+side[0]*es*7
            eyy = hy+fy*2+side[1]*es*7
            out += _box(exx, eyy, z+63+bob, 3, 4, 4, (18, 12, 8), rot)
            out += _box(exx+fx*1.5, eyy+fy*1.5, z+64+bob,
                        1.5, 1.5, 1.5, (245, 240, 220), rot)
            out += _box(hx+fx*17+side[0]*es*4, hy+fy*17+side[1]*es*4,
                        z+53+bob, 2, 2, 2, (25, 16, 12), rot)
        # ears, forelock and mane along the crest
        for es in (-1, 1):
            out += _box(hx-fx*3+side[0]*es*4, hy-fy*3+side[1]*es*4,
                        z+67+bob, 3, 4, 9, c, rot)
            out += _box(hx-fx*3+side[0]*es*4, hy-fy*5+side[1]*es*4,
                        z+70+bob, 2, 2, 5, dark, rot)
        for i in range(6):
            out += _box(x+fx*(19+i*4), y+fy*(19+i*4),
                        z+(45+i*4)+bob, 5, 6, 8, mane, rot)
        out += _box(hx-fx*7, hy-fy*7, z+68+bob, 5, 7, 6, mane, rot)
        # bridle, bit, reins
        out += _box(hx+fx*14, hy+fy*14, z+57+bob, 11, 2, 2, leather, rot)
        out += _box(hx+fx*8, hy+fy*8, z+56+bob, 2, 13, 2, leather, rot)
        out += _box(hx+fx*8, hy+fy*8, z+50+bob, 2, 16, 2, leather, rot)
        # saddle, blanket, girth and stirrups
        out += _box(x, y, z+42+bob, 25, 23, 3, (116, 52, 42), rot)
        out += _box(x-fx*2, y-fy*2, z+44+bob, 14, 14, 5, leather, rot)
        out += _box(x+fx*3, y+fy*3, z+47+bob, 6, 8, 4, (154, 96, 54), rot)
        out += _box(x, y, z+17+bob, 10, 25, 3, leather, rot)
        for es in (-1, 1):
            out += _box(x+side[0]*es*12, y+side[1]*es*12, z+22+bob,
                        2, 3, 18, leather, rot)
            out += _box(x+side[0]*es*12+fx*2, y+side[1]*es*12+fy*2,
                        z+16+bob, 4, 4, 3, (160, 122, 54), rot)
        # four articulated legs with a diagonal walking gait
        for li, lx in enumerate((-15, 15)):
            for lj, ly in enumerate((-8, 8)):
                lp = phase + (0.0 if li == 0 else math.pi) + \
                     (0.0 if lj == 0 else math.pi * 0.5)
                lift = max(0.0, math.sin(lp)) * 4.5
                swing = math.cos(lp) * 3.2
                lxx = x + fx*(lx+swing) + side[0]*ly
                lyy = y + fy*(lx+swing) + side[1]*ly
                out += _box(lxx, lyy, z+17+lift+bob, 7, 7, 10, c, rot)
                out += _box(lxx, lyy, z+6+lift+bob, 5, 5, 11, dark, rot)
                out += _box(lxx, lyy, z+lift, 6, 6, 5,
                            sock if lx < 0 else c, rot)
                out += _box(lxx, lyy, z+lift, 7, 7, 3, hoof, rot)
        # long tail with a dark tuft
        out += _box(x-fx*26, y-fy*26, z+31+bob, 4, 4, 18, c, rot)
        out += _box(x-fx*29, y-fy*29, z+22+bob, 6, 6, 15, mane, rot)
        out += _box(x-fx*31, y-fy*31, z+16+bob, 8, 8, 10, dark, rot)
        return out
    elif k == "bison":
        c = (88, 62, 44)
        dark = (58, 40, 30)
        out += _box(x, y, z+20+bob, 52, 28, 26, c, rot)
        hx, hy = x+fx*24, y+fy*24
        out += _box(hx, hy, z+32+bob, 24, 24, 24, dark, rot)
        for li, sx in enumerate((-14, 14)):
            for lj, sy in enumerate((-10, 10)):
                lp = phase + (0.0 if li == 0 else math.pi) + \
                     (0.0 if lj == 0 else math.pi * 0.5)
                lift = max(0.0, math.sin(lp)) * 2.8
                swing = math.cos(lp) * 2.0
                out += _box(x+fx*swing+sx, y+fy*swing+sy,
                            z+lift, 8, 8, 20, dark, rot)
        out += _box(hx, hy, z+50+bob, 5, 30, 5, (214,204,180), rot)
        sx_, sy_ = -fy, fx
        for es in (-1, 1):
            out += _box(hx+fx*12+sx_*es*6, hy+fy*12+sy_*es*6,
                        z+36+bob, 3, 3, 3, (20, 16, 12), rot)
            out += _box(hx+sx_*es*15, hy+sy_*es*15, z+48+bob,
                        4, 12, 4, (224, 214, 184), rot)
    elif k == "rabbit":
        c = (156, 130, 96)
        out += _box(x, y, z+6+bob, 14, 20, 12, c, rot)
        hx, hy = x+fx*10, y+fy*10
        out += _box(hx, hy, z+14+bob, 12, 12, 12, c, rot)
        sx_, sy_ = -fy, fx
        out += _box(hx+sx_*4, hy+sy_*4, z+25+bob, 4, 5, 12, c, rot)
        out += _box(hx-sx_*4, hy-sy_*4, z+25+bob, 4, 5, 12, c, rot)
        for es in (-1, 1):
            out += _box(hx+fx*6+sx_*es*3, hy+fy*6+sy_*es*3,
                        z+19+bob, 2, 2, 2, (18, 14, 12), rot)
        out += _box(x-fx*9, y-fy*9, z+7+bob, 4, 4, 4, (230, 226, 214), rot)
    else:  # wolf / generic blocky animal
        c = (112, 116, 120) if k == "wolf" else (136, 104, 72)
        dark = tuple(max(0, v - 28) for v in c)
        out += _box(x, y, z+10+bob, 32, 15, 13, c, rot)
        hx, hy = x+fx*18, y+fy*18
        out += _box(hx, hy, z+16+bob, 13, 13, 13, c, rot)
        out += _box(hx+fx*7, hy+fy*7, z+19+bob, 5, 9, 6, c, rot)
        out += _box(hx, hy, z+28+bob, 4, 6, 7, c, rot)
        for li, sx in enumerate((-10, 10)):
            for lj, sy in enumerate((-5, 5)):
                lp = phase + (0.0 if li == 0 else math.pi) + \
                     (0.0 if lj == 0 else math.pi * 0.5)
                lift = max(0.0, math.sin(lp)) * 3.0
                swing = math.cos(lp) * 2.2
                out += _box(x+fx*swing+sx, y+fy*swing+sy,
                            z+lift, 5, 5, 11, dark, rot)
        sx_, sy_ = -fy, fx
        for es in (-1, 1):
            out += _box(hx+fx*6+sx_*es*4, hy+fy*6+sy_*es*4,
                        z+22+bob, 3, 3, 3, (20, 18, 16), rot)
            out += _box(hx+sx_*es*5, hy+sy_*es*5, z+27+bob,
                        3, 5, 7, c, rot)
        out += _box(hx+fx*6, hy+fy*6, z+15+bob, 8, 7, 5, dark, rot)
        out += _box(x-fx*18, y-fy*18, z+14+bob, 4, 4, 14, dark, rot)
        out += _box(x-fx*22, y-fy*22, z+20+bob, 5, 5, 8, c, rot)
    return out


def add_tree(scene, g, t):
    if math.hypot(float(t.x) - scene.ex, float(t.y) - scene.ey) > DRAW_DIST:
        return
    key = ("tree", id(t), bool(getattr(t, "felled", False)))
    c = _cache(g)
    faces = c.get(key)
    if faces is None:
        faces = _tree_faces(t)
        c[key] = faces
    now = float(getattr(g, "now", 0.0))
    if getattr(t, "felled", False):
        _add_faces(scene, faces)
        return
    # A soft ground shadow anchors the tree in the scene instead of letting
    # it look pasted on top of the terrain.
    try:
        scene.add_shadow(float(t.x), float(t.y),
                         max(8.0, float(getattr(t, "canopy_r", 20.0)) * 0.72))
    except Exception:
        pass
    # The canopy bends with the local breeze and shakes when the axe lands.
    # Only the upper part moves; the trunk stays planted.
    try:
        import wind
        sx, sy = wind.sway(float(t.x), float(t.y), 1.0)
    except Exception:
        sx = sy = 0.0
    hit = float(getattr(t, "hit_until", 0.0)) - now
    hit = max(0.0, min(1.0, hit / 0.5))
    height = max(42.0, float(getattr(t, "canopy_r", 20.0)) * 2.15)
    for pts, color in faces:
        moved = []
        for (x, y, z) in pts:
            f = max(0.0, min(1.0, z / height))
            dx = sx * f * 1.5
            dy = sy * f * 1.5
            if hit > 0.0:
                dx += math.sin(now * 72.0 + z * 0.11) * 11.0 * hit * f
                dy += math.sin(now * 91.0 + z * 0.07) * 4.0 * hit * f
            moved.append((x + dx, y + dy, z))
        scene.add_face(moved, color)


def _house_faces(h):
    x, y = float(h.x), float(h.y)
    w = float(getattr(h, "rect", None).w if getattr(h, "rect", None) is not None
              else getattr(h, "w", 100))
    d = float(getattr(h, "rect", None).h if getattr(h, "rect", None) is not None
              else getattr(h, "h", 90))
    fx, fy = getattr(h, "facing", (0.0, 1.0))
    rot = math.atan2(fy, fx) - math.pi / 2.0
    wall_h = max(36.0, min(76.0, 0.42 * min(w, d) + 28.0))
    wall = (196, 174, 138)
    trim = (112, 88, 62)
    roof = (132, 66, 52)
    if getattr(h, "government", False):
        wall = (174, 174, 166)
        roof = (86, 92, 102)
    faces = []
    # walls: four thin slabs around a hollow footprint
    t = 6.0
    faces += _box(x, y - d * 0.5 + t * 0.5, 0, w, t, wall_h, wall, rot)
    faces += _box(x, y + d * 0.5 - t * 0.5, 0, w, t, wall_h, wall, rot)
    faces += _box(x - w * 0.5 + t * 0.5, y, 0, t, d, wall_h, wall, rot)
    faces += _box(x + w * 0.5 - t * 0.5, y, 0, t, d, wall_h, wall, rot)
    # floor band / trim
    faces += _box(x, y, 0, w + 2, d + 2, 4, trim, rot)
    # roof
    faces += _roof(x, y, wall_h, w + 12, d + 12, max(18.0, wall_h * 0.55),
                   roof, rot)
    # door and windows are shallow dark faces on the front
    front_y = y + d * 0.5 + 0.8
    faces += _box(x, front_y, 2, max(10.0, w * 0.14), 1.5,
                  min(30.0, wall_h * 0.58), (62, 44, 30), rot)
    for sx, sz in ((-0.30, 0.48), (0.30, 0.48)):
        wx = x + sx * w
        faces += _box(wx, front_y, wall_h * sz, max(8.0, w * 0.12), 1.5,
                      max(7.0, wall_h * 0.18), (92, 120, 132), rot)
    return faces


def _house_lod_faces(h):
    """Cheap house silhouette for the far side of a settlement."""
    x, y = float(h.x), float(h.y)
    w = float(getattr(h.rect, "w", 100) if getattr(h, "rect", None) else
              getattr(h, "w", 100))
    d = float(getattr(h.rect, "h", 90) if getattr(h, "rect", None) else
              getattr(h, "h", 90))
    fx, fy = getattr(h, "facing", (0.0, 1.0))
    rot = math.atan2(fy, fx) - math.pi / 2.0
    wall_h = max(36.0, min(76.0, 0.42 * min(w, d) + 28.0))
    wall = (174, 174, 166) if getattr(h, "government", False) else (196, 174, 138)
    roof = (86, 92, 102) if getattr(h, "government", False) else (132, 66, 52)
    out = _box(x, y, 0, w, d, wall_h, wall, rot)
    out += _roof(x, y, wall_h, w + 8, d + 8, max(16.0, wall_h * 0.5), roof, rot)
    return out


def add_house(scene, g, h):
    if math.hypot(float(h.x) - scene.ex, float(h.y) - scene.ey) > DRAW_DIST:
        return
    key = ("house", id(h), getattr(h, "w", 0), getattr(h, "h", 0),
           getattr(h, "facing", (0, 1)), getattr(h, "government", False))
    c = _cache(g)
    far = math.hypot(float(h.x) - scene.ex, float(h.y) - scene.ey) > 900.0
    lkey = key + ("lod",) if far else key
    faces = c.get(lkey)
    if faces is None:
        faces = _house_lod_faces(h) if far else _house_faces(h)
        c[lkey] = faces
    _add_faces(scene, faces)


def _work_faces(wp):
    x, y = float(wp.x), float(wp.y)
    w = float(getattr(wp, "w", 64))
    d = float(getattr(wp, "h", 64))
    kind = getattr(wp, "kind", "workshop")
    wood = (134, 92, 56)
    wood_d = (72, 48, 30)
    metal = (104, 108, 116)
    faces = []
    # A FIREPLACE IS A FIRE, NOT A BENCH.  The generic work table used to be
    # built before the kind-specific parts, which put a brown wooden slab and
    # legs on top of every campfire.
    if kind == "stall":
        cream, red = (196, 176, 140), (168, 78, 62)
        wood = (118, 78, 44)
        for ox, oy in ((-0.38, -0.35), (0.38, -0.35),
                       (-0.38, 0.35), (0.38, 0.35)):
            faces += _box(x + ox * w, y + oy * d, 0, 5, 5, 44, wood)
        faces += _box(x, y + d * 0.24, 26, w * 0.82, d * 0.34, 7, (150, 104, 62))
        for i in range(5):
            sx = x - w * 0.42 + i * (w * 0.84 / 5.0)
            faces += _box(sx, y - d * 0.05, 42, w * 0.84 / 5.0,
                          d * 0.82, 5, cream if i % 2 == 0 else red)
        faces += _box(x, y, 0, w * 0.78, d * 0.62, 5, (72, 48, 30))
        return faces
    if kind == "fireplace":
        for k in range(9):
            a = k * math.pi * 2.0 / 9.0
            faces += _box(x + math.cos(a) * w * 0.30,
                          y + math.sin(a) * d * 0.30,
                          0, 8, 8, 9, (108, 104, 98), a)
        return faces
    top_h = 24.0
    # legs and table, small enough to read from a first-person distance
    lw = max(3.0, w * 0.08)
    for ox in (-0.36, 0.36):
        for oy in (-0.36, 0.36):
            faces += _box(x + ox * w, y + oy * d, 0, lw, lw, top_h, wood_d)
    faces += _box(x, y, top_h - 4, w * 0.78, d * 0.72, 5, wood)
    if kind in ("lab", "brewery", "research", "smith"):
        # bottles / barrels / a heavy anvil
        if kind in ("lab", "research"):
            faces += _cylinder(x - w * 0.18, y, top_h, 4, 13, 6, (150, 196, 176))
            faces += _cylinder(x + w * 0.10, y + 3, top_h, 4, 9, 6, (186, 148, 82))
        elif kind == "brewery":
            faces += _cylinder(x, y, 0, w * 0.22, top_h * 0.9, 8, (108, 72, 42))
            faces += _cylinder(x, y, top_h * 0.9, w * 0.22, 4, 8, (70, 48, 30))
        else:
            faces += _box(x, y, top_h, w * 0.26, d * 0.18, 9, metal)
    elif kind in ("dummy", "target"):
        faces += _box(x, y, top_h, 6, 6, max(28.0, d * 0.65), wood_d)
        faces += _box(x, y, top_h + 18, w * 0.42, 5, 5, wood)
    elif kind in ("barracks", "mine", "medicine_hut"):
        faces += _box(x, y, 0, w * 0.72, d * 0.72, 34, wood_d)
        faces += _roof(x, y, 34, w * 0.86, d * 0.86, 17,
                       (90, 66, 48) if kind != "medicine_hut" else (132, 108, 74))
    elif kind in ("weaver", "spice"):
        faces += _box(x, y, top_h, w * 0.42, 3, 16, wood_d)
        faces += _box(x, y, top_h + 8, w * 0.36, 3, 3, (198, 184, 152))
    return faces


def add_workplace(scene, g, wp):
    if math.hypot(float(wp.x) - scene.ex, float(wp.y) - scene.ey) > DRAW_DIST:
        return
    key = ("work", id(wp), getattr(wp, "kind", ""), getattr(wp, "w", 0),
           getattr(wp, "h", 0))
    c = _cache(g)
    far = math.hypot(float(wp.x) - scene.ex, float(wp.y) - scene.ey) > 700.0
    lkey = key + ("lod",) if far else key
    faces = c.get(lkey)
    if faces is None:
        if far:
            x, y = float(wp.x), float(wp.y)
            ww, hh = float(getattr(wp, "w", 64)), float(getattr(wp, "h", 64))
            faces = _box(x, y, 0, ww * 0.8, hh * 0.8, 18,
                         (116, 82, 52))
        else:
            faces = _work_faces(wp)
        c[lkey] = faces
    _add_faces(scene, faces)


# ---------------------------------------------------------------------------
# crops
# ---------------------------------------------------------------------------
def _crop_sprite(g, kind, elapsed, biome, blight):
    import crop
    stage = crop.stage(max(0.0, elapsed))
    key = (kind, stage, biome, bool(blight))
    cache = getattr(g, "_v3_crop_cache", None)
    if not isinstance(cache, dict):
        cache = g._v3_crop_cache = {}
    got = cache.get(key)
    if got is not None:
        return got
    surf = pygame.Surface((64, 92), pygame.SRCALPHA)
    t = stage * crop.PHASE_SECONDS + 0.01
    try:
        crop.draw_crop(surf, 32, 84, kind, t, 0.0, 0.0, biome, blight)
    except Exception:
        # A crop whose art failed must still be visible as a small green card.
        pygame.draw.rect(surf, (60, 110, 54), (26, 40, 12, 44), border_radius=4)
    cache[key] = surf
    return surf


def add_crops(scene, g, radius=1400.0):
    try:
        import crop
        # Crop growth is slow.  Do not scan the crop index every single frame;
        # a quarter-second bucket still advances stages promptly and leaves the
        # renderer to draw the same fixed plant list.
        _ck = (int(scene.ex // 192.0), int(scene.ey // 192.0),
               int(float(getattr(g, "now", 0.0)) * 4.0))
        _cc = getattr(g, "_v3_crop_query_cache", None)
        if _cc is not None and _cc[0] == _ck:
            plants = _cc[1]
        else:
            plants = crop.visible_plants(
                g.world, scene.ex - radius, scene.ey - radius,
                radius * 2.0, radius * 2.0, pad=120)
            g._v3_crop_query_cache = (_ck, plants)
    except Exception:
        return
    for x, y, planted_at, kind, biome, blight in plants:
        if g.world.is_ocean(x, y):
            continue
        if math.hypot(x - scene.ex, y - scene.ey) > radius:
            continue
        if _behind(scene, x, y, 36.0):
            continue
        elapsed = float(getattr(g, "now", 0.0)) - float(planted_at or g.now)
        img = _crop_sprite(g, kind, elapsed, biome, blight)
        # The crop card is small and anchored at the soil.
        scene.add_sprite(img, x, y, 44.0, ax=32.0, ay=84.0)



# ---------------------------------------------------------------------------
# worked ground, built blocks, fire
# ---------------------------------------------------------------------------
def _tile_colour(g, tx, ty):
    """One fixed colour per world tile, not one per screen pixel."""
    cache = getattr(g, "_v3_tile_colours", None)
    if not isinstance(cache, dict):
        cache = g._v3_tile_colours = {}
    # Terrain colours at a world tile do not change when the background
    # ground worker bumps its version counter.  Keying on that counter threw
    # away every sampled tile colour each time the worker advanced, making
    # the supposedly cached ground path re-sample hundreds of tiles a frame.
    key = (int(tx), int(ty))
    got = cache.get(key)
    if got is not None:
        return got
    col = None
    try:
        chunk = 256
        cx, cy = int(tx * 32 // chunk), int(ty * 32 // chunk)
        lx = int(tx * 32 - cx * chunk) & 255
        ly = int(ty * 32 - cy * chunk) & 255
        surf = g.ground.get(cx, cy)
        if surf is not None:
            col = surf.get_at((lx, ly))[:3]
        else:
            col = g.ground._coarse_color(cx, cy)
    except Exception:
        col = None
    if col is None:
        try:
            import biomes
            t = float(g.world.temperature(tx * 32 + 16, ty * 32 + 16))
            h = float(g.world.humidity(tx * 32 + 16, ty * 32 + 16))
            dark, lite, _spec, _dens = biomes.mix(t, h)
            col = tuple(int((dark[i] + lite[i]) * 0.5) for i in range(3))
        except Exception:
            col = (70, 104, 58)
    # NO PER-BLOCK COLOUR JITTER.  The variation was reading as a dark grid
    # line between every natural block; the ground colour should come from
    # the world and neighbouring blocks should be allowed to blend.
    cache[key] = col
    if len(cache) > 24000:
        cache.clear()
        cache[key] = col
    return col


def _ground_state(g, tx, ty):
    try:
        plot = g.world.plot_at(tx, ty)
    except Exception:
        plot = None
    if plot is None:
        return ("natural",)
    kind = getattr(plot, "kind", "")
    if kind in ("grass", "", None):
        return ("natural",)
    return (kind, getattr(plot, "planted_at", None) is not None)


def _edge_strips(scene, x0, y0, x1, y1, z, color, width=0.9, layer=1):
    """Four thin world quads around a tile, instead of filling its outline."""
    w = width
    scene.add_face(((x0, y0, z), (x1, y0, z),
                    (x1, y0 + w, z), (x0, y0 + w, z)), color, ground=True, layer=layer)
    scene.add_face(((x0, y1 - w, z), (x1, y1 - w, z),
                    (x1, y1, z), (x0, y1, z)), color, ground=True, layer=layer)
    scene.add_face(((x0, y0, z), (x0 + w, y0, z),
                    (x0 + w, y1, z), (x0, y1, z)), color, ground=True, layer=layer)
    scene.add_face(((x1 - w, y0, z), (x1, y0, z),
                    (x1, y1, z), (x1 - w, y1, z)), color, ground=True, layer=layer)


def _add_ground_quad(scene, pts, color):
    # Ground quads are wide screen-space fills.  The simple native rasterizer
    # is slower than Pygame for those large polygons, so keep ground on the
    # proven path; native geometry is used for the small scatter details.
    scene.add_face(pts, color, ground=True)


def add_ground_target(scene, g):
    """The block under the crosshair gets a bright visible edge."""
    if scene.fwd[2] >= -1e-4:
        return
    t = -EYE_Z / scene.fwd[2]
    if t < 0.0 or t > 2600.0:
        return
    wx = scene.ex + scene.fwd[0] * t
    wy = scene.ey + scene.fwd[1] * t
    tx, ty = int(wx // 32), int(wy // 32)
    cx, cy = tx * 32.0 + 16.0, ty * 32.0 + 16.0
    z = 0.96
    _edge_strips(scene, cx - 15.2, cy - 15.2, cx + 15.2, cy + 15.2,
                 z, (255, 235, 142), 1.4, layer=2)


def _add_natural_layer(scene, g, size, min_dist, max_dist):
    """A coarse block layer for the middle/far ground, so the horizon is
    ground rather than a fog wall, without four thousand tiny near blocks."""
    tx0 = int(math.floor((scene.ex - max_dist) / size))
    tx1 = int(math.ceil((scene.ex + max_dist) / size))
    ty0 = int(math.floor((scene.ey - max_dist) / size))
    ty1 = int(math.ceil((scene.ey + max_dist) / size))
    half = size * 0.5
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            wx, wy = tx * size + half, ty * size + half
            d = math.hypot(wx - scene.ex, wy - scene.ey)
            if d < min_dist or d > max_dist:
                continue
            # Ground coverage is camera-independent.  Do not cull this layer
            # by fwd/right: turning must never reveal a different floor.
            top = _tile_colour(g, int(wx // 32), int(wy // 32))
            x0, x1 = wx - half, wx + half
            y0, y1 = wy - half, wy + half
            _add_ground_quad(scene, ((x0, y0, 0.58), (x1, y0, 0.58),
                                     (x1, y1, 0.58), (x0, y1, 0.58)), top)


def add_ground_blocks(scene, g, radius=320.0):
    """The ground as actual square blocks, not a perspective image.

    Natural ground uses 2x2-tile blocks so the first-person view does not pay
    for four thousand tiny polygons.  Worked tiles are drawn on top as exact
    1x1 blocks, so a tilled square is still one square and its state is
    independent of the camera.
    """
    # A wide coarse layer first; the near 64-block layer and exact worked
    # tiles are drawn over it.
    # Cover the whole visible range, not just the near blocks.  The coarse
    # layer starts where the exact 64-unit blocks end and continues to the
    # draw distance.
    _add_natural_layer(scene, g, 1024.0, 300.0, float(DRAW_DIST))
    size = 64.0
    tx0 = int(math.floor((scene.ex - radius) / size))
    tx1 = int(math.ceil((scene.ex + radius) / size))
    ty0 = int(math.floor((scene.ey - radius) / size))
    ty1 = int(math.ceil((scene.ey + radius) / size))
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            wx, wy = tx * size + 32.0, ty * size + 32.0
            if math.hypot(wx - scene.ex, wy - scene.ey) > radius:
                continue
            # Same rule for the near blocks.  The full radius is built so
            # the floor is identical from every look angle.
            top = _tile_colour(g, tx * 2, ty * 2)
            edge = tuple(int(v * 0.58) for v in top)
            z = 0.65
            x0, x1 = wx - 32.0, wx + 32.0
            y0, y1 = wy - 32.0, wy + 32.0
            _add_ground_quad(scene, ((x0, y0, z), (x1, y0, z),
                                     (x1, y1, z), (x0, y1, z)), top)
    # Exact worked squares on top of the coarse natural blocks.
    try:
        ptx0 = int((scene.ex - radius) // 32)
        ptx1 = int((scene.ex + radius) // 32)
        pty0 = int((scene.ey - radius) // 32)
        pty1 = int((scene.ey + radius) // 32)
        _pk = (ptx0, pty0, ptx1, pty1, int(float(getattr(g, "now", 0.0)) * 4.0))
        _pc = getattr(g, "_v3_plot_query_cache", None)
        if _pc is not None and _pc[0] == _pk:
            plots = _pc[1]
        else:
            plots = g.world.plots_in_tile_range(ptx0, pty0, ptx1, pty1)
            g._v3_plot_query_cache = (_pk, plots)
    except Exception:
        plots = ()
    for (tx, ty), plot in plots:
        kind = getattr(plot, "kind", "")
        if kind in ("grass", "", None):
            continue
        wx, wy = tx * 32.0 + 16.0, ty * 32.0 + 16.0
        if math.hypot(wx - scene.ex, wy - scene.ey) > radius:
            continue
        planted = getattr(plot, "planted_at", None) is not None
        top = (76, 52, 32) if planted else (132, 101, 66)
        edge = (42, 28, 18)
        z = 0.74
        x0, x1 = wx - 16.0, wx + 16.0
        y0, y1 = wy - 16.0, wy + 16.0
        scene.add_face(((x0, y0, z), (x1, y0, z),
                        (x1, y1, z), (x0, y1, z)),
                       top, ground=True, layer=1)
        mine = _ground_state(g, tx, ty)
        ex0, ey0 = wx - 16.0, wy - 16.0
        ex1, ey1 = wx + 16.0, wy + 16.0
        if _ground_state(g, tx, ty - 1) != mine:
            scene.add_face(((ex0, ey0, z + 0.12), (ex1, ey0, z + 0.12),
                            (ex1, ey0 + 0.9, z + 0.12),
                            (ex0, ey0 + 0.9, z + 0.12)), edge, ground=True, layer=1)
        if _ground_state(g, tx, ty + 1) != mine:
            scene.add_face(((ex0, ey1 - 0.9, z + 0.12), (ex1, ey1 - 0.9, z + 0.12),
                            (ex1, ey1, z + 0.12), (ex0, ey1, z + 0.12)),
                           edge, ground=True, layer=1)
        if _ground_state(g, tx - 1, ty) != mine:
            scene.add_face(((ex0, ey0, z + 0.12), (ex0 + 0.9, ey0, z + 0.12),
                            (ex0 + 0.9, ey1, z + 0.12),
                            (ex0, ey1, z + 0.12)), edge, ground=True, layer=1)
        if _ground_state(g, tx + 1, ty) != mine:
            scene.add_face(((ex1 - 0.9, ey0, z + 0.12), (ex1, ey0, z + 0.12),
                            (ex1, ey1, z + 0.12), (ex1 - 0.9, ey1, z + 0.12)),
                           edge, ground=True, layer=1)
        for k in range(4):
            yy = y0 + 4.0 + k * 7.0
            scene.add_face(((x0 + 1.5, yy, z + 0.06),
                            (x1 - 1.5, yy, z + 0.06),
                            (x1 - 1.5, yy + 1.2, z + 0.06),
                            (x0 + 1.5, yy + 1.2, z + 0.06)),
                           (52, 34, 20), ground=True, layer=1)


def _scatter_image(scat, scx, scy, i, snowf, sandf, blackf, barrenf):
    pick = scat._rand(scx, scy, i, 4)
    if blackf > 0.5:
        return scat.black[int(scat._rand(scx, scy, i, 5) * len(scat.black))]
    if barrenf > 0.5:
        return scat.rocks[int(scat._rand(scx, scy, i, 5) * len(scat.rocks))]
    if pick < snowf:
        return scat.snow[int(scat._rand(scx, scy, i, 5) * len(scat.snow))]
    if pick < snowf + sandf:
        return scat.sand[int(scat._rand(scx, scy, i, 5) * len(scat.sand))]
    if pick < 0.72:
        return scat.tufts[int(scat._rand(scx, scy, i, 5) * len(scat.tufts))]
    if pick < 0.87:
        return scat.flowers[int(scat._rand(scx, scy, i, 5) * len(scat.flowers))]
    return scat.pebbles[int(scat._rand(scx, scy, i, 5) * len(scat.pebbles))]


def _scatter_cell_geo(scat, g, scx, scy, snowf, sandf, blackf, barrenf):
    """Build one scatter cell in world space once, then reuse it every frame."""
    cell = 64.0
    wx = (scx + 0.5) * cell
    wy = (scy + 0.5) * cell
    out = []
    if sandf > 0.20:
        # Tiny, frequent, flat sand grains and grit.  A vertical billboard
        # reads as a floating card; these are thin ground quads plus a small
        # low-poly pebble.
        for i in range(3):
            px = wx + (scat._rand(scx, scy, i, 11) - 0.5) * cell
            py = wy + (scat._rand(scx, scy, i, 12) - 0.5) * cell
            r = 0.7 + scat._rand(scx, scy, i, 13) * 1.5
            col = ((184, 158, 108), (202, 176, 124), (166, 142, 96))[
                int(scat._rand(scx, scy, i, 14) * 3)]
            out.append(("face", ((px - r, py - r * 0.55, 0.82),
                                  (px + r, py - r * 0.55, 0.82),
                                  (px + r, py + r * 0.55, 0.82),
                                  (px - r, py + r * 0.55, 0.82)), col))
        # At least one real 3D pebble per desert cell, not a rare sprite.
        px = wx + (scat._rand(scx, scy, 7, 11) - 0.5) * cell
        py = wy + (scat._rand(scx, scy, 7, 12) - 0.5) * cell
        rr = 1.6 + scat._rand(scx, scy, 7, 16) * 1.4
        out += [("face", f, c) for f, c in _octa(
            px, py, 0.82, rr, rr * 0.82, rr * 0.55, (142, 132, 114))]
    elif snowf > 0.35:
        for i in range(3):
            px = wx + (scat._rand(scx, scy, i, 21) - 0.5) * cell
            py = wy + (scat._rand(scx, scy, i, 22) - 0.5) * cell
            r = 0.8 + scat._rand(scx, scy, i, 23) * 1.7
            col = ((228, 238, 248), (246, 249, 255), (206, 222, 238))[
                int(scat._rand(scx, scy, i, 24) * 3)]
            out.append(("face", ((px - r, py - r * 0.5, 0.84),
                                  (px + r, py - r * 0.5, 0.84),
                                  (px + r, py + r * 0.5, 0.84),
                                  (px - r, py + r * 0.5, 0.84)), col))
    elif blackf > 0.35 or barrenf > 0.35:
        for i in range(2):
            px = wx + (scat._rand(scx, scy, i, 31) - 0.5) * cell
            py = wy + (scat._rand(scx, scy, i, 32) - 0.5) * cell
            rr = 1.2 + scat._rand(scx, scy, i, 33) * 2.0
            out += [("face", f, c) for f, c in _octa(
                px, py, 0.82, rr, rr * 0.8, rr * 0.65,
                (88, 82, 76) if blackf > 0.35 else (124, 114, 98))]
    else:
        # Grass and flowers keep the 2D painted blits, but smaller and more
        # frequent so they sit in the ground instead of towering over it.
        count = 2 + int(scat._rand(scx, scy, 0, 1) * 2.0)
        for i in range(count):
            ix = wx + (scat._rand(scx, scy, i, 2) - 0.5) * cell
            iy = wy + (scat._rand(scx, scy, i, 3) - 0.5) * cell
            pick = scat._rand(scx, scy, i, 4)
            if pick < 0.82:
                img = scat.tufts[int(scat._rand(scx, scy, i, 5) * len(scat.tufts))]
            else:
                img = scat.flowers[int(scat._rand(scx, scy, i, 5) * len(scat.flowers))]
            out.append(("sprite", img, ix, iy,
                        max(2.0, float(img.get_height()) * 0.58)))
    return out


def add_ground_scatter(scene, g, radius=220.0):
    """Bring the 2D grass/desert/snow detail into the 3D world.

    The 2D ground was never only a colour field: it had tufts, flowers,
    pebbles, grit, snow and rubble.  The first 3D pass dropped them.  Grass and
    flowers are small tall blits; sand, snow and rubble are flat/low-poly
    ground geometry, so they do not read as vertical cards.
    """
    scat = getattr(g, "scatter", None)
    if scat is None:
        return
    try:
        import biomes as _biomes
        from world import SCATTER_CELL
    except Exception:
        return
    cell = float(SCATTER_CELL)
    cx0 = int(math.floor((scene.ex - radius) / cell))
    cx1 = int(math.ceil((scene.ex + radius) / cell))
    cy0 = int(math.floor((scene.ey - radius) / cell))
    cy1 = int(math.ceil((scene.ey + radius) / cell))
    biome_cache = getattr(g, "_v3_scatter_biome", None)
    if not isinstance(biome_cache, dict):
        biome_cache = g._v3_scatter_biome = {}
    geo_cache = getattr(g, "_v3_scatter_geo", None)
    if not isinstance(geo_cache, dict):
        geo_cache = g._v3_scatter_geo = {}
    if len(geo_cache) > 4096:
        geo_cache.clear()
    for scy in range(cy0, cy1 + 1):
        for scx in range(cx0, cx1 + 1):
            wx = (scx + 0.5) * cell
            wy = (scy + 0.5) * cell
            if math.hypot(wx - scene.ex, wy - scene.ey) > radius:
                continue
            key = (scx, scy)
            fac = biome_cache.get(key)
            if fac is None:
                try:
                    tt = float(g.world.temperature(wx, wy))
                    hh = float(g.world.humidity(wx, wy))
                    snowf = float(_biomes.snow_factor(tt, hh))
                    sandf = float(_biomes.sand_factor(tt, hh))
                    base = g.ground._coarse_color(int(wx // 256), int(wy // 256))
                    blackf = 1.0 if (base[0] < 62 and base[1] < 66) else 0.0
                    barrenf = 1.0 if (snowf < 0.1 and sandf < 0.1 and
                                      base[1] < 92 and base[0] > base[1] * 0.9) else 0.0
                except Exception:
                    snowf = sandf = blackf = barrenf = 0.0
                fac = (snowf, sandf, blackf, barrenf)
                biome_cache[key] = fac
            snowf, sandf, blackf, barrenf = fac
            # Flat sand/snow/rubble and low-poly pebbles are generated and
            # rasterized natively.  Grass/flowers remain Pygame sprites.
            if snowf > 0.35 or sandf > 0.20 or blackf > 0.35 or barrenf > 0.35:
                scene.native_scatter.append((wx, wy, snowf, sandf, blackf, barrenf))
                continue
            geo = geo_cache.get(key)
            if geo is None:
                geo = _scatter_cell_geo(scat, g, scx, scy, snowf, sandf,
                                        blackf, barrenf)
                geo_cache[key] = geo
            for item in geo:
                try:
                    if item[0] == "face":
                        scene.add_face(item[1], item[2])
                    else:
                        scene.add_float_sprite(item[1], item[2], item[3],
                                               0.75, item[4])
                except Exception:
                    pass


def add_plot_tiles(scene, g, radius=1300.0):
    """Draw the actual worked squares as fixed world quads.

    The ground image is sampled from the old 2D surfaces; near a tilled field
    that sampling can shimmer as the view turns.  A worked tile is a real,
    persistent thing, so it gets a real, persistent face here.  This is also
    what makes a field read as a field from across the settlement.
    """
    try:
        tx = int((scene.ex - radius) // 32)
        ty = int((scene.ey - radius) // 32)
        tx1 = int((scene.ex + radius) // 32)
        ty1 = int((scene.ey + radius) // 32)
        plots = g.world.plots_in_tile_range(tx, ty, tx1, ty1)
    except Exception:
        return
    spoil = (84, 58, 36)
    fertile = (104, 72, 42)
    for (ptx, pty), plot in plots:
        kind = getattr(plot, "kind", "")
        if kind in ("grass", "", None):
            continue
        wx = ptx * 32.0 + 16.0
        wy = pty * 32.0 + 16.0
        if math.hypot(wx - scene.ex, wy - scene.ey) > radius:
            continue
        soil = fertile if kind in ("fertile", "plant", "wheat", "berries",
                                   "mushroom", "agave", "cactus", "cotton",
                                   "chili", "hardberry", "pipeleaf", "banana",
                                   "cocoa", "honeyflower", "highflower") else spoil
        z = 0.45
        x0, x1 = wx - 16.0, wx + 16.0
        y0, y1 = wy - 16.0, wy + 16.0
        scene.add_face(((x0, y0, z), (x1, y0, z),
                        (x1, y1, z), (x0, y1, z)), soil, ground=True)
        # Four dark furrows.  These are world-fixed, so they stay put while
        # the camera turns.
        for k in range(4):
            yy = y0 + 4.0 + k * 7.4
            scene.add_face(((x0 + 1.5, yy, z + 0.15), (x1 - 1.5, yy, z + 0.15),
                            (x1 - 1.5, yy + 1.4, z + 0.15),
                            (x0 + 1.5, yy + 1.4, z + 0.15)),
                           (56, 38, 24) if soil == spoil else (74, 48, 28),
                           ground=True)


def _bed_faces(tx, ty):
    x = tx * 32.0 + 16.0
    y = ty * 32.0 + 16.0
    wood = (118, 78, 44)
    sheet = (246, 246, 242)
    pillow = (255, 255, 252)
    blanket = (226, 226, 222)
    faces = []
    faces += _box(x, y, 1.0, 29, 29, 3.0, wood)
    faces += _box(x, y, 3.5, 27, 27, 2.0, sheet)
    faces += _box(x - 7.5, y, 5.3, 10, 24, 3.0, pillow)
    faces += _box(x + 4.0, y, 5.2, 13, 24, 2.2, blanket)
    faces += _box(x + 4.0, y, 7.2, 13, 24, 1.0, (198, 198, 194))
    return faces


def add_built_blocks(scene, g, radius=1600.0):
    """Bedrolls, planks, doors and hide panels placed on the ground."""
    blocks = getattr(g, "built_blocks", None) or {}
    if not blocks:
        return
    tile = 32.0
    cache = _cache(g)
    stacks = getattr(g, "built_block_stacks", None) or {}
    for (tx, ty), base_kind in list(blocks.items()):
        x = tx * tile + tile * 0.5
        y = ty * tile + tile * 0.5
        if math.hypot(x - scene.ex, y - scene.ey) > radius:
            continue
        if _behind(scene, x, y, 24.0):
            continue
        # A tile is a vertical column now: bottom block plus every block
        # stacked above it.  Each level gets its own cached box at its own z.
        extra = list(stacks.get((tx, ty), ()) or ())
        levels = [(base_kind, 0)] + [(k, i + 1) for i, k in enumerate(extra)]
        z = 0.0
        for kind, level in levels:
            key = ("built", tx, ty, kind, level)
            faces = cache.get(key)
            if faces is None:
                faces = []
                col = {"wood": (118, 78, 44), "ironwood": (104, 106, 106),
                       "tropical_wood": (218, 214, 198),
                       "hide": (124, 86, 54),
                       "door": (126, 82, 46)}.get(kind, (118, 78, 44))
                if kind == "bed" and level == 0:
                    faces = _bed_faces(tx, ty)
                    height = 8.0
                elif kind == "door":
                    # A thin door leaf, open enough to read as a doorway.
                    faces += _box(x, y, z, 28, 2.5, 48, col)
                    faces += _box(x + 11.5, y - 1.0, z + 24, 1.5, 3.5, 3,
                                  (216, 190, 100))
                    height = 48.0
                else:
                    height = 30.0 if kind != "hide" else 20.0
                    faces += _box(x, y, z, 30, 30, height, col)
                    # a lighter top lip makes adjacent blocks read separately
                    faces += _box(x, y, z + height, 30.5, 30.5, 1.5,
                                  tuple(min(255, int(c * 1.22)) for c in col))
                cache[key] = faces
            else:
                height = 8.0 if kind == "bed" and level == 0 else (
                    48.0 if kind == "door" else (30.0 if kind != "hide" else 20.0))
            _add_faces(scene, faces)
            z += height


def add_fire(scene, wp, now):
    """A living campfire: logs, embers and three licking flame tongues."""
    x, y = float(wp.x), float(wp.y)
    phase = float(now) * 7.0 + x * 0.013 + y * 0.017
    # NO LOGS ON TOP.  A fireplace is a fire, not a pile of brown boxes:
    # a low ember bed and a large, living flame.
    _add_faces(scene, _box(x, y, 0.4, 20, 20, 2.0, (196, 56, 18)))
    for k in range(5):
        a = phase * (0.72 + k * 0.13) + k * 1.71
        sway = math.sin(a) * 7.0
        h = 30.0 + 18.0 * (0.5 + 0.5 * math.sin(a * 1.65 + k))
        w = 10.0 - k * 0.8
        cx = x + (-11.0 + k * 5.5) + sway * 0.4
        cy = y + math.cos(a * 0.8) * 4.0
        z = 2.0 + k * 0.8
        base = ((cx - w, cy - w * 0.55, z), (cx + w, cy - w * 0.55, z),
                (cx + w * 0.5, cy + w * 0.7, z),
                (cx - w * 0.5, cy + w * 0.7, z))
        tip = (cx + sway * 0.5, cy + math.sin(a * 1.3) * 3.0, z + h)
        scene.add_face((base[0], base[1], tip), (255, 198, 70))
        scene.add_face((base[1], base[2], tip), (255, 126, 26))
        scene.add_face((base[2], base[3], tip), (250, 62, 14))
        scene.add_face((base[3], base[0], tip), (255, 238, 150))
    # a warm pool at the base, not a wooden platform
    scene.add_face(((x - 18, y - 18, 0.7), (x + 18, y - 18, 0.7),
                    (x + 18, y + 18, 0.7), (x - 18, y + 18, 0.7)),
                   (186, 64, 20))


# ---------------------------------------------------------------------------
# projectiles and muzzle flashes
# ---------------------------------------------------------------------------
_PROJECTILE_CACHE: dict = {}


def _projectile_image(arrow=False, owner="player"):
    key = ("arrow" if arrow else "bullet", owner)
    got = _PROJECTILE_CACHE.get(key)
    if got is not None:
        return got
    if arrow:
        s = pygame.Surface((28, 8), pygame.SRCALPHA)
        pygame.draw.line(s, (112, 76, 44), (1, 4), (24, 4), 3)
        pygame.draw.line(s, (238, 236, 222), (24, 1), (28, 4), 2)
        pygame.draw.line(s, (238, 236, 222), (24, 7), (28, 4), 2)
        pygame.draw.line(s, (220, 218, 204), (2, 1), (8, 4), 1)
        pygame.draw.line(s, (220, 218, 204), (2, 7), (8, 4), 1)
    else:
        s = pygame.Surface((18, 8), pygame.SRCALPHA)
        col = (255, 212, 92) if owner == "player" else (255, 112, 66)
        for i, a in ((0, 20), (1, 50), (2, 95)):
            gs = pygame.Surface((18, 8), pygame.SRCALPHA)
            pygame.draw.ellipse(gs, (*col, a), (i, i, 18 - i * 2, 8 - i * 2))
            s.blit(gs, (0, 0))
        pygame.draw.line(s, (255, 252, 220), (5, 4), (15, 4), 2)
    _PROJECTILE_CACHE[key] = s
    return s


def add_projectiles(scene, g):
    combat = getattr(g, "combat", None)
    if combat is None:
        return
    try:
        for b in list(getattr(combat, "bullets", ()) or ()):
            img = _projectile_image(bool(getattr(b, "arrow", False)),
                                    getattr(b, "owner", "player"))
            scene.add_float_sprite(img, float(b.x), float(b.y), 44.0,
                                   8.0, ax=img.get_width() * 0.5,
                                   ay=img.get_height() * 0.5)
        for x, y, _ang, ttl, owner in list(getattr(combat, "flashes", ()) or ()):
            k = max(0.0, min(1.0, float(ttl) / 0.07))
            if k <= 0.0:
                continue
            rad = int(4 + 14 * k)
            img = pygame.Surface((rad * 2, rad * 2), pygame.SRCALPHA)
            col = (255, 224, 120) if owner == "player" else (255, 142, 80)
            for r, a in ((rad, 45), (max(2, rad - 3), 100),
                         (max(1, rad - 7), 220)):
                pygame.draw.circle(img, (*col, a), (rad, rad), r)
            scene.add_float_sprite(img, float(x), float(y), 55.0,
                                   float(rad * 2),
                                   ax=rad, ay=rad)
        for x, y, _vx, _vy, life, colour in list(getattr(combat, "impacts", ()) or ()):
            sz = max(2, int(2 + 5 * float(life)))
            img = pygame.Surface((sz * 2, sz * 2), pygame.SRCALPHA)
            pygame.draw.circle(img, tuple(colour), (sz, sz), sz)
            scene.add_float_sprite(img, float(x), float(y), 34.0,
                                   float(sz * 2), ax=sz, ay=sz)
    except Exception:
        pass


# ---------------------------------------------------------------------------
# scene assembly
# ---------------------------------------------------------------------------
def _behind(scene, x: float, y: float, radius: float = 0.0) -> bool:
    """Cheap object-level cull before generating/projecting its faces."""
    dx, dy = float(x) - scene.ex, float(y) - scene.ey
    cz = scene.fwd[0] * dx + scene.fwd[1] * dy
    if cz < -max(32.0, radius):
        return True
    side = abs(scene.right[0] * dx + scene.right[1] * dy)
    return side > max(120.0, radius + cz * 1.75)


def add_fence_rect(scene, g, rect, gate=False):
    """A real rail fence/gate on the ground, not an invisible collider."""
    try:
        x0, y0, x1, y1 = rect.left, rect.top, rect.right, rect.bottom
        cx, cy = (x0 + x1) * 0.5, (y0 + y1) * 0.5
        if math.hypot(cx - scene.ex, cy - scene.ey) > 1200.0:
            return
        if _behind(scene, cx, cy, max(rect.w, rect.h) + 20.0):
            return
        horizontal = rect.w >= rect.h
        key = ("fenceviz", x0, y0, x1, y1, bool(gate))
        cache = _cache(g)
        faces = cache.get(key)
        if faces is None:
            faces = []
            wood_d, wood = (78, 50, 28), (142, 96, 52)
            if horizontal:
                length = rect.w
                faces += _box(cx, cy, 0, length, 5, 8, wood_d)
                faces += _box(cx, cy - 4, 22, length, 4, 4, wood)
                faces += _box(cx, cy + 4, 22, length, 4, 4, wood)
                for px in (x0 + 6, x1 - 6):
                    faces += _box(px, cy, 0, 8, 8, 34, wood_d)
                    faces += _box(px, cy, 32, 10, 10, 3, wood)
            else:
                length = rect.h
                faces += _box(cx, cy, 0, 5, length, 8, wood_d)
                faces += _box(cx - 4, cy, 22, 4, length, 4, wood)
                faces += _box(cx + 4, cy, 22, 4, length, 4, wood)
                for py in (y0 + 6, y1 - 6):
                    faces += _box(cx, py, 0, 8, 8, 34, wood_d)
                    faces += _box(cx, py, 32, 10, 10, 3, wood)
            cache[key] = faces
        _add_faces(scene, faces)
    except Exception:
        pass


def add_built_props(scene, g):
    """Chests, signs, feed boxes, corpses, ore, wild plants and ships."""
    # chests
    for ch in list(getattr(g, "built_chests", ()) or ()):
        x, y = float(getattr(ch, "x", 0.0)), float(getattr(ch, "y", 0.0))
        if math.hypot(x - scene.ex, y - scene.ey) > 1400.0 or _behind(scene, x, y, 26):
            continue
        key = ("chestviz", id(ch))
        faces = _cache(g).get(key)
        if faces is None:
            faces = _box(x, y, 0, 28, 28, 18, (128, 88, 50))
            faces += _box(x, y, 17, 30, 30, 5, (158, 112, 64))
            faces += _box(x, y, 19, 5, 31, 2, (72, 52, 32))
            faces += _box(x, y, 21, 7, 7, 4, (216, 190, 100))
            _cache(g)[key] = faces
        _add_faces(scene, faces)
    # sign-posts
    for sg in list(getattr(g, "built_signs", ()) or ()):
        x, y = float(getattr(sg, "x", 0.0)), float(getattr(sg, "y", 0.0))
        if math.hypot(x - scene.ex, y - scene.ey) > 1200.0 or _behind(scene, x, y, 18):
            continue
        key = ("signviz", id(sg))
        faces = _cache(g).get(key)
        if faces is None:
            faces = _box(x, y, 0, 6, 6, 38, (112, 76, 44))
            faces += _box(x, y, 31, 26, 4, 15, (162, 122, 72))
            faces += _box(x, y, 36, 21, 5, 2, (216, 190, 120))
            _cache(g)[key] = faces
        _add_faces(scene, faces)
    # feed boxes
    for fb in list(getattr(g, "built_foodboxes", ()) or ()):
        x, y = float(getattr(fb, "x", 0.0)), float(getattr(fb, "y", 0.0))
        if math.hypot(x - scene.ex, y - scene.ey) > 1200.0 or _behind(scene, x, y, 18):
            continue
        key = ("foodboxviz", id(fb))
        faces = _cache(g).get(key)
        if faces is None:
            faces = _box(x, y, 0, 28, 20, 7, (110, 76, 46))
            faces += _box(x, y, 5, 22, 14, 7, (174, 132, 78))
            faces += _box(x, y, 11, 23, 15, 2, (188, 168, 96))
            _cache(g)[key] = faces
        _add_faces(scene, faces)
    # bodies: a low-poly body lying on the ground, not a vertical card
    try:
        import corpse as _corpse
        now = float(getattr(g, "now", 0.0))
        for c in list(getattr(_corpse, "CORPSES", ()) or ()):
            if g.world.is_ocean(c.x, c.y) or c.is_gone(now):
                continue
            if math.hypot(c.x - scene.ex, c.y - scene.ey) > 900.0 or _behind(scene, c.x, c.y, 24):
                continue
            p = c.pale(now)
            def grey(col):
                return tuple(int(v + (152 - v) * p) for v in col[:3])
            body = grey(getattr(c, "clothing", (142, 100, 66)))
            skin = grey((216, 172, 132))
            fx, fy = getattr(c, "facing", (0.0, 1.0))
            ang = math.atan2(fy, fx) - math.pi / 2.0
            # torso, head, arms and legs laid out along the facing axis
            faces = _box(c.x, c.y, 1.5, 13, 25, 7, body, ang)
            hx, hy = c.x + fx * 13.0, c.y + fy * 13.0
            faces += _box(hx, hy, 2.0, 8, 8, 7, skin, ang)
            for side in (-1.0, 1.0):
                ax = c.x - fy * side * 8.0
                ay = c.y + fx * side * 8.0
                faces += _box(ax - fx * 3.0, ay - fy * 3.0, 1.0,
                              4, 14, 4, body, ang)
                lx = c.x - fx * 14.0 - fy * side * 5.0
                ly = c.y - fy * 14.0 + fx * side * 5.0
                faces += _box(lx, ly, 1.0, 4, 14, 4, body, ang)
            # dead face: dark eye sockets facing up
            faces += _box(hx + fx * 2.0, hy + fy * 2.0, 8.0,
                          5, 2, 1, (42, 32, 28), ang)
            _add_faces(scene, faces)
    except Exception:
        pass
    # wild crops
    try:
        import wildcrop as _wild
        import crop as _crop
        vis = _wild.visible(g.world, getattr(g, "visible_villages", ()),
                            scene.ex - 800, scene.ey - 800, 1600, 1600, pad=80)
        for x, y, kind, stage in vis:
            if g.world.is_ocean(x, y):
                continue
            if math.hypot(x - scene.ex, y - scene.ey) > 900.0 or _behind(scene, x, y, 24):
                continue
            age = (stage + 0.4) * _crop.GROW_SECONDS / 4.0
            img = _crop_sprite(g, kind, age, None, False)
            scene.add_sprite(img, x, y, 40.0, ax=32.0, ay=84.0)
    except Exception:
        pass
    # ore seams
    try:
        for chunk in (g.ore_field.visible(scene.ex - 900, scene.ey - 900, 1800, 1800)
                      if getattr(g, "ore_field", None) is not None else ()):
            if g.world.is_ocean(chunk.x, chunk.y):
                continue
            if math.hypot(chunk.x - scene.ex, chunk.y - scene.ey) > 900.0 or _behind(scene, chunk.x, chunk.y, 30):
                continue
            key = ("oreviz", chunk.variant, round(float(chunk.x), 1),
                   round(float(chunk.y), 1))
            faces = _cache(g).get(key)
            if faces is None:
                col = (92, 96, 104)
                faces = _box(chunk.x, chunk.y, 0, 34, 28, 20, (72, 76, 80))
                faces += _box(chunk.x - 5, chunk.y - 3, 16, 18, 14, 13, col)
                faces += _box(chunk.x + 7, chunk.y + 5, 10, 12, 10, 10, (130, 86, 56))
                _cache(g)[key] = faces
            _add_faces(scene, faces)
    except Exception:
        pass


def add_ship(scene, g):
    """The crown's ship as an actual low-poly vessel at the coast."""
    try:
        x, y = g.ship_pos()
    except Exception:
        return
    if math.hypot(float(x) - scene.ex, float(y) - scene.ey) > 3000.0:
        return
    if _behind(scene, float(x), float(y), 130.0):
        return
    x, y = float(x), float(y)
    dark, wood, pale = (64, 44, 28), (106, 68, 40), (176, 142, 94)
    sail = (224, 218, 194)
    faces = _box(x, y, 0.0, 112, 34, 15, dark)
    faces += _box(x, y, 11.0, 102, 28, 5, wood)
    faces += _box(x + 27, y, 8.0, 20, 22, 18, pale)
    faces += _box(x - 38, y, 10.0, 18, 20, 8, wood)
    # masts
    faces += _box(x, y, 14.0, 4, 4, 100, dark)
    faces += _box(x + 36, y, 14.0, 3, 3, 68, dark)
    # sails, real world quads
    scene.add_face(((x - 12, y, 102), (x - 12, y, 42),
                    (x - 38, y, 48), (x - 38, y, 96)), sail)
    scene.add_face(((x - 12, y, 102), (x + 26, y, 96),
                    (x + 26, y, 52), (x - 12, y, 42)), sail)
    scene.add_face(((x + 38, y, 70), (x + 38, y, 30),
                    (x + 58, y, 36), (x + 58, y, 66)), sail)
    # bowsprit and flag
    faces += _box(x - 60, y, 13.0, 28, 2, 2, dark)
    scene.add_face(((x, y, 114), (x, y, 104), (x + 18, y, 108)),
                   (188, 62, 52))
    _add_faces(scene, faces)


def build_scene(g, fwd, right, up, ex, ey, include_ground=True,
                include_trees=True):
    scene = Scene(fwd, right, up, ex, ey, bool(getattr(g, "night", False)))
    _bp = {}
    _bt = [__import__("time").perf_counter()]
    def _mark(name):
        _n = __import__("time").perf_counter()
        _bp[name] = round((_n - _bt[0]) * 1000.0, 2)
        _bt[0] = _n
    # trees -- nearest first, with a cap; the wider list is for collision too
    if include_trees:
        trees = list(getattr(g, "view3d_trees", ()) or getattr(g, "view_trees", ()) or ())
    else:
        trees = []
    _world = getattr(g, "world", None)
    _ocean = (lambda x, y: bool(_world.is_ocean(x, y))) if _world is not None else (lambda x, y: False)
    trees = [t for t in trees
             if not getattr(t, "felled", False)
             or True]                        # stumps are visible too
    trees = [t for t in trees if not _ocean(t.x, t.y)]
    trees.sort(key=lambda t: (float(t.x) - ex) ** 2 + (float(t.y) - ey) ** 2)
    for t in trees[:140]:
        d = math.hypot(float(t.x) - ex, float(t.y) - ey)
        if _behind(scene, float(t.x), float(t.y),
                   max(20.0, float(getattr(t, "canopy_r", 20.0)) * 2.0)):
            continue
        # DETAIL NEAR, A CHEAP CARD FAR AWAY.  Full low-poly trees are
        # expensive; a distant tree is two dozen pixels tall, so its old
        # sprite is both faster and just as readable.
        # Every visible tree is real low-poly geometry.  The old 2D card
        # appeared before the player got close, so a tree visibly changed
        # model while walking toward it.
        if d <= 2200.0:
            add_tree(scene, g, t)
    _mark("trees")
    houses = []
    for v in getattr(g, "visible_villages", ()) or ():
        houses.extend(getattr(v, "houses", ()) or ())
    houses.extend(getattr(g, "built_houses", ()) or ())
    for h in houses:
        if _ocean(h.x, h.y):
            continue
        if _behind(scene, float(h.x), float(h.y),
                   max(80.0, float(getattr(h, "w", 100)) + float(getattr(h, "h", 90)))):
            continue
        add_house(scene, g, h)
    works = []
    for v in getattr(g, "visible_villages", ()) or ():
        works.extend(getattr(v, "workplaces", ()) or ())
    works.extend(getattr(g, "placed_work", ()) or ())
    for wp in works:
        if _ocean(wp.x, wp.y):
            continue
        if _behind(scene, float(wp.x), float(wp.y),
                   max(60.0, float(getattr(wp, "w", 64)) + float(getattr(wp, "h", 64)))):
            continue
        add_workplace(scene, g, wp)
        if getattr(wp, "kind", "") == "fireplace":
            add_fire(scene, wp, float(getattr(g, "now", 0.0)))
    _mark("houses_work")
    if include_ground:
        add_ground_blocks(scene, g)
        _mark("ground")
        add_ground_scatter(scene, g)
        _mark("scatter")
    add_built_blocks(scene, g)
    for _r in (getattr(g, "built_fences", ()) or ()):
        add_fence_rect(scene, g, _r)
    for _r in (getattr(g, "camp_walls", ()) or ()):
        add_fence_rect(scene, g, _r)
    for _r in (getattr(g, "built_gates", ()) or ()):
        add_fence_rect(scene, g, _r, gate=True)
    add_built_props(scene, g)
    add_ship(scene, g)
    add_crops(scene, g)
    if include_ground:
        add_ground_target(scene, g)
    add_projectiles(scene, g)
    _mark("rest")
    g._v3_build_profile = _bp
    return scene


# ---------------------------------------------------------------------------
# first-person hands / held item, in camera space
# ---------------------------------------------------------------------------
def _vm_box(cx, cy, cz, w, h, d, color):
    hw, hh, hd = w * 0.5, h * 0.5, d * 0.5
    b = [(cx - hw, cy - hh, cz - hd), (cx + hw, cy - hh, cz - hd),
         (cx + hw, cy - hh, cz + hd), (cx - hw, cy - hh, cz + hd)]
    t = [(x, cy + hh, z) for (x, _y, z) in b]
    p = b + t
    faces = [(p[0], p[1], p[2], p[3]), (p[7], p[6], p[5], p[4]),
             (p[0], p[4], p[5], p[1]), (p[1], p[5], p[6], p[2]),
             (p[2], p[6], p[7], p[3]), (p[3], p[7], p[4], p[0])]
    return [(f, color) for f in faces]


def _vm_cyl(cx, cy, cz, r, h, sides, color):
    out = []
    ring0, ring1 = [], []
    for i in range(sides):
        a = i * 2.0 * math.pi / sides
        x, y = math.cos(a) * r, math.sin(a) * r
        ring0.append((cx + x, cy + y, cz))
        ring1.append((cx + x, cy + y, cz + h))
    for i in range(sides):
        j = (i + 1) % sides
        out.append(((ring0[i], ring0[j], ring1[j], ring1[i]), color))
    out.append((tuple(reversed(ring1)), color))
    return out


def _vm_prism(outline, z0, z1, color):
    """Extrude a 2-D camera-space outline along z, with front/back/sides."""
    out = []
    n = len(outline)
    front = tuple((x, y, z1) for (x, y) in outline)
    back = tuple((x, y, z0) for (x, y) in outline)
    out.append((front, color))
    out.append((tuple(reversed(back)), color))
    for i in range(n):
        j = (i + 1) % n
        side = ((outline[i][0], outline[i][1], z0),
                (outline[j][0], outline[j][1], z0),
                (outline[j][0], outline[j][1], z1),
                (outline[i][0], outline[i][1], z1))
        out.append((side, color))
    return out


def _rot_x(p, cy, cz, a):
    c, s = math.cos(a), math.sin(a)
    y, z = p[1] - cy, p[2] - cz
    return (p[0], cy + y * c - z * s, cz + y * s + z * c)


def _rot_z(p, cx, cy, a):
    c, s = math.cos(a), math.sin(a)
    x, y = p[0] - cx, p[1] - cy
    return (cx + x * c - y * s, cy + x * s + y * c, p[2])


def _item_faces(item_id, empty=False, bow_charge=0.0):
    if empty or not item_id:
        return _vm_box(14, -24, 55, 10, 16, 10, (184, 132, 94)) + \
               _vm_box(-2, -29, 55, 8, 13, 10, (174, 122, 86))
    if item_id in ("axe", "pickaxe", "shovel"):
        wood, metal = (124, 82, 46), (176, 182, 190)
        if item_id == "axe":
            # A heavier, more deliberate axe: wrapped grip, eye, poll and a
            # broad curved bit.  It is its own shape, not a rotated icon.
            out = _vm_box(0, -18, 55, 5.0, 58, 5.0, wood)
            for gy in (4, -5, -14):
                out += _vm_box(0, gy, 55, 5.6, 2.0, 5.3, (70, 44, 28))
            out += _vm_box(0, -2, 55, 11, 12, 11, (190, 132, 92))
            out += _vm_box(0, -45, 55, 9, 13, 9, metal)
            # the poll (back of the head)
            out += _vm_box(-8, -45, 55, 7, 10, 7, (146, 152, 160))
            # the bit, extruded as a real blade profile
            blade = [(3, -51), (18, -49), (26, -39), (22, -30),
                     (12, -27), (4, -33)]
            out += _vm_prism(blade, 51.0, 59.0, (194, 200, 208))
            edge = [(21, -39), (26, -39), (22, -30), (18, -31)]
            out += _vm_prism(edge, 50.5, 59.5, (238, 240, 244))
            out += _vm_box(0, -37, 55, 5, 3, 5, (96, 100, 108))
            return out
        out = _vm_box(0, -18, 55, 3.5, 40, 3.5, wood)
        out += _vm_box(0, -2, 55, 9, 10, 9, (190, 132, 92))
        if item_id == "pickaxe":
            out += _vm_box(0, -40, 55, 25, 4, 4, metal)
            out += _vm_box(-11, -38, 55, 4, 8, 4, metal)
            out += _vm_box(11, -38, 55, 4, 8, 4, metal)
        else:
            out += _vm_box(0, -40, 55, 13, 10, 3, metal)
        return out
    if item_id == "bow":
        # A bent wooden bow with a pale string and a wrapped grip.
        limb_r = [(5, -4, 55), (10, -18, 55), (13, -32, 55),
                  (12, -46, 55), (7, -56, 55)]
        limb_l = [(-x, y, z) for (x, y, z) in reversed(limb_r)]
        out = _vm_prism([(x, y) for (x, y, _z) in limb_r], 52.0, 58.0,
                        (112, 74, 42))
        out += _vm_prism([(x, y) for (x, y, _z) in limb_l], 52.0, 58.0,
                         (112, 74, 42))
        out += _vm_box(0, -9, 55, 7, 8, 7, (160, 112, 68))
        out += _vm_box(0, -1, 55, 9, 9, 9, (190, 132, 92))
        out += _vm_box(0, -55, 55, 1, 48, 1.2, (224, 224, 210))
        pull = max(0.0, min(1.0, float(bow_charge) / 1.1))
        if pull > 0.02:
            # The nock and arrow slide back as the string is drawn.
            nx = -7.0 - 15.0 * pull
            out += _vm_box(nx, -30.0, 55, 20, 1.8, 1.8, (156, 106, 60))
            out += _vm_box(nx - 13.0, -30.0, 55, 5, 4.5, 3.0, (226, 228, 232))
            out += _vm_box(nx + 10.0, -30.0, 55, 1.2, 9.0, 1.2, (220, 218, 198))
        return out
    if item_id in ("musket", "rifle", "double_shot", "shotgun"):
        wood, metal = (98, 62, 36), (142, 146, 154)
        if item_id == "musket":
            out = _vm_box(0, -14, 56, 8, 9, 30, wood)
            out += _vm_box(0, -15, 76, 4, 4, 40, metal)
            out += _vm_box(0, -21, 67, 2, 3, 8, metal)
            out += _vm_box(0, -3, 57, 9, 10, 9, (176, 120, 82))
        elif item_id == "double_shot":
            out = _vm_box(0, -14, 56, 10, 9, 26, wood)
            out += _vm_box(-4, -15, 73, 4, 4, 38, metal)
            out += _vm_box(4, -15, 73, 4, 4, 38, metal)
            out += _vm_box(0, -21, 66, 3, 3, 8, metal)
            out += _vm_box(0, -3, 57, 9, 10, 9, (176, 120, 82))
        else:
            out = _vm_box(0, -14, 56, 7, 8, 34, wood)
            out += _vm_box(0, -15, 78, 3.5, 3.5, 48, metal)
            out += _vm_box(0, -22, 70, 2, 3, 9, metal)
            out += _vm_box(0, -4, 57, 8, 9, 9, (176, 120, 82))
        return out
    if item_id in ("bottle", "beer", "liqueur", "mezcal", "steelka",
                   "banana_liqueur", "braggot", "chocolate_stout",
                   "steel_ale", "steelworm", "bananale", "melomel",
                   "cactus_mead"):
        col = (124, 74, 46)
        if item_id in ("liqueur", "banana_liqueur"):
            col = (126, 50, 78)
        return _vm_cyl(0, -16, 56, 7, 22, 8, col) + \
               _vm_box(0, -2, 56, 10, 10, 10, (186, 130, 90))
    # A generic object: still a solid, shaded object in the hand.
    return _vm_box(0, -20, 56, 15, 22, 12, (128, 112, 82)) + \
           _vm_box(0, -2, 56, 9, 10, 9, (190, 132, 92))


_BOW_TEX_CACHE: dict = {}


def _bow_texture(pull: float):
    """A low-resolution side-view bow texture: stick left, string right."""
    key = int(max(0.0, min(1.0, pull)) * 10.0)
    got = _BOW_TEX_CACHE.get(key)
    if got is not None:
        return got
    s = pygame.Surface((64, 96), pygame.SRCALPHA)
    curve = [(33, 5), (22, 15), (15, 28), (12, 48), (15, 68),
             (22, 81), (33, 91)]
    pygame.draw.lines(s, (54, 32, 18), False, curve, 8)
    pygame.draw.lines(s, (128, 83, 43), False, curve, 5)
    pygame.draw.lines(s, (174, 116, 60), False, curve, 2)
    pygame.draw.circle(s, (54, 32, 18), curve[0], 5)
    pygame.draw.circle(s, (54, 32, 18), curve[-1], 5)
    # grip on the stick
    pygame.draw.rect(s, (78, 48, 26), (14, 38, 14, 12))
    pygame.draw.rect(s, (152, 100, 52), (16, 40, 10, 8))
    # string: tip -> nock -> tip, nock pulled right as the bow is charged
    nx = 38 + 9 * pull
    pygame.draw.line(s, (222, 220, 200), (33, 5), (int(nx), 48), 2)
    pygame.draw.line(s, (222, 220, 200), (int(nx), 48), (33, 91), 2)
    # arrow pointing forward/right
    pygame.draw.line(s, (92, 60, 32), (int(nx), 48), (62, 48), 4)
    pygame.draw.line(s, (154, 104, 58), (int(nx), 48), (62, 48), 2)
    pygame.draw.polygon(s, (218, 224, 232), [(62, 48), (54, 43), (54, 53)])
    pygame.draw.line(s, (224, 220, 204), (int(nx), 48), (int(nx) - 6, 44), 2)
    pygame.draw.line(s, (224, 220, 204), (int(nx), 48), (int(nx) - 6, 52), 2)
    # hand at the grip
    pygame.draw.rect(s, (188, 130, 90), (26, 43, 12, 12), border_radius=3)
    pygame.draw.rect(s, (120, 78, 50), (26, 43, 12, 12), 1, border_radius=3)
    _BOW_TEX_CACHE[key] = s
    return s


_BOW_ARROW_PIXELS = None


def _bow_arrow_pixels():
    """A deliberately chunky pixel arrow, not a smooth vector/icon."""
    global _BOW_ARROW_PIXELS
    if _BOW_ARROW_PIXELS is not None:
        return _BOW_ARROW_PIXELS
    s = pygame.Surface((48, 12), pygame.SRCALPHA)
    # shaft
    pygame.draw.rect(s, (104, 68, 36), (7, 5, 33, 3))
    pygame.draw.rect(s, (174, 122, 66), (9, 5, 28, 1))
    # fletching: two feather blocks at the tail
    pygame.draw.rect(s, (238, 236, 222), (1, 2, 10, 3))
    pygame.draw.rect(s, (238, 236, 222), (1, 7, 10, 3))
    pygame.draw.rect(s, (204, 202, 190), (1, 4, 8, 1))
    pygame.draw.rect(s, (204, 202, 190), (1, 7, 8, 1))
    # dark separations keep the fletching readable at low resolution
    pygame.draw.line(s, (110, 72, 42), (8, 2), (8, 4), 1)
    pygame.draw.line(s, (110, 72, 42), (8, 7), (8, 10), 1)
    # chunky metal head
    pygame.draw.polygon(s, (214, 220, 228),
                        [(37, 2), (47, 5), (47, 7), (37, 10)])
    pygame.draw.polygon(s, (244, 246, 248),
                        [(40, 4), (47, 5), (47, 7), (40, 8)], 1)
    _BOW_ARROW_PIXELS = s
    return s


_AXE_TEX = None


def _axe_texture():
    """Low-resolution side-view axe, for a Minecraft-like 3D item plane."""
    global _AXE_TEX
    if _AXE_TEX is not None:
        return _AXE_TEX
    s = pygame.Surface((64, 96), pygame.SRCALPHA)
    wood_d, wood, wood_l = (62, 40, 24), (122, 82, 44), (176, 118, 62)
    steel_d, steel, edge = (78, 84, 92), (168, 176, 186), (236, 240, 244)
    # diagonal handle (bottom-right to top-left)
    pygame.draw.line(s, wood_d, (47, 91), (27, 26), 9)
    pygame.draw.line(s, wood, (47, 91), (27, 26), 6)
    pygame.draw.line(s, wood_l, (45, 88), (30, 36), 2)
    # grip wraps
    for k in range(3):
        yy = 68 + k * 7
        pygame.draw.line(s, (70, 44, 26), (42 - k * 2, yy), (50 - k * 2, yy + 1), 2)
    # chunky eye / poll
    pygame.draw.rect(s, steel_d, (21, 18, 18, 16), border_radius=2)
    pygame.draw.rect(s, steel, (23, 20, 14, 12), border_radius=1)
    # curved blade profile
    blade = [(23, 10), (13, 13), (5, 22), (7, 33), (17, 35),
             (27, 31), (30, 24)]
    pygame.draw.polygon(s, steel_d, blade)
    pygame.draw.polygon(s, steel, [(x + 1, y + 1) for (x, y) in blade])
    pygame.draw.polygon(s, edge, [(17, 14), (8, 22), (10, 31), (17, 32)])
    # dark outline pixels / eye hole
    pygame.draw.polygon(s, (45, 42, 42), [(23, 10), (13, 13), (5, 22),
                                          (7, 33), (17, 35), (27, 31),
                                          (30, 24)], 1)
    pygame.draw.circle(s, (36, 34, 32), (29, 25), 3)
    _AXE_TEX = s
    return s


_AXE_SURF_CACHE: dict = {}


def _homography(src, dst):
    """Map source rectangle corners to destination corners."""
    A = []
    b = []
    for (x, y), (u, v) in zip(src, dst):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y])
        b.append(u)
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y])
        b.append(v)
    h = np.linalg.solve(np.asarray(A, np.float64), np.asarray(b, np.float64))
    return np.array([[h[0], h[1], h[2]],
                     [h[3], h[4], h[5]],
                     [h[6], h[7], 1.0]], dtype=np.float64)


def _axe_item_surface(w: int, h: int):
    """A true perspective-mapped pixel axe item surface, cached per size."""
    key = (int(w), int(h))
    got = _AXE_SURF_CACHE.get(key)
    if got is not None:
        return got
    # Full axe texture; the lower handle simply leaves the bottom of the
    # screen instead of being clipped inside the texture.
    tex = _axe_texture()
    tw, th = tex.get_size()
    # Large in the right third, angled forward/away from the camera.
    focal = min(w, h) / (2.0 * math.tan(math.radians(78.0) * 0.5))
    base = (0.90, -0.35, 0.85)
    yaw = 0.50
    ca, sa = math.cos(yaw), math.sin(yaw)

    def proj(lx, ly):
        x, z = lx * ca, -lx * sa
        x += base[0]
        y = base[1] + ly
        z += base[2]
        return (w * 0.5 + focal * x / z,
                h * 0.5 - focal * y / z)

    tl = proj(-0.50, 1.00)
    tr = proj(0.50, 1.00)
    br = proj(0.50, -1.00)
    bl = proj(-0.50, -1.00)
    minx, maxx = int(math.floor(min(q[0] for q in (tl, tr, br, bl)))), \
        int(math.ceil(max(q[0] for q in (tl, tr, br, bl))))
    miny, maxy = int(math.floor(min(q[1] for q in (tl, tr, br, bl)))), \
        int(math.ceil(max(q[1] for q in (tl, tr, br, bl))))
    dw, dh = max(1, maxx - minx + 1), max(1, maxy - miny + 1)
    # inverse homography: destination pixel -> source texture pixel
    H = _homography([(0, 0), (tw, 0), (tw, th), (0, th)],
                    [tl, tr, br, bl])
    Hi = np.linalg.inv(H)
    xs = np.arange(minx, maxx + 1, dtype=np.float64)
    ys = np.arange(miny, maxy + 1, dtype=np.float64)
    X, Y = np.meshgrid(xs, ys)
    den = Hi[2, 0] * X + Hi[2, 1] * Y + Hi[2, 2]
    with np.errstate(divide='ignore', invalid='ignore'):
        u = (Hi[0, 0] * X + Hi[0, 1] * Y + Hi[0, 2]) / den
        v = (Hi[1, 0] * X + Hi[1, 1] * Y + Hi[1, 2]) / den
    mask = (den > 1e-9) & (u >= 0) & (u < tw) & (v >= 0) & (v < th)
    arr3 = pygame.surfarray.array3d(tex)
    alpha = pygame.surfarray.array_alpha(tex)
    rgba = np.zeros((tw, th, 4), dtype=np.uint8)
    rgba[..., :3] = arr3
    rgba[..., 3] = alpha
    sx = np.clip(u.astype(np.int32), 0, tw - 1)
    sy = np.clip(v.astype(np.int32), 0, th - 1)
    out = np.zeros((dh, dw, 4), dtype=np.uint8)
    vals = rgba[sx, sy]
    out[mask] = vals[mask]
    # pygame surfarray is x-major
    surf = pygame.Surface((dw, dh), pygame.SRCALPHA)
    surfarr = pygame.surfarray.pixels3d(surf)
    surfa = pygame.surfarray.pixels_alpha(surf)
    surfarr[:] = out[..., :3].swapaxes(0, 1)
    surfa[:] = out[..., 3].swapaxes(0, 1)
    del surfarr, surfa
    _AXE_SURF_CACHE[key] = (surf, minx, miny, swing_pivot(tl, tr, br, bl))
    return _AXE_SURF_CACHE[key]


def swing_pivot(tl, tr, br, bl):
    return (br[0], br[1])



_WATERING_TEX = None


def _watering_can_texture():
    """A real little watering can: body, handle, spout and rose."""
    global _WATERING_TEX
    if _WATERING_TEX is not None:
        return _WATERING_TEX
    s = pygame.Surface((64, 84), pygame.SRCALPHA)
    dark, steel, hi = (56, 78, 78), (94, 150, 142), (180, 224, 208)
    # spout
    pygame.draw.line(s, dark, (10, 38), (2, 58), 7)
    pygame.draw.line(s, steel, (10, 38), (2, 58), 4)
    pygame.draw.circle(s, hi, (2, 59), 5)
    pygame.draw.circle(s, dark, (2, 59), 5, 1)
    # body
    body = pygame.Rect(16, 28, 38, 38)
    pygame.draw.rect(s, dark, body, border_radius=8)
    pygame.draw.rect(s, steel, body.inflate(-3, -3), border_radius=7)
    pygame.draw.rect(s, hi, (20, 33, 13, 5), border_radius=2)
    # top handle
    pygame.draw.arc(s, dark, (18, 8, 30, 33), 3.25, 6.2, 6)
    pygame.draw.arc(s, hi, (20, 11, 26, 28), 3.25, 6.2, 2)
    # rose holes and rim
    pygame.draw.line(s, dark, (19, 24), (51, 24), 3)
    pygame.draw.line(s, hi, (22, 23), (48, 23), 1)
    for k in range(4):
        pygame.draw.circle(s, (205, 238, 222), (22 + k * 7, 36), 1)
    pygame.draw.rect(s, dark, body, 2, border_radius=8)
    _WATERING_TEX = s
    return s


_PICKAXE_TEX = None


def _pickaxe_texture():
    """A low-resolution double-headed pickaxe, drawn as a held tool."""
    global _PICKAXE_TEX
    if _PICKAXE_TEX is not None:
        return _PICKAXE_TEX
    s = pygame.Surface((64, 96), pygame.SRCALPHA)
    wood_d, wood, wood_l = (62, 40, 24), (122, 82, 44), (176, 118, 62)
    steel_d, steel, edge = (68, 74, 82), (154, 162, 174), (238, 242, 248)
    # handle and grip
    pygame.draw.line(s, wood_d, (50, 94), (27, 25), 10)
    pygame.draw.line(s, wood, (50, 94), (27, 25), 7)
    pygame.draw.line(s, wood_l, (47, 88), (30, 34), 2)
    for k in range(3):
        yy = 68 + k * 7
        pygame.draw.line(s, (70, 44, 26),
                         (44 - k * 2, yy), (52 - k * 2, yy + 1), 2)
    # the head: a long curved double pick
    head = [(5, 22), (12, 13), (24, 15), (31, 10), (40, 15), (56, 10),
            (59, 19), (44, 24), (35, 22), (29, 27), (20, 24), (13, 29)]
    pygame.draw.polygon(s, steel_d, head)
    pygame.draw.polygon(s, steel, [(x + 1, y + 1) for (x, y) in head])
    pygame.draw.polygon(s, edge, [(9, 15), (17, 17), (25, 18), (30, 12),
                                  (36, 18), (48, 14), (53, 17), (39, 20),
                                  (27, 22), (17, 20)])
    pygame.draw.polygon(s, (42, 40, 40), head, 1)
    # eye and binding
    pygame.draw.circle(s, (35, 34, 34), (28, 19), 4)
    pygame.draw.circle(s, steel_d, (28, 19), 3, 1)
    for yy in (30, 34):
        pygame.draw.line(s, (55, 38, 24), (17, yy), (24, yy + 1), 2)
    _PICKAXE_TEX = s
    return s


_SHOVEL_TEX = None


def _shovel_texture():
    """A low-resolution shovel drawn as a proper held item."""
    global _SHOVEL_TEX
    if _SHOVEL_TEX is not None:
        return _SHOVEL_TEX
    s = pygame.Surface((64, 96), pygame.SRCALPHA)
    wood_d, wood, wood_l = (62, 40, 24), (122, 82, 44), (176, 118, 62)
    steel_d, steel, edge = (78, 84, 92), (168, 176, 186), (242, 246, 250)
    # long handle, lower-right to upper-left
    pygame.draw.line(s, wood_d, (50, 94), (27, 24), 10)
    pygame.draw.line(s, wood, (50, 94), (27, 24), 7)
    pygame.draw.line(s, wood_l, (47, 88), (30, 33), 2)
    for k in range(3):
        yy = 68 + k * 7
        pygame.draw.line(s, (70, 44, 26),
                         (44 - k * 2, yy), (52 - k * 2, yy + 1), 2)
    # spade blade at the top
    blade = [(19, 25), (11, 20), (8, 10), (18, 3),
             (31, 3), (40, 10), (37, 20), (29, 26)]
    pygame.draw.polygon(s, steel_d, blade)
    pygame.draw.polygon(s, steel, [(x + 1, y + 1) for (x, y) in blade])
    pygame.draw.polygon(s, edge, [(18, 4), (10, 11), (13, 19), (22, 23),
                                  (30, 10), (30, 4)])
    pygame.draw.polygon(s, (45, 42, 42), blade, 1)
    pygame.draw.circle(s, (38, 36, 34), (28, 16), 2)
    _SHOVEL_TEX = s
    return s


_ITEM_SURF_CACHE: dict = {}


def _item_view_surface(item_id: str, stack, w: int, h: int,
                       pose=None, texture=None):
    """A cached perspective-mapped pixel item plane, Minecraft-style."""
    try:
        quality = getattr(stack, "quality", None) if stack is not None else None
    except Exception:
        quality = None
    # A held item is not a picture facing the camera.  Its face is angled
    # toward the crosshair in depth, so the texture has real perspective.
    if pose is None:
        pose = ((0.58, -0.10, 0.78), 0.78, 0.31, 0.31)
    key = (str(item_id), quality, int(w), int(h), pose,
           bool(texture is not None))
    got = _ITEM_SURF_CACHE.get(key)
    if got is not None:
        return got
    if texture is not None:
        tex = texture
    else:
        try:
            import items as _items
            tex = _items.icon_for(stack, 64)
        except Exception:
            tex = None
    if tex is None:
        return None
    tex = tex.convert_alpha() if hasattr(tex, "convert_alpha") else tex
    tw, th = tex.get_size()
    focal = min(w, h) / (2.0 * math.tan(math.radians(78.0) * 0.5))
    # Lower-right, angled inward toward the crosshair like a held item.
    base, yaw, half_w, half_h = pose
    ca, sa = math.cos(yaw), math.sin(yaw)

    def proj(lx, ly):
        x = base[0] + lx * ca
        z = -lx * sa + base[2]
        y = base[1] + ly
        return (w * 0.5 + focal * x / z,
                h * 0.5 - focal * y / z)

    tl = proj(-half_w, half_h)
    tr = proj(half_w, half_h)
    br = proj(half_w, -half_h)
    bl = proj(-half_w, -half_h)
    minx = int(math.floor(min(q[0] for q in (tl, tr, br, bl))))
    maxx = int(math.ceil(max(q[0] for q in (tl, tr, br, bl))))
    miny = int(math.floor(min(q[1] for q in (tl, tr, br, bl))))
    maxy = int(math.ceil(max(q[1] for q in (tl, tr, br, bl))))
    dw, dh = max(1, maxx - minx + 1), max(1, maxy - miny + 1)
    H = _homography([(0, 0), (tw, 0), (tw, th), (0, th)],
                    [tl, tr, br, bl])
    Hi = np.linalg.inv(H)
    xs = np.arange(minx, maxx + 1, dtype=np.float64)
    ys = np.arange(miny, maxy + 1, dtype=np.float64)
    X, Y = np.meshgrid(xs, ys)
    den = Hi[2, 0] * X + Hi[2, 1] * Y + Hi[2, 2]
    with np.errstate(divide="ignore", invalid="ignore"):
        u = (Hi[0, 0] * X + Hi[0, 1] * Y + Hi[0, 2]) / den
        v = (Hi[1, 0] * X + Hi[1, 1] * Y + Hi[1, 2]) / den
    mask = (den > 1e-9) & (u >= 0) & (u < tw) & (v >= 0) & (v < th)
    arr3 = pygame.surfarray.array3d(tex)
    alpha = pygame.surfarray.array_alpha(tex)
    rgba = np.zeros((tw, th, 4), dtype=np.uint8)
    rgba[..., :3] = arr3
    rgba[..., 3] = alpha
    sx = np.clip(u.astype(np.int32), 0, tw - 1)
    sy = np.clip(v.astype(np.int32), 0, th - 1)
    out = np.zeros((dh, dw, 4), dtype=np.uint8)
    vals = rgba[sx, sy]
    out[mask] = vals[mask]
    surf = pygame.Surface((dw, dh), pygame.SRCALPHA)
    surfarr = pygame.surfarray.pixels3d(surf)
    surfa = pygame.surfarray.pixels_alpha(surf)
    surfarr[:] = out[..., :3].swapaxes(0, 1)
    surfa[:] = out[..., 3].swapaxes(0, 1)
    del surfarr, surfa
    got = (surf, minx, miny, (br[0], br[1]))
    _ITEM_SURF_CACHE[key] = got
    if len(_ITEM_SURF_CACHE) > 48:
        _ITEM_SURF_CACHE.clear()
        _ITEM_SURF_CACHE[key] = got
    return got


def _draw_item_viewmodel(g, screen, item_id: str, stack,
                        pose=None, texture=None) -> None:
    """Draw an ordinary inventory item as a held pixel-art plane."""
    w, h = screen.get_size()
    got = _item_view_surface(item_id, stack, w, h, pose=pose, texture=texture)
    if got is None:
        return
    surf, ox, oy, pivot = got
    now = pygame.time.get_ticks() / 1000.0
    try:
        moving = bool(getattr(g.player, "moving", False))
        bobx = math.sin(now * 8.0) * (2.2 if moving else 0.6)
        boby = abs(math.cos(now * 8.0)) * (2.5 if moving else 0.8)
        boby += float(getattr(g, "v3d_pitch", 0.0)) * 10.0
    except Exception:
        bobx = boby = 0.0
    try:
        swing = float(getattr(g.player, "swing_progress", 0.0) or 0.0)
    except Exception:
        swing = 0.0
    if swing > 0.0:
        ang = -0.25 + 1.45 * swing
        surf = pygame.transform.rotate(surf, math.degrees(ang))
        rect = surf.get_rect()
        rect.bottomright = (int(pivot[0]) + 6, int(pivot[1]) + 10)
        screen.blit(surf, rect)
    else:
        screen.blit(surf, (int(ox + bobx), int(oy + boby)))


def _draw_axe_viewmodel(g, screen) -> None:
    """Draw a proper perspective-mapped pixel axe; no card, no shadow box."""
    w, h = screen.get_size()
    try:
        surf, ox, oy, pivot = _axe_item_surface(w, h)
    except Exception:
        return
    try:
        swing = float(getattr(g.player, "swing_progress", 0.0) or 0.0)
    except Exception:
        swing = 0.0
    if swing > 0.0:
        # Keep the swing: rotate the cached item about its lower-right grip.
        ang = -0.35 + 1.6 * swing
        piv = (pivot[0] - ox, pivot[1] - oy)
        surf = pygame.transform.rotate(surf, math.degrees(ang))
        # Rotating changes the size; anchor the lower-right grip loosely.
        rect = surf.get_rect()
        rect.bottomright = (int(pivot[0]) + 8, int(pivot[1]) + 14)
        screen.blit(surf, rect)
    else:
        screen.blit(surf, (ox, oy))


def _bow_cube_faces(cx: float, cy: float, cz: float,
                    sx: float, sy: float, sz: float,
                    base: tuple[int, int, int]) -> list:
    """Six quads for one chunky bow-segment cube."""
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    p = [
        (cx - hx, cy - hy, cz - hz),
        (cx + hx, cy - hy, cz - hz),
        (cx + hx, cy + hy, cz - hz),
        (cx - hx, cy + hy, cz - hz),
        (cx - hx, cy - hy, cz + hz),
        (cx + hx, cy - hy, cz + hz),
        (cx + hx, cy + hy, cz + hz),
        (cx - hx, cy + hy, cz + hz),
    ]
    quads = (
        (0, 1, 2, 3),  # front
        (4, 5, 6, 7),  # back
        (0, 4, 7, 3),  # left
        (1, 5, 6, 2),  # right
        (0, 1, 5, 4),  # bottom
        (3, 2, 6, 7),  # top
    )
    return [[p[i] for i in q] for q in quads]


def _draw_bow_viewmodel(g, screen) -> None:
    """The approved chunky 3D bow stick, string, and late-spawned arrow."""
    w, h = screen.get_size()
    pull = max(0.0, min(1.0, float(getattr(g, "_v3_bow_charge", 0.0)) / 1.1))
    if pull <= 0.001:
        # The approved rest image: old sparse blocks, one dolly step closer.
        pts = []
        n = 15
        dolly = 0.34          # twice as close to the eyes as before
        for i in range(n):
            t = i / (n - 1.0) * 2.0 - 1.0
            bulge = 1.0 - t * t
            x = 0.48 - 0.19 * bulge
            y = t * 0.52
            z = (1.85 + 0.10 * (t * t)) * dolly
            pts.append((x, y, z))
        legacy = True
        step = 0.035
    else:
        # The approved drawn image: more blocks as the curve stretches,
        # continuous underlay, no per-block gaps.
        def _at(t):
            bulge = 1.0 - t * t
            x = 0.48 - 0.19 * bulge
            y = t * 0.52
            tip_pull = 0.10 - 1.40 * pull
            z = 1.85 + tip_pull * (t * t)
            return (x, y, z)
        dense = [_at(-1.0 + 2.0 * i / 4000.0) for i in range(4001)]
        pts = [dense[0]]
        last = dense[0]
        step = 0.035
        for p in dense[1:]:
            d = math.sqrt((p[0] - last[0]) ** 2 +
                          (p[1] - last[1]) ** 2 +
                          (p[2] - last[2]) ** 2)
            if d >= step:
                pts.append(p)
                last = p
        if pts[-1] != dense[-1]:
            pts.append(dense[-1])
        legacy = False
    fov = math.radians(125.0)
    focal = min(w, h) / (2.0 * math.tan(fov * 0.5))

    def proj(p):
        if p[2] <= 0.01:
            return None
        return (w * 0.5 + focal * p[0] / p[2],
                h * 0.5 - focal * p[1] / p[2])

    pts2 = [proj(p) for p in pts]
    if not legacy and len(pts2) >= 2:
        pygame.draw.lines(screen, (52, 32, 18), False, pts2, 38)
        pygame.draw.lines(screen, (126, 82, 44), False, pts2, 28)
        pygame.draw.lines(screen, (176, 118, 62), False, pts2, 8)

    ops = []
    for i, p in enumerate(pts):
        end_cube = i == 0 or i == len(pts) - 1
        if legacy:
            sx = sy = 0.095 if end_cube else 0.072
            sz = 0.085 if end_cube else 0.065
        else:
            sx = sy = 0.105 if end_cube else 0.085
            sz = 0.095 if end_cube else 0.075
        base = (126, 82, 44) if i % 2 else (142, 94, 50)
        for face in _bow_cube_faces(p[0], p[1], p[2], sx, sy, sz, base):
            n = _norm(_cross(_sub(face[1], face[0]), _sub(face[2], face[0])))
            d = abs(_dot(n, _LIGHT))
            shade = 0.50 + 0.58 * d
            col = tuple(max(0, min(255, int(v * shade))) for v in base)
            poly = [proj(q) for q in face]
            if any(q is None for q in poly):
                continue
            ops.append((sum(q[2] for q in face) / 4.0, poly, col))
    ops.sort(key=lambda op: op[0], reverse=True)
    for _z, poly, col in ops:
        pygame.draw.polygon(screen, col, poly)
        if legacy:
            pygame.draw.polygon(screen, (42, 28, 16), poly, 1)

    # THE STRING: connects the top and bottom tips of the stick and stays
    # visible in both states.  Draw it over the wood.
    if pts2 and pts2[0] is not None and pts2[-1] is not None:
        t2, b2 = pts2[0], pts2[-1]
        pygame.draw.line(screen, (42, 32, 22),
                         (int(t2[0]), int(t2[1])),
                         (int(b2[0]), int(b2[1])), 4)
        pygame.draw.line(screen, (236, 232, 214),
                         (int(t2[0]), int(t2[1])),
                         (int(b2[0]), int(b2[1])), 2)

    # THE ARROW: only once the draw is nearly finished.  Feathers sit at the
    # middle of the string; the head sits at the middle of the stick.
    if not legacy and pull >= 0.78 and len(pts) >= 3:
        top = pts[0]
        bot = pts[-1]
        smid = ((top[0] + bot[0]) * 0.5,
                (top[1] + bot[1]) * 0.5,
                (top[2] + bot[2]) * 0.5)
        bowmid = pts[len(pts) // 2]
        a = proj(smid)
        b = proj(bowmid)
        if a is not None and b is not None:
            ax, ay = a
            bx, by = b
            dx, dy = bx - ax, by - ay
            length = max(28, int(math.hypot(dx, dy)))
            ang = math.degrees(math.atan2(dy, dx))
            img = _bow_arrow_pixels()
            img = pygame.transform.scale(img, (length, max(8, length // 4)))
            img = pygame.transform.rotate(img, -ang)
            rect = img.get_rect(center=(int((ax + bx) * 0.5),
                                       int((ay + by) * 0.5)))
            screen.blit(img, rect)



def _gun_model_faces(kind: str):
    """Local-space faces for a real 3D firearm.

    X is right, Y is up, +Z points away from the eyes.  The barrel is the
    centreline of the model, so with no yaw its muzzle projects exactly onto
    the crosshair.  The stock and butt deliberately sit below and behind it.
    """
    wood = (91, 57, 32)
    wood_light = (122, 79, 43)
    wood_dark = (61, 38, 23)
    steel = (142, 147, 155)
    steel_light = (191, 196, 202)
    steel_dark = (68, 72, 79)
    brass = (166, 126, 62)
    muzzle = (27, 28, 32)

    out = []
    if kind == "rifle":
        z0, z1, radius = 0.62, 1.98, 0.022
        fore_end = 1.34
    elif kind == "musket":
        z0, z1, radius = 0.62, 1.78, 0.031
        fore_end = 1.20
    elif kind in ("double_shot", "shotgun"):
        z0, z1, radius = 0.62, 1.70, 0.027
        fore_end = 1.18
    else:
        z0, z1, radius = 0.62, 1.82, 0.028
        fore_end = 1.24

    barrel_xs = (-0.030, 0.030) if kind in ("double_shot", "shotgun") else (0.0,)
    for bx in barrel_xs:
        out += _vm_cyl(bx, 0.0, z0, radius, z1 - z0, 10, steel)
        # A dark bore, then the muzzle ring.  The ring is a short cylinder so
        # its forward cap is what the player actually sees at the business end.
        out += _vm_cyl(bx, 0.0, z1 - 0.012, radius * 0.64, 0.014, 10, muzzle)
        out += _vm_cyl(bx, 0.0, z1 - 0.055, radius * 1.28, 0.035, 10, steel_dark)
        out += _vm_cyl(bx, 0.0, z0 + 0.22, radius * 1.14, 0.045, 10, steel_light)

    # wooden fore-end under the barrel(s)
    out += _vm_box(0.0, -0.050, (z0 + fore_end) * 0.5,
                  0.095 if len(barrel_xs) > 1 else 0.075,
                  0.070, fore_end - z0, wood)
    out += _vm_box(0.0, -0.056, fore_end - 0.035, 0.088, 0.065, 0.08, wood_dark)
    # ramrod tucked under the fore-end
    out += _vm_box(0.0, -0.090, (z0 + fore_end) * 0.5 + 0.10,
                   0.014, 0.014, fore_end - z0 - 0.18, (180, 169, 142))

    # receiver / lock / trigger group
    out += _vm_box(0.0, -0.068, 0.60, 0.120 if len(barrel_xs) > 1 else 0.105,
                   0.115, 0.34, wood_light)
    out += _vm_box(0.0, -0.128, 0.66, 0.042, 0.026, 0.19, steel_dark)
    out += _vm_box(0.0, -0.105, 0.62, 0.018, 0.055, 0.026, steel_dark)
    # lock plate and hammer on the visible side
    out += _vm_box(0.050, -0.070, 0.66, 0.022, 0.065, 0.19, steel)
    out += _vm_box(-0.046, -0.035, 0.70, 0.034, 0.062, 0.038, steel_dark)
    out += _vm_box(-0.046, 0.005, 0.70, 0.040, 0.018, 0.052, brass)
    # trigger guard bow
    out += _vm_box(0.0, -0.155, 0.64, 0.038, 0.022, 0.21, steel_dark)
    out += _vm_box(0.0, -0.137, 0.755, 0.030, 0.024, 0.022, steel_dark)

    # stock, wrist, and butt.  These extend below the camera view when aimed.
    out += _vm_box(0.0, -0.155, 0.38, 0.095, 0.145, 0.36, wood)
    out += _vm_box(0.0, -0.215, 0.18, 0.125, 0.235, 0.18, wood_dark)
    out += _vm_box(0.0, -0.238, 0.54, 0.060, 0.17, 0.12, wood_light)
    out += _vm_box(0.0, -0.275, 0.34, 0.105, 0.115, 0.13, wood_dark)

    # sights, so the barrel visibly runs to the crosshair.
    out += _vm_box(0.0, radius + 0.018, z1 - 0.12, 0.020, 0.036, 0.040, steel_dark)
    out += _vm_box(0.0, radius + 0.014, 0.78, 0.038, 0.028, 0.030, steel_dark)
    if kind == "rifle":
        # a long slim rifle needs a second band and a finer front blade
        out += _vm_box(0.0, 0.052, z1 - 0.12, 0.012, 0.028, 0.018, steel_light)
        out += _vm_box(0.0, -0.055, 1.50, 0.060, 0.055, 0.045, steel_dark)
    if kind in ("double_shot", "shotgun"):
        out += _vm_box(0.0, -0.054, 1.04, 0.095, 0.060, 0.045, brass)
    return out


_GUN_VIEW_IDS = ("musket", "rifle", "double_shot", "shotgun")


def _draw_gun_viewmodel(g, screen, kind: str) -> None:
    """A perspective 3D gun, hip-held or pulled straight into the sight line."""
    w, h = screen.get_size()
    try:
        aim = max(0.0, min(1.0, float(getattr(g, "_v3_gun_aim", 0.0))))
    except Exception:
        aim = 0.0
    ease = aim * aim * (3.0 - 2.0 * aim)

    # Rest: lower-right, canted inward.  Aim: centred, flat, closer, with the
    # butt continuing below the bottom of the screen.
    tx = 0.58 * (1.0 - ease)
    ty = -0.185 * (1.0 - ease)
    tz = 0.00 + 0.020 * ease
    yaw = -0.35 * (1.0 - ease)
    roll = -0.075 * (1.0 - ease)

    # recoil kick while the gun is cooling down
    try:
        _cd = max(0.0, float(getattr(g.player, "gun_cd", 0.0)))
        kick = min(1.0, _cd / 0.22) if _cd > 0.0 else 0.0
    except Exception:
        kick = 0.0
    tz -= 0.035 * kick
    ty -= 0.008 * kick

    fov = math.radians(74.0)
    focal = min(w, h) / (2.0 * math.tan(fov * 0.5))
    cx, cy = w * 0.5, h * 0.5

    def transform(p):
        x, y, z = p
        # roll around the barrel axis
        if roll:
            c, s = math.cos(roll), math.sin(roll)
            x, y = x * c - y * s, x * s + y * c
        # yaw around the vertical
        if yaw:
            c, s = math.cos(yaw), math.sin(yaw)
            x, z = x * c + z * s, -x * s + z * c
        return (x + tx, y + ty, z + tz)

    def project(p):
        x, y, z = p
        if z <= 0.08:
            return None
        return (cx + focal * x / z, cy - focal * y / z)

    faces = []
    for face, base in _gun_model_faces(kind):
        pts = [transform(q) for q in face]
        if any(q[2] <= 0.08 for q in pts):
            continue
        n = _norm(_cross(_sub(pts[1], pts[0]), _sub(pts[2], pts[0])))
        light = abs(_dot(n, _LIGHT))
        shade = 0.44 + 0.68 * light
        col = tuple(max(0, min(255, int(v * shade))) for v in base[:3])
        poly = [project(q) for q in pts]
        if any(q is None for q in poly):
            continue
        depth = sum(q[2] for q in pts) / len(pts)
        faces.append((depth, poly, col))
    faces.sort(key=lambda item: item[0], reverse=True)
    for _depth, poly, col in faces:
        pygame.draw.polygon(screen, col, poly)
        pygame.draw.polygon(screen, (31, 25, 20), poly, 1)

    # Muzzle flash at the actual 3D muzzle, not a fixed screen coordinate.
    if kick > 0.0:
        if kind in ("double_shot", "shotgun"):
            muzzle_xs = (-0.030, 0.030)
        else:
            muzzle_xs = (0.0,)
        z_muzzle = 1.98 if kind == "rifle" else (1.78 if kind == "musket" else 1.70)
        for bx in muzzle_xs:
            pm = project(transform((bx, 0.0, z_muzzle + 0.018)))
            if pm is None:
                continue
            mx, my = int(pm[0]), int(pm[1])
            for radius, color in ((18, (255, 174, 50, 150)),
                                  (11, (255, 225, 120, 210)),
                                  (5, (255, 255, 238, 255))):
                glow = pygame.Surface((radius * 2 + 2, radius * 2 + 2),
                                      pygame.SRCALPHA)
                pygame.draw.circle(glow, color, (radius + 1, radius + 1), radius)
                screen.blit(glow, (mx - radius - 1, my - radius - 1))
            pygame.draw.line(screen, (255, 244, 190),
                             (mx - 16, my), (mx + 16, my), 2)


def draw_horse_head(g, screen) -> None:
    """The head and neck of the horse under the rider, in first person."""
    try:
        horse = getattr(g, "riding", None)
        if horse is None:
            return
        import horseart
        pal = horseart.PALETTES.get(getattr(horse, "coat", "brown"),
                                    horseart.PALETTES["brown"])
        coat = tuple(pal.get("coat", (126, 88, 56)))
        coat2 = tuple(pal.get("coat2", (164, 120, 76)))
        mane = tuple(pal.get("mane", (58, 38, 26)))
        muzzle = tuple(pal.get("muzzle", (92, 62, 44)))
        dark = tuple(pal.get("dark", (76, 52, 34)))
        eye = tuple(pal.get("eye", (24, 16, 10)))
        w, h = screen.get_size()
        focal = min(w, h) / (2.0 * math.tan(math.radians(72.0) * 0.5))
        cx, cy = w * 0.5, h * 0.5
        try:
            moving = bool(getattr(g.player, "moving", False))
            now = pygame.time.get_ticks() / 1000.0
            bob = math.sin(now * 8.5) * (4.0 if moving else 1.5)
            sway = math.sin(now * 3.3) * (1.5 if moving else 0.5)
        except Exception:
            bob = sway = 0.0

        def project(p):
            x, y, z = p
            if z <= 0.12:
                return None
            return (cx + focal * x / z, cy - focal * y / z + bob)

        faces = []

        def add(face_pts, color):
            pts = []
            for p in face_pts:
                q = project(p)
                if q is None:
                    return
                pts.append((q[0], q[1], p[2]))
            n = _norm(_cross(_sub(face_pts[1], face_pts[0]),
                             _sub(face_pts[2], face_pts[0])))
            shade = 0.45 + 0.68 * abs(_dot(n, _LIGHT))
            col = tuple(max(0, min(255, int(v * shade))) for v in color[:3])
            faces.append((sum(p[2] for p in face_pts) / len(face_pts),
                          [(q[0], q[1]) for q in pts], col))

        # neck sloping up from the rider's chest
        add([(-.20, -.50, .48), (.20, -.50, .48),
             (.16, -.12, .77), (-.16, -.12, .77)], coat)
        add([(-.20, -.50, .48), (.20, -.50, .48),
             (.20, -.50, .58), (-.20, -.50, .58)], dark)
        # head, a chunky tapered prism
        outline = [(-.17, -.20), (.17, -.20), (.20, -.02),
                   (.11, .12), (-.11, .12), (-.20, -.02)]
        for face_pts, col in _vm_prism(outline, .78, 1.04, coat):
            add(face_pts, col)
        # muzzle
        for face_pts, col in _vm_box(0, -.125, 1.12, .21, .17, .22, muzzle):
            add(face_pts, col)
        # ears
        for sx in (-.105, .105):
            for face_pts, col in _vm_box(sx + sway * .002, .12, .91,
                                         .065, .14, .10, coat2):
                add(face_pts, col)
        # mane ridge
        for face_pts, col in _vm_box(0, .035, .86, .085, .12, .32, mane):
            add(face_pts, col)
        # eyes and nostrils on the front of the face
        for sx in (-.095, .095):
            for face_pts, col in _vm_box(sx, -.055, 1.045, .045, .05, .018, eye):
                add(face_pts, col)
        for sx in (-.055, .055):
            for face_pts, col in _vm_box(sx, -.17, 1.225, .035, .032, .012, dark):
                add(face_pts, col)
        # bridle straps
        for sx in (-.15, .15):
            for face_pts, col in _vm_box(sx, -.10, 1.10, .018, .24, .018,
                                         (112, 72, 42)):
                add(face_pts, col)
        faces.sort(key=lambda item: item[0], reverse=True)
        for _depth, pts, col in faces:
            pygame.draw.polygon(screen, col, pts)
            pygame.draw.polygon(screen, (42, 30, 20), pts, 1)
        # reins, from the bit down toward the rider's hands
        try:
            a = project((-.11, -.18, 1.15))
            b = project((-.30, -.52, .58))
            c = project((.11, -.18, 1.15))
            d = project((.30, -.52, .58))
            if a and b:
                pygame.draw.line(screen, (126, 78, 44), a[:2], b[:2], 3)
            if c and d:
                pygame.draw.line(screen, (126, 78, 44), c[:2], d[:2], 3)
        except Exception:
            pass
    except Exception:
        pass


def draw_viewmodel(g, screen) -> None:
    stack = None
    try:
        stack = g.inventory.selected_stack()
    except Exception:
        pass
    item_id = stack.defn.id if stack is not None else ""
    if item_id == "bow":
        _draw_bow_viewmodel(g, screen)
        return
    if item_id == "axe":
        _draw_axe_viewmodel(g, screen)
        return
    if item_id in _GUN_VIEW_IDS:
        _draw_gun_viewmodel(g, screen, item_id)
        return
    if item_id == "watering_can":
        _draw_item_viewmodel(
            g, screen, item_id, stack,
            pose=((0.78, -0.25, 0.82), 0.58, 0.40, 0.58),
            texture=_watering_can_texture())
        return
    if item_id == "pickaxe":
        # A proper double-headed pick, built at the same scale as the axe.
        _draw_item_viewmodel(
            g, screen, item_id, stack,
            pose=((0.90, -0.35, 0.85), 0.50, 0.50, 1.00),
            texture=_pickaxe_texture())
        return
    if item_id == "shovel":
        # The shovel is the axe's brother: a long tool angled into the lower
        # right, with the lower handle leaving the screen.
        _draw_item_viewmodel(
            g, screen, item_id, stack,
            pose=((0.90, -0.35, 0.85), 0.50, 0.50, 1.00),
            texture=_shovel_texture())
        return
    if item_id:
        _draw_item_viewmodel(g, screen, item_id, stack)
        return
    faces = _item_faces(item_id, empty=stack is None,
                         bow_charge=float(getattr(g, "_v3_bow_charge", 0.0)))
    p = g.player
    try:
        swing = float(getattr(p, "swing_progress", 0.0) or 0.0)
    except Exception:
        swing = 0.0
    moving = bool(getattr(p, "moving", False))
    now = pygame.time.get_ticks() / 1000.0
    bobx = math.sin(now * 8.0) * (2.5 if moving else 0.8)
    boby = abs(math.cos(now * 8.0)) * (3.0 if moving else 1.0)
    try:
        boby += float(getattr(g, "v3d_pitch", 0.0)) * 15.0
    except Exception:
        pass
    ang = (-0.38 + 1.75 * swing) if swing > 0.0 else 0.0
    if item_id in ("musket", "rifle", "double_shot", "shotgun", "bow"):
        try:
            if float(getattr(p, "gun_cd", 0.0)) > 0.0:
                boby += 4.0
        except Exception:
            pass
    piv_y, piv_z = -14.0, 55.0
    transformed = []
    for pts, color in faces:
        q = []
        for (x, y, z) in pts:
            y += boby
            x += bobx
            if ang:
                y, z = (piv_y + (y - piv_y) * math.cos(ang)
                        - (z - piv_z) * math.sin(ang),
                        piv_z + (y - piv_y) * math.sin(ang)
                        + (z - piv_z) * math.cos(ang))
            q.append((x, y, z))
        transformed.append((q, color))
    w, h = screen.get_size()
    # A readable first-person model: local 3D coordinates, large in the
    # lower-right, with the same flat-shaded lighting as the world.  This is
    # not a perspective camera of its own; it is a presentation space whose
    # only job is to keep the object in frame and in the hand.
    scale = min(w, h) / 180.0
    if item_id in ("axe", "pickaxe", "shovel"):
        scale *= 1.30
    cx = w * 0.72
    cy = h * 0.80
    ops = []
    for pts, color in transformed:
        n = _norm(_cross(_sub(pts[1], pts[0]), _sub(pts[2], pts[0])))
        d = abs(_dot(n, _LIGHT))
        f = 0.48 + 0.64 * d
        c = tuple(max(0, min(255, int(v * f))) for v in color[:3])
        ca = sa = 0.0
        if item_id == "axe":
            ca, sa = math.cos(-0.34), math.sin(-0.34)
        proj = []
        for (x, y, _z) in pts:
            if item_id == "axe":
                # Minecraft holds the axe across the body with the head to
                # the left of the grip; mirror the model so ours reads the
                # same way instead of sticking its blade out to the right.
                x = -x
            if ca or sa:
                qx = x * ca - y * sa
                qy = x * sa + y * ca
            else:
                qx, qy = x, y
            proj.append((cx + qx * scale, cy + (qy + 20.0) * scale))
        z = sum(v[2] for v in pts) / len(pts)
        ops.append((z, proj, c))
    ops.sort(key=lambda op: op[0], reverse=True)
    for _z, pts, color in ops:
        pygame.draw.polygon(screen, color, pts)
        if _z > 53:                         # a faint rim on the closest faces
            pygame.draw.polygon(screen, (34, 28, 22), pts, 1)
    if item_id in ("musket", "double_shot", "rifle", "shotgun"):
        try:
            if float(getattr(p, "gun_cd", 0.0)) > 0.0:
                mx, my = int(cx - 12), int(cy - 42 + boby)
                for rr, col in ((26, (255, 196, 60)), (16, (255, 238, 150)),
                                (7, (255, 255, 236))):
                    pygame.draw.circle(screen, col, (mx, my), int(rr * 0.7))
                pygame.draw.line(screen, (255, 244, 190),
                                 (mx - 25, my), (mx + 25, my), 3)
        except Exception:
            pass
