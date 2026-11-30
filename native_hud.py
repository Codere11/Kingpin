"""Native HUD command exporter (2A).

Only the font atlas and primitive commands live here.  The C++ host executes
them; no Pygame surface from this module is uploaded as a finished HUD.
"""
from __future__ import annotations
import math
import pygame

ATLAS = 1024
MAX_CMDS = 4096
_atlas = None
_glyphs = {}


_icon_cache = {}
_icon_x = 0
_icon_y = 512
_icon_shelf = 0
_dynamic_slots = {}
_dynamic_x = 300
_dynamic_y = 512
_dynamic_shelf = 0


def _dynamic_uv(key, image):
    global _dynamic_x, _dynamic_y, _dynamic_shelf
    w, h = image.get_size()
    slot = _dynamic_slots.get(key)
    if slot is None or slot[2] < w or slot[3] < h:
        if _dynamic_x + w > ATLAS:
            _dynamic_x = 0
            _dynamic_y += _dynamic_shelf
            _dynamic_shelf = 0
        if _dynamic_y + h > ATLAS:
            return None
        slot = (_dynamic_x, _dynamic_y, w, h)
        _dynamic_slots[key] = slot
        _dynamic_x += w
        _dynamic_shelf = max(_dynamic_shelf, h)
    x, y, sw, sh = slot
    _atlas.blit(image, (x, y))
    return (x / ATLAS, y / ATLAS, (x + w) / ATLAS, (y + h) / ATLAS)


def _icon_uv(image):
    global _icon_x, _icon_y, _icon_shelf
    key = (id(image), image.get_size())
    got = _icon_cache.get(key)
    if got is not None:
        return got
    w, h = image.get_size()
    if w <= 0 or h <= 0:
        return None
    if _icon_x + w > ATLAS:
        _icon_x = 0
        _icon_y += _icon_shelf
        _icon_shelf = 0
    if _icon_y + h > ATLAS:
        return None
    _atlas.blit(image, (_icon_x, _icon_y))
    got = (_icon_x / ATLAS, _icon_y / ATLAS,
           (_icon_x + w) / ATLAS, (_icon_y + h) / ATLAS)
    _icon_x += w
    _icon_shelf = max(_icon_shelf, h)
    _icon_cache[key] = got
    return got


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


def _rect(cmds, x, y, w, h, color, alpha=255):
    cmds.append((0, float(x), float(y), float(w), float(h),
                 0.0, 0.0, 0.0, 0.0, int(color[0]), int(color[1]),
                 int(color[2]), int(alpha)))


def _text(cmds, text, x, y, color, alpha=255):
    cx = float(x)
    for ch in str(text):
        g = _glyphs.get(ch)
        if g is None:
            cx += 6.0
            continue
        u0, v0, u1, v1, w, h, adv = g
        cmds.append((1, cx, float(y), float(w), float(h),
                     u0, v0, u1, v1, int(color[0]), int(color[1]),
                     int(color[2]), int(alpha)))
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


def _bar(cmds, x, y, w, h, ratio, color, border=True):
    _rect(cmds, x - 1, y - 1, w + 2, h + 2, (22, 22, 26))
    fill = int(w * max(0.0, min(1.0, ratio)))
    if fill > 0:
        _rect(cmds, x, y, fill, h, color)
    if border:
        # thin border as four one-pixel strips
        _rect(cmds, x, y, w, 1, (70, 70, 78))
        _rect(cmds, x, y + h - 1, w, 1, (70, 70, 78))
        _rect(cmds, x, y, 1, h, (70, 70, 78))
        _rect(cmds, x + w - 1, y, 1, h, (70, 70, 78))


