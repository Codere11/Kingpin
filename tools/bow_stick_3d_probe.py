"""Probe: a chunky 3D bow stick, rest vs drawn.

No string. The middle of the bow stays fixed in world space.  As the bow is
drawn, the top and bottom tips move TOWARD the player (smaller z), while the
middle does not move.  The stick is built from cubes, not a projected line.
"""

from __future__ import annotations

import math
import os

import pygame

W, H = 960, 540
FOV = math.radians(125.0)
FOCAL = W / (2.0 * math.tan(FOV * 0.5))
OUT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# camera at origin, +z forward, +x right, +y up
LIGHT = (-0.35, -0.55, 0.75)


def proj(p):
    x, y, z = p
    if z <= 0.01:
        return None
    return (W * 0.5 + FOCAL * x / z,
            H * 0.5 - FOCAL * y / z)


def norm(v):
    n = math.sqrt(sum(a * a for a in v)) or 1.0
    return tuple(a / n for a in v)


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cube_faces(cx, cy, cz, sx, sy, sz, color, yaw=0.0):
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    corners = [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
               (-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]
    c, s = math.cos(yaw), math.sin(yaw)
    pts = []
    for x, y, z in corners:
        x, z = x * c + z * s, -x * s + z * c
        pts.append((cx + x, cy + y, cz + z))
    quads = ((0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1),
             (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0))
    return [tuple(pts[i] for i in q) for q in quads]


def _curve_at(t: float, aim: float):
    bulge = 1.0 - t * t
    x = 0.48 - 0.19 * bulge
    y = t * 0.52
    tip_pull = 0.10 - 1.40 * aim
    z = 1.85 + tip_pull * (t * t)
    return (x, y, z)


def curve_points(aim: float, step: float = 0.035):
    """Resample in 3D, adding cubes as the curve stretches."""
    dense = [_curve_at(-1.0 + 2.0 * i / 4000.0, aim) for i in range(4001)]
    pts = [dense[0]]
    last = dense[0]
    for p in dense[1:]:
        d = math.sqrt((p[0] - last[0]) ** 2 +
                      (p[1] - last[1]) ** 2 +
                      (p[2] - last[2]) ** 2)
        if d >= step:
            pts.append(p)
            last = p
    if pts[-1] != dense[-1]:
        pts.append(dense[-1])
    return pts


def legacy_rest_points():
    """The old rest shape, brought one step closer to the player."""
    pts = []
    n = 15
    dolly = 0.34              # twice as close to the eyes
    for i in range(n):
        t = i / (n - 1.0) * 2.0 - 1.0
        bulge = 1.0 - t * t
        x = 0.48 - 0.19 * bulge
        y = t * 0.52
        z = 1.85 + 0.10 * (t * t)
        # Move the whole bow toward the camera in depth; x/y stay put, so
        # its screen size increases instead of merely scaling around the eye.
        pts.append((x, y, z * dolly))
    return pts


def render(aim: float, label: str, path: str):
    pygame.init()
    screen = pygame.display.set_mode((W, H))
    screen.fill((44, 58, 46))
    pygame.draw.rect(screen, (57, 72, 55), (0, int(H * 0.55), W, H))
    pygame.draw.line(screen, (85, 100, 79), (0, int(H * 0.55)), (W, int(H * 0.55)), 2)
    cx, cy = W // 2, H // 2
    pygame.draw.circle(screen, (242, 242, 232), (cx, cy), 13, 2)
    pygame.draw.line(screen, (242, 242, 232), (cx - 24, cy), (cx - 9, cy), 2)
    pygame.draw.line(screen, (242, 242, 232), (cx + 9, cy), (cx + 24, cy), 2)
    pygame.draw.line(screen, (242, 242, 232), (cx, cy - 24), (cx, cy - 9), 2)
    pygame.draw.line(screen, (242, 242, 232), (cx, cy + 9), (cx, cy + 24), 2)

    legacy = aim <= 0.001
    pts = legacy_rest_points() if legacy else curve_points(aim)
    pts2_under = [proj(p) for p in pts]
    # The old rest image is deliberately kept sparse.  The drawn image uses
    # the new continuous underlay so the stretched curve has no gaps.
    if not legacy and len(pts2_under) >= 2:
        pygame.draw.lines(screen, (52, 32, 18), False, pts2_under, 38)
        pygame.draw.lines(screen, (126, 82, 44), False, pts2_under, 28)
        pygame.draw.lines(screen, (176, 118, 62), False, pts2_under, 8)
    ops = []
    for i, p in enumerate(pts):
        # chunky cubes, with larger tips
        end = i == 0 or i == len(pts) - 1
        if legacy:
            sx = sy = 0.095 if end else 0.072
            sz = 0.085 if end else 0.065
        else:
            sx = sy = 0.105 if end else 0.085
            sz = 0.095 if end else 0.075
        base = (126, 82, 44) if i % 2 else (142, 94, 50)
        for face in cube_faces(p[0], p[1], p[2], sx, sy, sz, base):
            n = norm(cross(sub(face[1], face[0]), sub(face[2], face[0])))
            d = abs(dot(n, LIGHT))
            shade = 0.50 + 0.58 * d
            col = tuple(max(0, min(255, int(v * shade))) for v in base)
            pts2 = [proj(q) for q in face]
            if any(q is None for q in pts2):
                continue
            ops.append((sum(q[2] for q in face) / 4.0, pts2, col))
    ops.sort(key=lambda op: op[0], reverse=True)
    for _z, poly, col in ops:
        pygame.draw.polygon(screen, col, poly)
        if legacy:
            pygame.draw.polygon(screen, (42, 28, 16), poly, 1)
    # highlight the fixed middle and the tips for visual analysis
    mids = proj(pts[len(pts) // 2])
    top = proj(pts[0])
    bot = proj(pts[-1])
    if mids:
        pygame.draw.circle(screen, (255, 220, 90), (int(mids[0]), int(mids[1])), 4)
    for q in (top, bot):
        if q:
            pygame.draw.circle(screen, (230, 180, 100), (int(q[0]), int(q[1])), 3)
    font = pygame.font.SysFont("dejavusans", 23, bold=True)
    small = pygame.font.SysFont("dejavusans", 15, bold=True)
    screen.blit(font.render(label, True, (244, 235, 210)), (18, 16))
    screen.blit(small.render("chunky 3D stick only - no string yet", True,
                             (186, 190, 174)), (18, 48))
    # debug: aim line from fixed middle to the crosshair
    if mids:
        pygame.draw.line(screen, (235, 210, 120), (cx, cy),
                         (int(mids[0]), int(mids[1])), 1)
    pygame.display.flip()
    pygame.image.save(screen, path)
    if mids and top and bot:
        print("%-6s middle=(%.1f,%.1f) top=(%.1f,%.1f) bottom=(%.1f,%.1f) "
              "middle_dist=%.1f" % (label, mids[0], mids[1], top[0], top[1],
                                    bot[0], bot[1],
                                    math.hypot(mids[0] - cx, mids[1] - cy)))
    pygame.quit()


if __name__ == "__main__":
    render(0.0, "REST", os.path.join(OUT, "bow_stick_3d_rest.png"))
    render(1.0, "AIMED", os.path.join(OUT, "bow_stick_3d_aimed.png"))
