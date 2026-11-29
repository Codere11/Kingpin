"""Screen-space damage feedback.

Instead of a flat red overlay, damage grows a network of blood veins creeping
in from the screen edges. They spread further, thicken, and pump harder and
faster the closer the player is to death. A restrained red tint sits under
them.

Also home to the little off-screen-enemy alert icon.
"""

from __future__ import annotations

import math
import random

import numpy as np
import pygame


class DamageVignette:
    def __init__(self, downscale: int = 8) -> None:
        self.downscale = downscale
        self._size: tuple[int, int] | None = None
        self._alpha = None
        self._small: pygame.Surface | None = None
        self._out: pygame.Surface | None = None
        self._veins: list = []
        self._cached_bucket = -1.0

    # -- one-time geometry --------------------------------------------------
    def _prepare(self, w: int, h: int) -> None:
        if self._size == (w, h):
            return
        s = self.downscale
        mw, mh = max(1, w // s), max(1, h // s)
        ys, xs = np.mgrid[0:mh, 0:mw]
        dx = (xs + 0.5 - mw / 2.0) / (mw / 2.0)
        dy = (ys + 0.5 - mh / 2.0) / (mh / 2.0)
        dist = np.sqrt(dx * dx + dy * dy) / math.sqrt(2.0)
        radial = np.clip((dist - 0.35) / 0.62, 0.0, 1.0) ** 1.4
        falloff = 0.55 + 0.45 * radial
        self._alpha = (falloff * 255.0).astype(np.uint8)
        self._small = pygame.Surface((mw, mh), pygame.SRCALPHA)
        self._small.fill((152, 0, 0, 0))
        self._out = pygame.Surface((w, h), pygame.SRCALPHA)
        self._veins = self._make_veins(w, h)
        self._size = (w, h)

    def _make_veins(self, w: int, h: int) -> list:
        rng = random.Random(9173)
        veins = []
        cx, cy = w / 2.0, h / 2.0
        diagonal = math.hypot(w, h)
        for _ in range(13):
            edge = rng.randrange(4)
            if edge == 0:
                x, y = rng.uniform(0.0, w), -12.0
            elif edge == 1:
                x, y = w + 12.0, rng.uniform(0.0, h)
            elif edge == 2:
                x, y = rng.uniform(0.0, w), h + 12.0
            else:
                x, y = -12.0, rng.uniform(0.0, h)
            angle = math.atan2(cy - y, cx - x) + rng.uniform(-0.55, 0.55)
            points = [(x, y)]
            target = rng.uniform(0.34, 0.62) * diagonal
            travelled = 0.0
            while travelled < target:
                angle += rng.uniform(-0.5, 0.5)
                nx = x + math.cos(angle) * 18.0
                ny = y + math.sin(angle) * 18.0
                points.append((nx, ny))
                travelled += math.hypot(nx - x, ny - y)
                x, y = nx, ny
            cumulative = [0.0]
            for i in range(1, len(points)):
                cumulative.append(cumulative[-1] + math.hypot(
                    points[i][0] - points[i - 1][0], points[i][1] - points[i - 1][1]))
            start = rng.uniform(0.0, 0.74)          # damage level at which it appears
            veins.append((points, cumulative, start))
        return veins

    # -- drawing ------------------------------------------------------------
    def draw(self, screen: pygame.Surface, damage: float, now: float,
             hit_flash: float) -> None:
        w, h = screen.get_size()
        self._prepare(w, h)
        damage = max(0.0, min(1.0, damage))

        pulse = 0.5 + 0.5 * math.sin(now * (3.0 + 11.0 * damage))
        strength = 0.50 * damage * (0.45 + 0.55 * pulse) + 0.45 * hit_flash
        # A LOW-HEALTH FLOOR.  The vines do not disappear between heartbeats
        # or when the hit flash runs out; while the body is badly hurt they
        # stay on screen and keep pumping.
        # The low-health state is a persistent screen condition, not a
        # flash.  Keep a solid red floor under the heartbeat; only its
        # thickness/brightness may breathe.
        low = max(0.0, damage - 0.08)
        strength = max(strength, low * 1.80)
        strength = max(0.0, min(1.0, strength))
        if strength > 0.002:
            bucket = round(strength * 16.0) / 16.0
            if bucket != self._cached_bucket:
                self._cached_bucket = bucket
                alpha = (self._alpha.astype(np.float32) * bucket).astype(np.uint8)
                pixels = pygame.surfarray.pixels_alpha(self._small)
                pixels[:] = alpha.T
                del pixels
                try:
                    pygame.transform.smoothscale(self._small, (w, h), self._out)
                except TypeError:
                    self._out = pygame.transform.smoothscale(self._small, (w, h))
            screen.blit(self._out, (0, 0))

        self._draw_veins(screen, damage, now, hit_flash)

    def _draw_veins(self, screen: pygame.Surface, damage: float,
                    now: float, hit_flash: float) -> None:
        low = max(0.0, damage - 0.08)
        intensity = min(1.0, max(damage, low * 1.80) + 0.5 * hit_flash)
        if intensity <= 0.02:
            return
        phase = now * (4.0 + 13.0 * intensity)     # pumps faster when worse

        for points, cumulative, start in self._veins:
            if intensity <= start:
                continue
            span = 1.0 - start
            reach = (intensity - start) / span
            reach = min(1.0, reach + 0.05 * math.sin(phase * 0.7 + start * 9.0))
            if reach <= 0.0:
                continue
            total = cumulative[-1]
            max_dist = reach * total
            for j in range(len(points) - 1):
                if cumulative[j] >= max_dist:
                    break
                x0, y0 = points[j]
                x1, y1 = points[j + 1]
                if cumulative[j + 1] > max_dist:
                    t = (max_dist - cumulative[j]) / (cumulative[j + 1] - cumulative[j])
                    x1 = x0 + (x1 - x0) * t
                    y1 = y0 + (y1 - y0) * t
                s = cumulative[j] / total
                wave = max(0.0, math.sin(phase - s * 7.0)) ** 2

                thickness = 1.0 + 3.0 * intensity + (1.5 + 4.0 * intensity) * wave
                hot = 0.3 + 0.7 * wave
                glow = (int(20 + 70 * hot), int(4 * hot), int(2 + 8 * hot))
                core = (int(40 * intensity + 150 * hot), int(14 * hot), int(18 * hot))
                pygame.draw.line(screen, glow, (x0, y0), (x1, y1), max(1, int(thickness)))
                pygame.draw.line(screen, core, (x0, y0), (x1, y1),
                                 max(1, int(thickness * 0.5)))


LEVEL_GOLD = (250, 216, 128)


def draw_level_up(screen: pygame.Surface, sx: float, sy: float,
                  t: float) -> None:
    """A SHINE ACROSS THE BODY. t runs 0 -> 1 over the life of the flash.

    He lights up for a moment, three rings go out from him at their own pace,
    and eight sparks come off the body and rise. Built into a pad-sized surface
    and blitted, like the cigar and the bottle in village._draw_use_fx, because
    it needs real alpha and pygame's draw calls do not blend on their own.
    """
    p = max(0.0, min(1.0, t))
    # AN OVERALL FADE, or the sparks WRAP: their own clock runs 1.4x and is
    # taken modulo 1, so at the very end they come round again and the man
    # keeps twinkling for ever. Everything is multiplied by this.
    fade = 1.0 - p
    pad = 56
    surf = pygame.Surface((pad * 2, pad * 2), pygame.SRCALPHA)
    cx = cy = pad
    # THE BODY ITSELF, for the first third of it.
    if p < 0.35:
        a = int(155 * (1.0 - p / 0.35) * fade)
        pygame.draw.circle(surf, (255, 250, 224, a), (cx, cy), 13)
    # THREE RINGS, each a little behind the last.
    for i in range(3):
        k = p * 1.25 + i * 0.28
        if k >= 1.0:
            continue
        a = int(150 * (1.0 - k) * fade)
        if a > 0:
            pygame.draw.circle(surf, LEVEL_GOLD + (a,), (cx, cy),
                               int(8 + k * 36), 2)
    # AND EIGHT SPARKS, rising off him.
    for i in range(8):
        k = (p * 1.4 + i * 0.13) % 1.0
        a = int(210 * (1.0 - k) * fade)
        if a <= 0:
            continue
        ang = i * 0.7853981634
        rr = 6.0 + k * 22.0
        x = cx + int(math.cos(ang) * rr)
        y = cy + int(math.sin(ang) * rr * 0.6) - int(k * 15.0)
        pygame.draw.circle(surf, (255, 252, 232, a),
                           (x, y), max(1, 2 - int(k * 2)))
    screen.blit(surf, (int(sx) - pad, int(sy) - pad))


def draw_alert(screen: pygame.Surface, sx: float, sy: float,
               now: float, phase: float) -> None:
    """A small, hand-drawn looking '!' over someone the player cannot see."""
    cycle = (now * 1.35 + phase * 0.37) % 1.0
    if not (cycle < 0.16 or 0.28 <= cycle < 0.44):   # irregular double-blink
        return
    bob = math.sin(now * 6.0 + phase) * 1.6
    jitter = math.sin(now * 9.0 + phase * 2.3) * 1.4
    top_x = sx + jitter
    top_y = sy - 32.0 + bob
    bot_x, bot_y = top_x - 1.6, top_y + 13.0

    points = [(top_x - 2.0, top_y), (top_x + 2.0, top_y),
              (bot_x + 3.3, bot_y), (bot_x - 3.3, bot_y)]
    pygame.draw.polygon(screen, (247, 228, 164), points)
    pygame.draw.polygon(screen, (58, 40, 22), points, 2)
    pygame.draw.circle(screen, (247, 228, 164), (int(top_x), int(top_y + 19)), 2)
    pygame.draw.circle(screen, (58, 40, 22), (int(top_x), int(top_y + 19)), 2, 1)


_LEVEL_SCREEN_CACHE: dict = {}


def draw_level_screen(screen: pygame.Surface, t: float) -> None:
    """A full-screen gold shine for a player level-up.

    The world-space body shine remains; this is the screen-wide cue that the
    level actually belongs to the man behind the camera.
    """
    w, h = screen.get_size()
    p = max(0.0, min(1.0, float(t)))
    fade = math.sin(min(1.0, p) * math.pi) ** 0.55
    if fade <= 0.01:
        return
    overlay = pygame.Surface((w, h), pygame.SRCALPHA)
    # A pale gold wash makes the level moment unmistakable even when the
    # player is looking away from his own body.
    overlay.fill((255, 226, 122, int(34 * fade)))
    # Gold edge glow, strongest at the frame.
    for i in range(14):
        a = int(58 * fade * (1.0 - i / 14.0))
        if a <= 0:
            continue
        inset = i * 5
        pygame.draw.rect(overlay, (246, 210, 96, a),
                         (inset, inset, w - inset * 2, h - inset * 2), 3)
    # A broad diagonal shine passing across the screen.
    sweep = (p * 1.35) % 1.0
    x = int((-0.25 + sweep * 1.5) * w)
    width = max(40, int(w * 0.18))
    for j in range(7):
        a = int(20 * fade * (1.0 - j / 8.0))
        if a <= 0:
            continue
        ox = x + j * 13 - width // 2
        pygame.draw.polygon(overlay, (255, 244, 174, a),
                            [(ox, 0), (ox + width, 0),
                             (ox + width + int(h * 0.45), h),
                             (ox + int(h * 0.45), h)])
    # A LOT of sparkle: three layers of gold dust, rising glints, and a
    # handful of bright four-point stars.  All deterministic, but each mote
    # gets its own drift and twinkle phase so the screen keeps glittering.
    rng = random.Random(91827)
    for i in range(210):
        base_x = rng.random() * max(1, w)
        base_y = rng.random() * max(1, h)
        drift = rng.uniform(-0.10, 0.16)
        rise = rng.uniform(0.04, 0.23)
        sx = (base_x + p * w * drift) % max(1, w)
        sy = (base_y - p * h * rise) % max(1, h)
        twinkle = 0.5 + 0.5 * math.sin(
            p * 19.0 + base_x * 0.061 + base_y * 0.037 + i * 1.7)
        a = int((48 + 185 * twinkle) * fade)
        if a <= 2:
            continue
        size = 1 + (i % 4)
        gold = (255, 221, 104, min(255, a + 22))
        white = (255, 252, 224, min(255, a + 35))
        pygame.draw.rect(overlay, gold, (int(sx), int(sy), size, size))
        if size >= 3 or twinkle > 0.78:
            arm = 2 + int(4 * twinkle)
            cx, cy = int(sx + size / 2), int(sy + size / 2)
            pygame.draw.line(overlay, white, (cx - arm, cy), (cx + arm, cy), 1)
            pygame.draw.line(overlay, white, (cx, cy - arm), (cx, cy + arm), 1)
            if twinkle > 0.9:
                pygame.draw.circle(overlay, (255, 244, 170, min(255, a - 40)),
                                   (cx, cy), 4, 1)

    # Near sparkles sweeping in from the frame, like light catching dust.
    for i in range(54):
        edge = i % 4
        if edge == 0:
            sx = rng.uniform(0.0, w)
            sy = -12.0 + p * h * rng.uniform(0.25, 0.8)
        elif edge == 1:
            sx = w + 12.0 - p * w * rng.uniform(0.15, 0.55)
            sy = rng.uniform(0.0, h)
        elif edge == 2:
            sx = rng.uniform(0.0, w)
            sy = h + 12.0 - p * h * rng.uniform(0.2, 0.7)
        else:
            sx = -12.0 + p * w * rng.uniform(0.15, 0.55)
            sy = rng.uniform(0.0, h)
        twinkle = 0.5 + 0.5 * math.sin(p * 21.0 + i * 2.3)
        a = int((80 + 160 * twinkle) * fade)
        if a <= 2:
            continue
        arm = 2 + int(4 * twinkle)
        x, y = int(sx), int(sy)
        pygame.draw.circle(overlay, (255, 248, 195, a), (x, y), 2)
        pygame.draw.line(overlay, (255, 243, 160, min(255, a + 18)),
                         (x - arm, y), (x + arm, y), 1)
        pygame.draw.line(overlay, (255, 243, 160, min(255, a + 18)),
                         (x, y - arm), (x, y + arm), 1)

    # Bigger four-point stars burst outward from the middle as the level lands.
    burst = min(1.0, p * 1.55)
    for i in range(28):
        ang = i * 0.2243994753 + rng.uniform(-0.08, 0.08)
        radius = (0.06 + burst * (0.30 + 0.28 * rng.random())) * min(w, h)
        sx = w * 0.5 + math.cos(ang) * radius * 1.45
        sy = h * 0.5 + math.sin(ang) * radius
        twinkle = 0.45 + 0.55 * math.sin(p * 17.0 + i * 1.31)
        a = int((90 + 155 * twinkle) * fade)
        if a <= 2:
            continue
        arm = 3 + int(7 * twinkle)
        x, y = int(sx), int(sy)
        pygame.draw.line(overlay, (255, 250, 210, min(255, a + 20)),
                         (x - arm, y), (x + arm, y), 2)
        pygame.draw.line(overlay, (255, 250, 210, min(255, a + 20)),
                         (x, y - arm), (x, y + arm), 2)
        pygame.draw.line(overlay, (255, 229, 126, a),
                         (x - arm // 2, y - arm // 2),
                         (x + arm // 2, y + arm // 2), 1)
        pygame.draw.line(overlay, (255, 229, 126, a),
                         (x - arm // 2, y + arm // 2),
                         (x + arm // 2, y - arm // 2), 1)
        pygame.draw.rect(overlay, (255, 255, 238, min(255, a + 30)),
                         (x - 1, y - 1, 3, 3))
    screen.blit(overlay, (0, 0))
