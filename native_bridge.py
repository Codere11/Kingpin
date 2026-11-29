"""Step 2/3 bridge: publish the object/HUD frame and camera/ground grid.

The ground is rendered by the native C++ host.  Python publishes a transparent
object/HUD frame plus the camera and a 64x64 block-ID window around the player.
"""
from __future__ import annotations
import mmap, os, struct, threading, time
import pygame

_W, _H = 1280, 720
_GRID = 64
_FMT = "<6I512B2iI4xQ3f3f3f3f4i"
_HEADER = struct.calcsize(_FMT)
_PATH = "/dev/shm/settlewest_frame"
_mm = None
_g = None
_mouse_pos = (640, 360)
_mouse_last = (640, 360)
_mouse_buttons = 0
_pressed_keys = set()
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
    global _mm
    fd = os.open(_PATH, os.O_RDWR | os.O_CREAT, 0o600)
    _EXTRA = 4 + 256 * 24
    os.ftruncate(fd, _HEADER + _W * _H * 4 + _GRID * _GRID + _EXTRA)
    _mm = mmap.mmap(fd, _HEADER + _W * _H * 4 + _GRID * _GRID + _EXTRA,
                    access=mmap.ACCESS_WRITE)
    os.close(fd)
    struct.pack_into(_FMT, _mm, 0, 0x53574652, 1, _W, _H, 0, 0,
                     *([0] * 512), _W // 2, _H // 2, 0, 0,
                     0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
                     0.0, 1.0, 0.0, 0.0, 0.0, 1.0,
                     0, 0, _GRID, _GRID)


class _KeyState:
    def __getitem__(self, key):
        return key in _pressed_keys


def _get_pos():
    return _mouse_pos


def _get_rel():
    global _mouse_last
    dx = _mouse_pos[0] - _mouse_last[0]
    dy = _mouse_pos[1] - _mouse_last[1]
    _mouse_last = _mouse_pos
    return (dx, dy)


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
            global _mouse_pos, _mouse_buttons
            _mouse_pos = (int(mx), int(my))
            _mouse_buttons = int(mb)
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
    global _mm
    if _mm is None or _g is None:
        return
    try:
        screen = _g.screen
        raw = pygame.image.tostring(screen, "RGBA", False)
        _mm[_HEADER:_HEADER + len(raw)] = raw
        # Camera and ground grid.
        import view3d as _v3
        import mesh3d as _m
        fwd, right, up = _v3._cam(_g)
        ex, ey = _v3._eye_xy(_g)
        tx0 = int(float(_g.player.x) // 32.0) - 32
        ty0 = int(float(_g.player.y) // 32.0) - 32
        kinds = _g.world.block_kind_array(tx0, ty0, _GRID, _GRID)
        ids = bytearray(_GRID * _GRID)
        for y in range(_GRID):
            for x in range(_GRID):
                k = kinds[y, x]
                ids[y * _GRID + x] = (5 if k == "ocean" else
                                      2 if k == "sand" else
                                      3 if k == "snow" else
                                      4 if k == "dry" else 1)
        off = _HEADER + len(raw)
        _mm[off:off + len(ids)] = ids
        vals = [0.0] * 0
        struct.pack_into("<3f3f3f3f4i", _mm, 560,
                         float(ex), float(ey), float(_m.EYE_Z),
                         *[float(v) for v in fwd],
                         *[float(v) for v in right],
                         *[float(v) for v in up],
                         int(tx0), int(ty0), _GRID, _GRID)
        tree_off = off + len(ids)
        all_trees = list(getattr(_g, "view3d_trees", ())
                         or getattr(_g, "view_trees", ()) or ())
        all_trees = [t for t in all_trees
                     if not _g.world.is_ocean(float(t.x), float(t.y))]
        all_trees.sort(key=lambda t: (float(t.x)-float(ex))**2 +
                                     (float(t.y)-float(ey))**2)
        all_trees = all_trees[:256]
        struct.pack_into("<I", _mm, tree_off, len(all_trees))
        tp = tree_off + 4
        for t in all_trees:
            sp = str(getattr(t, "species", "broadleaf"))
            typ = 1.0 if sp == "conifer" else (2.0 if "palm" in sp else 0.0)
            struct.pack_into("<6f", _mm, tp,
                             float(t.x), float(t.y), float(t.canopy_r),
                             typ, 1.0 if getattr(t, "snowy", False) else 0.0,
                             1.0 if getattr(t, "felled", False) else 0.0)
            tp += 24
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
    g._native_stop = False
    threading.Thread(target=_read_input, daemon=True).start()
