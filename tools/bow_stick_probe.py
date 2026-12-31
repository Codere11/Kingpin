"""Generate first-person stills of the proposed bow stick ONLY.

No string, no arrow, no full game integration.  The purpose is to settle the
shape/aim before adding the rest of the bow.

The curve is a 3D arc held at the right.  Its middle (the outer belly of the
bow) moves toward the crosshair as the shot is drawn, and the whole arc moves
forward in Z, so it reads as pointing at the target rather than at the player.

Run:
    python3 tools/bow_stick_probe.py
"""

from __future__ import annotations

import math
import os

import pygame

W, H = 960, 540
FOV = math.radians(72.0)
FOCAL = W / (2.0 * math.tan(FOV * 0.5))
OUT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def project(x, y, z):
    return (W * 0.5 + FOCAL * x / z,
            H * 0.5 - FOCAL * y / z)


def curve_points(aim: float):
    """A chunky vertical arc.  aim=0 at rest, aim=1 fully drawn."""
    pts = []
    n = 61
    for i in range(n):
        t = i / (n - 1.0) * 2.0 - 1.0      # -1 top ... +1 bottom
        bulge = 1.0 - t * t
        # tips sit to the right; the middle moves toward screen centre
        x = 0.46 - (0.12 + 0.20 * aim) * bulge
        y = t * 0.50 + (0.025 + 0.035 * aim) * bulge
        # the outer belly points forward toward the crosshair
        z = 1.75 + (0.10 + 0.28 * aim) * bulge
        pts.append((x, y, z))
    return pts


def render(aim: float, label: str, path: str) -> None:
    pygame.init()
    screen = pygame.display.set_mode((W, H))
    screen.fill((44, 58, 46))
    # horizon / floor reference so the 3D position can be judged
    pygame.draw.rect(screen, (58, 72, 56), (0, int(H * 0.55), W, H))
    pygame.draw.line(screen, (86, 100, 80), (0, int(H * 0.55)), (W, int(H * 0.55)), 2)
    for i in range(1, 9):
        y = int(H * 0.55 + i * i * 3)
        if y < H:
            pygame.draw.line(screen, (68, 84, 66), (0, y), (W, y), 1)
    # crosshair is the target
    cx, cy = W // 2, H // 2
    pygame.draw.circle(screen, (245, 245, 235), (cx, cy), 13, 2)
    pygame.draw.line(screen, (245, 245, 235), (cx - 24, cy), (cx - 9, cy), 2)
    pygame.draw.line(screen, (245, 245, 235), (cx + 9, cy), (cx + 24, cy), 2)
    pygame.draw.line(screen, (245, 245, 235), (cx, cy - 24), (cx, cy - 9), 2)
    pygame.draw.line(screen, (245, 245, 235), (cx, cy + 9), (cx, cy + 24), 2)

    pts3 = curve_points(aim)
    pts2 = [project(*p) for p in pts3]
    # shadow/outline first, then chunky wood
    shadow = [(x + 11, y + 13) for (x, y) in pts2]
    pygame.draw.lines(screen, (18, 20, 17), False, shadow, 31)
    pygame.draw.lines(screen, (52, 32, 18), False, pts2, 31)
    pygame.draw.lines(screen, (126, 82, 44), False, pts2, 22)
    pygame.draw.lines(screen, (178, 120, 62), False, pts2, 8)
    # tips
    for q in (pts2[0], pts2[-1]):
        pygame.draw.circle(screen, (52, 32, 18), (int(q[0]), int(q[1])), 15)
        pygame.draw.circle(screen, (126, 82, 44), (int(q[0]), int(q[1])), 10)
    # label and a tiny aim indicator
    font = pygame.font.SysFont("dejavusans", 22, bold=True)
    small = pygame.font.SysFont("dejavusans", 16, bold=True)
    screen.blit(font.render(label, True, (244, 235, 210)), (18, 16))
    screen.blit(small.render("stick only - no string yet", True, (186, 190, 174)),
                (18, 46))
    apex = pts2[len(pts2) // 2]
    pygame.draw.line(screen, (235, 210, 120), (cx, cy),
                     (int(apex[0]), int(apex[1])), 1)
    pygame.display.flip()
    pygame.image.save(screen, path)
    # real geometric facts, not claims about appearance
    width_px = max(p[0] for p in pts2) - min(p[0] for p in pts2)
    height_px = max(p[1] for p in pts2) - min(p[1] for p in pts2)
    apex_d = math.hypot(apex[0] - cx, apex[1] - cy)
    print("%-6s apex=(%.1f,%.1f) crosshair=(%d,%d) dist=%.1f "
          "bbox=%.1fx%.1f" % (label, apex[0], apex[1], cx, cy,
                              apex_d, width_px, height_px))
    pygame.quit()


if __name__ == "__main__":
    render(0.0, "REST", os.path.join(OUT, "bow_stick_rest.png"))
    render(1.0, "AIMED", os.path.join(OUT, "bow_stick_aimed.png"))