def _hotbar(g, cmds):
    try:
        import ui
        import items
        hb = g.hotbar
        sw, sh = g.screen.get_size()
        panel, rects = hb._layout(sw, sh)
        inv = g.inventory
        defn = inv.selected_stack()
        if defn is not None:
            label = ui.stack_label(defn)
            _text(cmds, label, panel.centerx - 50, panel.top - 26,
                  (240, 226, 172))
            _rect(cmds, panel.centerx - 60, panel.top - 26, 120, 24,
                  (18, 18, 22))
            _text(cmds, label, panel.centerx - 50, panel.top - 25,
                  (240, 226, 172))
        _rect(cmds, panel.left, panel.top - 20, 110, 20, (18, 18, 22))
        _text(cmds, "INVENTORY", panel.left + 10, panel.top - 17, (150, 150, 150))
        _rect(cmds, panel.left, panel.top, panel.w, panel.h, (28, 28, 34))
        # border
        _rect(cmds, panel.left, panel.top, panel.w, 1, (74, 70, 62))
        _rect(cmds, panel.left, panel.bottom - 1, panel.w, 1, (74, 70, 62))
        _rect(cmds, panel.left, panel.top, 1, panel.h, (74, 70, 62))
        _rect(cmds, panel.right - 1, panel.top, 1, panel.h, (74, 70, 62))
        for i, r in enumerate(rects):
            stack = inv.slots[i] if i < len(inv.slots) else None
            selected = i == inv.selected
            _rect(cmds, r.left, r.top, r.w, r.h,
                  (74, 66, 52) if selected else (38, 38, 42))
            _rect(cmds, r.left, r.top, r.w, 2,
                  (214, 176, 92) if selected else (74, 70, 62))
            _rect(cmds, r.left, r.top, 2, r.h,
                  (214, 176, 92) if selected else (74, 70, 62))
            if stack is not None:
                try:
                    ic = items.icon_for(stack, hb.slot - 14)
                    uv = _icon_uv(ic)
                    if uv is not None:
                        cmds.append((1, r.centerx - ic.get_width() // 2,
                                     r.centery - ic.get_height() // 2,
                                     ic.get_width(), ic.get_height(),
                                     uv[0], uv[1], uv[2], uv[3],
                                     255, 255, 255, 255))
                except Exception:
                    pass
                if getattr(stack.defn, "stackable", False) and stack.count > 1:
                    _text(cmds, str(stack.count), r.right - 18,
                          r.bottom - 16, (240, 226, 172))
                q = getattr(stack, "quality", None)
                if q:
                    _text(cmds, str(q)[:1].upper(), r.left + 4, r.bottom - 13,
                          (226, 184, 80))
            _text(cmds, str(i + 1), r.left + 4, r.top + 2, (142, 138, 128))
        # Action / stamina / hunger bars, same geometry as ui.Hotbar.
        try:
            player = g.player
            reloading = max(0.0, float(getattr(player, "reloading", 0.0)))
            rtotal = max(0.0, float(getattr(player, "reload_total", 0.0)))
            if reloading > 0.0 and rtotal > 0.0:
                _bar(cmds, panel.centerx - 105, panel.top - 76, 210, 8,
                     1.0 - reloading / rtotal, (198, 112, 54))
            else:
                cd = max(0.0, float(getattr(player, "swing_cd", 0.0)))
                total = max(0.001, float(getattr(player, "skill_axe_cd", 1.0)))
                _bar(cmds, panel.centerx - 105, panel.top - 76, 210, 8,
                     1.0 - min(1.0, cd / total),
                     (112, 190, 100) if cd <= 0.001 else (198, 112, 54))
        except Exception:
            pass
        try:
            _bar(cmds, panel.centerx - 105, panel.top - 64, 210, 8,
                 g.player.stamina / g.player.max_stamina,
                 (196, 64, 52) if getattr(g.player, "exhausted", False)
                 else (86, 156, 214))
            _bar(cmds, panel.centerx - 105, panel.top - 52, 210, 8,
                 g.player.hunger / g.player.max_hunger,
                 (214, 138, 60) if g.player.hunger / g.player.max_hunger > 0.25
                 else (196, 64, 52))
        except Exception:
            pass
    except Exception:
        pass


def _viewmodel(g, cmds, sw, sh):
    try:
        if getattr(g, "hud_hidden", False) or getattr(g.player, "dead", False):
            return
        import mesh3d
        vm = pygame.Surface((280, 158), pygame.SRCALPHA)
        mesh3d.draw_viewmodel(g, vm)
        uv = _dynamic_uv("viewmodel", vm)
        if uv is not None:
            cmds.append((1, 0.0, 0.0, float(sw), float(sh),
                         uv[0], uv[1], uv[2], uv[3], 255, 255, 255, 255))
    except Exception:
        pass


