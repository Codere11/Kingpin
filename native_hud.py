"""Native HUD command exporter (2A).

Only the font atlas and primitive commands live here.  The C++ host executes
them; no Pygame surface from this module is uploaded as a finished HUD.
"""
from __future__ import annotations
import pygame

ATLAS = 1024
MAX_CMDS = 4096
_atlas = None
_glyphs = {}


def _pack_glyph(sheet, x, y, surf, cursor, shelf):
    w, h = surf.get_size()
    if x + w > ATLAS:
        x, y, shelf = 0, y + shelf, 0
    if y + h > ATLAS:
        return None
    sheet.blit(surf, (x, y))
    cursor[w] = cursor.get(w, 0) + 1
    return (x, y, w, h, y + h)


def build_atlas(font):
    global _atlas, _glyphs
    _glyphs = {}
    sheet = pygame.Surface((ATLAS, ATLAS), pygame.SRCALPHA)
    x = y = shelf = 0
    for code in range(32, 127):
        ch = chr(code)
        surf = font.render(ch, True, (255, 255, 255))
        w, h = surf.get_size()
        if w <= 0 or h <= 0:
            continue
        if x + w > ATLAS:
            x, y, shelf = 0, y + shelf, 0
        if y + h > ATLAS:
            break
        sheet.blit(surf, (x, y))
        _glyphs[ch] = (x / ATLAS, y / ATLAS, (x + w) / ATLAS,
                       (y + h) / ATLAS, w, h, font.size(ch)[0])
        x += w
        shelf = max(shelf, h)
    _atlas = sheet
    return sheet


def atlas_surface():
    return _atlas


def _rect(cmds, x, y, w, h, color):
    cmds.append((0, float(x), float(y), float(w), float(h),
                 0.0, 0.0, 0.0, 0.0, int(color[0]), int(color[1]),
                 int(color[2]), 255))


def _text(cmds, text, x, y, color):
    cx = float(x)
    for ch in str(text):
        g = _glyphs.get(ch)
        if g is None:
            cx += 6.0
            continue
        u0, v0, u1, v1, w, h, adv = g
        cmds.append((1, cx, float(y), float(w), float(h),
                     u0, v0, u1, v1, int(color[0]), int(color[1]),
                     int(color[2]), 255))
        cx += adv


def _crosshair(cmds, sw, sh):
    cx, cy = sw // 2, sh // 2
    col = (238, 238, 238)
    # close approximation of the Pygame circle(..., 5, 1)
    for i in range(16):
        import math
        a = i * math.pi / 8.0
        px = cx + math.cos(a) * 5.0
        py = cy + math.sin(a) * 5.0
        _rect(cmds, px, py, 1, 1, col)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        if dx:
            x0, x1 = cx + dx * 10, cx + dx * 4
            _rect(cmds, min(x0, x1), cy, abs(x1 - x0), 1, col)
        else:
            y0, y1 = cy + dy * 10, cy + dy * 4
            _rect(cmds, cx, min(y0, y1), 1, abs(y1 - y0), col)


def commands(g):
    global _atlas, _glyphs
    if not _glyphs:
        try:
            build_atlas(g.font)
        except Exception:
            pass
    cmds = []
    if getattr(g, "hud_hidden", False):
        return cmds
    try:
        sw, sh = g.screen.get_size()
    except Exception:
        sw, sh = int(g.vw), int(g.vh)
    _crosshair(cmds, int(sw), int(sh))
    try:
        txt = "[V] top-down"
        _text(cmds, txt, sw - 16 - 96, sh - 28, (220, 216, 198))
    except Exception:
        pass
    return cmds[:MAX_CMDS]
