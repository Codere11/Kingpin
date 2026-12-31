"""Native frame bridge: camera, ground colours, and the object/HUD overlay.

The C++ host draws textured near/far ground from the BlockProject atlas.  Python
keeps drawing the original trees, objects and HUD over it.
"""
from __future__ import annotations
import mmap, os, struct, threading, time
import pygame

_W, _H = 1280, 720
_GRID = 64
_FAR = 32
_ATLAS = 5
_ATLAS_BYTES = _ATLAS * 512 * 512 * 4
_MAX_TRIS = 30000
_TRIS_BYTES = 4 + _MAX_TRIS * 32
_SPRITE_ATLAS = 512
_MAX_SPRITES = 512
_SPRITES_BYTES = 4 + _MAX_SPRITES * 36 + _SPRITE_ATLAS * _SPRITE_ATLAS * 4
_HUD_MAX_CMDS = 4096
_HUD_CMDS_BYTES = 4 + _HUD_MAX_CMDS * 40
_HUD_ATLAS = 1024
_HUD_BYTES = _HUD_CMDS_BYTES + 4 + _HUD_ATLAS * _HUD_ATLAS * 4
_SCENE_MAX = 512
_SCENE_BYTES = 8 + _SCENE_MAX * 48
_SCENE_FMT = "<II8fII"
_FMT = "<6I512B2iI4xQ3f3f3f3f13i4x"
_HEADER = struct.calcsize(_FMT)
_PATH = "/dev/shm/settlewest_frame"
_mm = None
_g = None
_mouse_pos = (640, 360)
_mouse_last = (640, 360)
_mouse_buttons = 0
_wheel_last = (0, 0)
_buttons_last = 0
_rel_x = 0
_rel_y = 0
_capture = False
_pressed_keys = set()
_hud_sheet = None
_perf_n = 0
_hud_version = 0
_hud_sig = None
_near_cache = (None, None)
_far_cache = (None, None)
_KEYMAP = {
    4: pygame.K_a, 7: pygame.K_d, 22: pygame.K_s, 26: pygame.K_w,
    82: pygame.K_UP, 81: pygame.K_DOWN, 80: pygame.K_LEFT,
    79: pygame.K_RIGHT, 40: pygame.K_RETURN, 41: pygame.K_ESCAPE,
    43: pygame.K_TAB, 44: pygame.K_SPACE, 224: pygame.K_LCTRL,
    225: pygame.K_LSHIFT, 8: pygame.K_e, 9: pygame.K_f, 10: pygame.K_g,
    11: pygame.K_h, 12: pygame.K_i, 13: pygame.K_j, 14: pygame.K_k,
    15: pygame.K_l, 16: pygame.K_m, 17: pygame.K_n, 18: pygame.K_o,
    19: pygame.K_p, 20: pygame.K_q, 21: pygame.K_r, 23: pygame.K_t,
    24: pygame.K_u, 25: pygame.K_v, 27: pygame.K_x, 28: pygame.K_y,
    29: pygame.K_z, 30: pygame.K_1, 31: pygame.K_2, 32: pygame.K_3,
    33: pygame.K_4, 34: pygame.K_5, 35: pygame.K_6, 36: pygame.K_7,
    37: pygame.K_8, 38: pygame.K_9, 39: pygame.K_0,
}