def _chat(g, cmds, sw, sh):
    try:
        import comm
        import view3d as _v3
        clouds = list(getattr(comm, "_clouds", ()) or ())
        if not clouds:
            return
        fwd, right, up = _v3._cam(g)
        ex, ey = _v3._eye_xy(g, update=False)
        best = None
        best_d = 240.0
        for cloud in clouds:
            x, y, kind, text, ttl = cloud[:5]
            speaker = cloud[5] if len(cloud) > 5 else None
            if speaker is not None and getattr(speaker, "alive", True):
                x, y = speaker.x, speaker.y
            d = math.hypot(float(x) - ex, float(y) - ey)
            if d > best_d:
                continue
            p = _v3._project(fwd, right, up, ex, ey, float(x), float(y), 82.0)
            if p is None:
                continue
            sx, sy, _cz = p
            sx = sx * sw / 280.0
            sy = sy * sh / 158.0
            if sx < -160 or sx > sw + 160:
                continue
            best = (kind, text, ttl, sx, sy)
            best_d = d
        if best is None:
            return
        font = pygame.font.SysFont("dejavusans", 18, bold=True)
        surf, _rect = comm._cloud_surf(font, best[0], best[1], best[2])
        surf = pygame.transform.smoothscale(
            surf, (max(1, int(surf.get_width() * 1.25)),
                   max(1, int(surf.get_height() * 1.25))))
        uv = _dynamic_uv("chat", surf)
        if uv is not None:
            cmds.append((1, best[3] - surf.get_width() // 2,
                         best[4] - 10 - surf.get_height() // 2,
                         surf.get_width(), surf.get_height(),
                         uv[0], uv[1], uv[2], uv[3], 255, 255, 255, 255))
    except Exception:
        pass


def _toast(g, cmds, sw, sh):
    try:
        left = float(getattr(g, "toast_time", 0.0))
        if left <= 0.0 or not getattr(g, "toast_text", ""):
            return
        fade = min(1.0, left / 0.5)
        txt = str(g.toast_text)
        tw = int(getattr(g.font, "size", lambda s: (len(s) * 8, 16))(txt)[0])
        x = sw // 2 - tw // 2
        y = int(sh * 0.68)
        _rect(cmds, x - 11, y - 3, tw + 22, 26, (18, 18, 22), int(200 * fade))
        _text(cmds, txt, x, y, (240, 226, 172), int(255 * fade))
    except Exception:
        pass


def _hint(g, cmds, sw, sh):
    try:
        if getattr(g, "placing", None) is not None:
            hint = "Left click: place        Right click: cancel"
        else:
            wp = g.near_workplace()
            kind = getattr(wp, "kind", "") if wp is not None else ""
            hint = ""
            if kind == "workshop":
                hint = "[E] Use workbench"
            elif kind == "lab":
                hint = "[E] Use artisan bench"
            elif kind in ("smith", "brewery", "research", "weaver", "spice",
                           "medicine_hut", "fireplace"):
                hint = "[E] Use %s" % kind.replace("_", " ")
        if hint:
            tw = int(getattr(g.font, "size", lambda s: (len(s) * 8, 16))(hint)[0])
            _text(cmds, hint, sw // 2 - tw // 2, sh - 150, (236, 226, 188))
    except Exception:
        pass


def commands(g):
    global _atlas, _glyphs
    if not _glyphs:
        try:
            build_atlas(g.font)
        except Exception:
            pass
    cmds = []
    if (getattr(g, "hud_hidden", False) or getattr(g, "map_open", False)
            or getattr(g, "game_over", False)
            or getattr(getattr(g, "player", None), "dead", False)):
        return cmds
    try:
        sw, sh = g.screen.get_size()
    except Exception:
        sw, sh = int(g.vw), int(g.vh)
    _crosshair(cmds, int(sw), int(sh))
    _hotbar(g, cmds)
    _toast(g, cmds, int(sw), int(sh))
    _hint(g, cmds, int(sw), int(sh))
    try:
        txt = "[V] top-down"
        _text(cmds, txt, sw - 16 - 96, sh - 28, (220, 216, 198))
    except Exception:
        pass
    return cmds[:MAX_CMDS]