def _open():
    global _mm, _hud_sheet
    fd = os.open(_PATH, os.O_RDWR | os.O_CREAT, 0o600)
    _EXTRA = 4 + 256 * 28 + _ATLAS_BYTES + _TRIS_BYTES + _SPRITES_BYTES + _HUD_BYTES + _SCENE_BYTES
    _GRID_BYTES = _GRID * _GRID + _FAR * _FAR
    os.ftruncate(fd, _HEADER + _W * _H * 4 + _GRID_BYTES + _EXTRA)
    _mm = mmap.mmap(fd, _HEADER + _W * _H * 4 + _GRID_BYTES + _EXTRA,
                    access=mmap.ACCESS_WRITE)
    os.close(fd)
    try:
        from BlockProject import atlas as _atlas
        _layers = _atlas.build()
        _atlas_off = _HEADER + _W * _H * 4 + _GRID_BYTES + 4 + 256 * 28
        for _i, _surf in enumerate(_layers[:_ATLAS]):
            _raw = pygame.image.tostring(_surf, "RGBA", False)
            _mm[_atlas_off + _i * 512 * 512 * 4:
                _atlas_off + (_i + 1) * 512 * 512 * 4] = _raw
    except Exception:
        pass
    try:
        import native_hud as _nh
        _hud_sheet = _nh.build_atlas(_g.font)
    except Exception:
        _hud_sheet = None
    try:
        _edge = float(getattr(_g.world.ocean, "edge", 0.0) or 0.0)
        _ay = float(getattr(_g.world.ocean, "anchor_y", 0.0) or 0.0)
        _ash = float(getattr(_g.world.ocean, "anchor_shape", 0.0) or 0.0)
        _tfd = os.open("/dev/shm/settlewest_terrain", os.O_WRONLY | os.O_CREAT, 0o600)
        os.write(_tfd, struct.pack("<i3f", int(getattr(_g.world, "seed", 20240501)), _edge, _ay, _ash))
        os.close(_tfd)
    except Exception:
        pass
    struct.pack_into(_FMT, _mm, 0, 0x53574652, 1, _W, _H, 0, 0,
                     *([0] * 512), _W // 2, _H // 2, 0, 0,
                     0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
                     0.0, 1.0, 0.0, 0.0, 0.0, 1.0,
                     0, 0, _GRID, _GRID, 0, 0, _FAR, _FAR, 0, 0,
                     0, 0, 0)


class _KeyState:
    def __getitem__(self, key):
        return key in _pressed_keys


def _get_pos():
    return _mouse_pos


def _get_rel():
    global _rel_x, _rel_y
    dx, dy = _rel_x, _rel_y
    _rel_x = _rel_y = 0
    return (dx, dy)


def _set_relative(flag):
    global _capture
    _capture = bool(flag)
    try:
        struct.pack_into("<i", _mm, _HEADER - 16, int(_capture))
    except Exception:
        pass


def _get_pressed():
    return ((_mouse_buttons & 1) != 0,
            (_mouse_buttons & 2) != 0,
            (_mouse_buttons & 4) != 0)


def _key_pressed():
    return _KeyState()


def _read_input():
    keys = bytearray(512)
    last = None
    while _g is not None and not getattr(_g, "_native_stop", False):
        try:
            if (getattr(_g, "game_over", False)
                    or getattr(getattr(_g, "player", None), "dead", False)):
                if _capture:
                    _set_relative(False)
            raw = _mm[24:536]
            _pressed_keys.clear()
            for _code, _down in enumerate(raw):
                if _down and _code in _KEYMAP:
                    _pressed_keys.add(_KEYMAP[_code])
            if raw != keys:
                for code, down in enumerate(raw):
                    if down == keys[code]:
                        continue
                    key = _KEYMAP.get(code)
                    if key is not None:
                        pygame.event.post(pygame.event.Event(
                            pygame.KEYDOWN if down else pygame.KEYUP,
                            key=key, unicode="", mod=0, scancode=code))
                keys[:] = raw
            mx, my, mb = struct.unpack_from("<2iI", _mm, 536)
            global _mouse_pos, _mouse_buttons, _wheel_last, _buttons_last
            _mouse_pos = (int(mx), int(my))
            _mouse_buttons = int(mb)
            if mb != _buttons_last:
                changed = mb ^ _buttons_last
                for bit, button in ((1, 1), (2, 2), (4, 3)):
                    if changed & bit:
                        pygame.event.post(pygame.event.Event(
                            pygame.MOUSEBUTTONDOWN if (mb & bit) else pygame.MOUSEBUTTONUP,
                            pos=(int(mx), int(my)), button=button))
                _buttons_last = int(mb)
            global _rel_x, _rel_y
            dx, dy = struct.unpack_from("<2i", _mm, _HEADER - 12)
            if dx or dy:
                _rel_x += int(dx)
                _rel_y += int(dy)
                pygame.event.post(pygame.event.Event(
                    pygame.MOUSEMOTION, pos=(int(mx), int(my)),
                    rel=(int(dx), int(dy)),
                    buttons=((mb & 1), (mb >> 1) & 1, (mb >> 2) & 1)))
                struct.pack_into("<2i", _mm, _HEADER - 12, 0, 0)
            wx, wy = struct.unpack_from("<2i", _mm, _HEADER - 24)
            if (wx, wy) != (0, 0):
                pygame.event.post(pygame.event.Event(
                    pygame.MOUSEWHEEL, x=wx, y=wy, flipped=False,
                    precise_x=float(wx), precise_y=float(wy)))
                struct.pack_into("<2i", _mm, _HEADER - 8, 0, 0)
                _wheel_last = (0, 0)
            if last != (mx, my, mb):
                pygame.event.post(pygame.event.Event(
                    pygame.MOUSEMOTION, pos=(mx, my), rel=(0, 0),
                    buttons=((mb & 1), (mb >> 1) & 1, (mb >> 2) & 1)))
                last = (mx, my, mb)
            if struct.unpack_from("<I", _mm, 20)[0]:
                pygame.event.post(pygame.event.Event(pygame.QUIT))
                break
        except Exception:
            pass
        time.sleep(0.016)


def _flip():
    global _mm, _perf_n
    import time as _time
    _pt0 = _time.perf_counter()
    if _mm is None or _g is None:
        return
    try:
        screen = _g.screen
        raw = pygame.image.tostring(screen, "RGBA", False)
        _mm[_HEADER:_HEADER + len(raw)] = raw
        _pt1 = _time.perf_counter()
        # Camera and ground grid.
        import view3d as _v3
        import mesh3d as _m
        fwd, right, up = _v3._cam(_g)
        ex, ey = _v3._eye_xy(_g)
        tx0 = int(float(_g.player.x) // 32.0) - 32
        ty0 = int(float(_g.player.y) // 32.0) - 32
        global _near_cache, _far_cache
        nkey = (tx0, ty0)
        if _near_cache[0] != nkey:
            colors = bytearray(_GRID * _GRID)
            kinds = _g.world.block_kind_array(tx0, ty0, _GRID, _GRID)
            for y in range(_GRID):
                for x in range(_GRID):
                    k = kinds[y, x]
                    colors[y * _GRID + x] = (5 if k == "ocean" else
                                             2 if k == "sand" else
                                             3 if k == "snow" else
                                             4 if k in ("dry", "dirt") else 1)
            _near_cache = (nkey, colors)
        colors = _near_cache[1]
        off = _HEADER + len(raw)
        _mm[off:off + len(colors)] = colors
        fx0 = int(float(_g.player.x) // 256.0) - _FAR // 2
        fy0 = int(float(_g.player.y) // 256.0) - _FAR // 2
        fkey = (fx0, fy0)
        if _far_cache[0] != fkey:
            far = bytearray(_FAR * _FAR)
            for y in range(_FAR):
                for x in range(_FAR):
                    k = _g.world.block_kind(fx0 * 8 + x * 8 + 4,
                                            fy0 * 8 + y * 8 + 4)
                    far[y * _FAR + x] = (5 if k == "ocean" else
                                         2 if k == "sand" else
                                         3 if k == "snow" else
                                         4 if k in ("dry", "dirt") else 1)
            _far_cache = (fkey, far)
        far = _far_cache[1]
        _mm[off + len(colors):off + len(colors) + len(far)] = far
        struct.pack_into("<3f3f3f3f8i", _mm, 560,
                         float(ex), float(ey), float(_m.EYE_Z),
                         *[float(v) for v in fwd],
                         *[float(v) for v in right],
                         *[float(v) for v in up],
                         int(tx0), int(ty0), _GRID, _GRID,
                         int(fx0), int(fy0), _FAR, _FAR)
        _pt2 = _time.perf_counter()
        tree_off = off + len(colors) + len(far)
        native_trees = list(getattr(_g, "_native_trees", ()) or ())
        native_trees = [t for t in native_trees
                        if not _g.world.is_ocean(float(t.x), float(t.y))]
        native_trees.sort(key=lambda t: (float(t.x)-float(ex))**2 +
                                      (float(t.y)-float(ey))**2)
        native_trees = native_trees[:256]
        struct.pack_into("<I", _mm, tree_off, len(native_trees))
        tp = tree_off + 4
        for t in native_trees:
            sp = str(getattr(t, "species", "broadleaf"))
            typ = 1.0 if sp == "conifer" else (2.0 if "palm" in sp else 0.0)
            try:
                hit = max(0.0, min(1.0,
                    (float(getattr(t, "hit_until", 0.0)) - float(_g.now)) / 0.5))
            except Exception:
                hit = 0.0
            struct.pack_into("<7f", _mm, tp, float(t.x), float(t.y),
                             float(getattr(t, "canopy_r", 20.0)), typ,
                             1.0 if getattr(t, "snowy", False) else 0.0,
                             1.0 if getattr(t, "felled", False) else 0.0,
                             float(hit))
            tp += 28
        # Object faces are projected by the Python scene builder, but drawn
        # by the C++ host.  Sprites/HUD remain in the overlay for now.
        tri_off = tree_off + 4 + 256 * 28 + _ATLAS_BYTES
        scene = getattr(_g, "_native_scene", None)
        tris = []
        if scene is not None:
            scene.ops.sort(key=lambda op: op[0], reverse=True)
            for op in scene.ops:
                if op[1] != "face":
                    continue
                pts, col = op[2], op[3]
                if len(pts) < 3:
                    continue
                p0 = pts[0]
                for i in range(1, len(pts) - 1):
                    tris.append((op[0], p0[0], p0[1], pts[i][0], pts[i][1],
                                 pts[i + 1][0], pts[i + 1][1],
                                 int(col[0]), int(col[1]), int(col[2])))
                    if len(tris) >= _MAX_TRIS:
                        break
                if len(tris) >= _MAX_TRIS:
                    break
        _pt3 = _time.perf_counter()
        struct.pack_into("<I", _mm, tri_off, len(tris))
        to = tri_off + 4
        for t in tris:
            struct.pack_into("<7f4B", _mm, to, *[float(v) for v in t[:7]],
                             t[7], t[8], t[9], 255)
            to += 32
        # Sprite commands plus a packed 1024x1024 RGBA atlas.
        sprite_off = tri_off + _TRIS_BYTES
        scmds = []
        satlas = None
        sx = sy = 0
        shelf = 0
        if scene is not None:
            for op in scene.ops:
                if op[1] != "sprite" or len(scmds) >= _MAX_SPRITES:
                    continue
                _d, _k, image, ix, iy, dw, dh, ax, ay = op
                dw, dh = max(1, int(dw)), max(1, int(dh))
                if dw > _SPRITE_ATLAS or dh > _SPRITE_ATLAS:
                    continue
                if sx + dw > _SPRITE_ATLAS:
                    sx = 0
                    sy += shelf
                    shelf = 0
                if sy + dh > _SPRITE_ATLAS:
                    break
                if satlas is None:
                    satlas = pygame.Surface((_SPRITE_ATLAS, _SPRITE_ATLAS),
                                            pygame.SRCALPHA)
                pic = pygame.transform.scale(image, (dw, dh))
                satlas.blit(pic, (sx, sy))
                scmds.append((op[0], ix - ax, iy - ay, dw, dh,
                              sx / _SPRITE_ATLAS, sy / _SPRITE_ATLAS,
                              (sx + dw) / _SPRITE_ATLAS,
                              (sy + dh) / _SPRITE_ATLAS))
                sx += dw
                shelf = max(shelf, dh)
        struct.pack_into("<I", _mm, sprite_off, len(scmds))
        so = sprite_off + 4
        for c in scmds:
            struct.pack_into("<9f", _mm, so, *[float(v) for v in c])
            so += 36
        if satlas is not None:
            # The C++ sprite table is fixed-capacity.  The atlas starts after
            # the reserved command slots, not after the commands used today.
            _spr_atlas_pos = sprite_off + 4 + _MAX_SPRITES * 36
            _mm[_spr_atlas_pos:_spr_atlas_pos + _SPRITE_ATLAS * _SPRITE_ATLAS * 4] = \
                pygame.image.tostring(satlas, "RGBA", False)
        _pt4 = _time.perf_counter()
        hud_off = sprite_off + _SPRITES_BYTES
        try:
            import native_hud as _nh
            hcmds = _nh.commands(_g)
        except Exception:
            hcmds = []
        global _hud_version, _hud_sig
        sig = tuple((getattr(s.defn, "id", None), s.count,
                     getattr(s, "quality", None))
                    for s in (getattr(_g.inventory, "slots", ()) or ())[:8]
                    if s is not None) if hasattr(_g, "inventory") else ()
        if sig != _hud_sig:
            _hud_sig = sig
            _hud_version = (_hud_version + 1) & 0xFFFFFFFF
        struct.pack_into("<I", _mm, hud_off, len(hcmds))
        struct.pack_into("<I", _mm, hud_off + 4 + _HUD_MAX_CMDS * 40, _hud_version)
        ho = hud_off + 4
        for c in hcmds:
            struct.pack_into("<i8f4B", _mm, ho,
                             int(c[0]), float(c[1]), float(c[2]),
                             float(c[3]), float(c[4]), float(c[5]),
                             float(c[6]), float(c[7]), float(c[8]),
                             int(c[9]), int(c[10]), int(c[11]), int(c[12]))
            ho += 40
        try:
            _sheet = _nh.atlas_surface()
        except Exception:
            _sheet = None
        if _sheet is not None:
            _atlas_pos = hud_off + 4 + _HUD_MAX_CMDS * 40 + 4
            _mm[_atlas_pos:_atlas_pos + _HUD_ATLAS * _HUD_ATLAS * 4] = \
                pygame.image.tostring(_sheet, "RGBA", False)
        _pt5 = _time.perf_counter()
        _perf_n += 1
        if os.environ.get("KINGPIN_NATIVE_PROFILE") and _perf_n % 20 == 0:
            try:
                with open("/tmp/native_flip_perf.log", "a") as _pf:
                    _pf.write("raw %.1f colors %.1f tri %.1f sprite %.1f hud %.1f ms\n" % (
                        (_pt1-_pt0)*1000, (_pt2-_pt1)*1000, (_pt3-_pt2)*1000,
                        (_pt4-_pt3)*1000, (_pt5-_pt4)*1000))
            except Exception:
                pass
        # 3A: world-space object descriptors for the future C++ scene builder.
        try:
            class _SP:
                VERSION = 1
                TREE, ANIMAL = 1, 2
                @staticmethod
                def pack(kind, ident, x, y, z, fx, fy, scale=1.0, phase=0.0,
                         species=0, color=0):
                    return struct.pack(_SCENE_FMT, int(kind), int(ident),
                                       float(x), float(y), float(z),
                                       float(fx), float(fy), float(scale),
                                       float(phase), int(species), int(color))
            _sp = _SP
            scene_off = hud_off + _HUD_BYTES
            struct.pack_into("<II", _mm, scene_off, _sp.VERSION, 0)
            descs = []
            for t in list(getattr(_g, "view3d_trees", ())
                          or getattr(_g, "view_trees", ()) or ())[:180]:
                sp = str(getattr(t, "species", "broadleaf"))
                species = 1 if sp == "conifer" else (2 if "palm" in sp else 0)
                descs.append(_sp.pack(_sp.TREE, id(t) & 0xffffffff, t.x, t.y, 0.0,
                                      1.0, 0.0, getattr(t, "canopy_r", 20.0),
                                      0.0, species, 0))
            for attr in ("enemies", "rabbits", "horses"):
                for e in list(getattr(_g, attr, ()) or ())[:80]:
                    if e is getattr(_g, "riding", None):
                        continue
                    if getattr(e, "alive", True) is False:
                        continue
                    kind = str(getattr(e, "kind", "horse" if attr == "horses" else "wolf"))
                    if attr == "rabbits":
                        kind = "rabbit"
                    if attr == "horses":
                        kind = "horse"
                    fx, fy = getattr(e, "facing", (1.0, 0.0))
                    descs.append(_sp.pack(_sp.ANIMAL, id(e) & 0xffffffff, e.x, e.y,
                                          getattr(e, "z", 0.0), fx, fy, 1.0,
                                          getattr(e, "_anim_phase", 0.0),
                                          hash(kind) & 0xffffffff, 0))
            struct.pack_into("<II", _mm, scene_off, _sp.VERSION, len(descs))
            o = scene_off + 8
            for d in descs[:_SCENE_MAX]:
                _mm[o:o + 48] = d
                o += 48
        except Exception:
            pass
        seq = struct.unpack_from("<I", _mm, 16)[0] + 1
        struct.pack_into("<I", _mm, 16, seq)
    except Exception:
        pass


def install(g):
    global _g
    _g = g
    _open()
    pygame.display.flip = _flip
    pygame.mouse.get_pos = _get_pos
    pygame.mouse.get_rel = _get_rel
    pygame.mouse.get_pressed = _get_pressed
    pygame.key.get_pressed = _key_pressed
    pygame.mouse.set_relative_mode = _set_relative
    g._native_stop = False
    threading.Thread(target=_read_input, daemon=True).start()
