"""Step 2: publish the running SettleWest frame to the native SDL host.

The game keeps its simulation and software rendering.  Pygame runs against
the dummy video driver; this module creates the shared frame, forwards SDL
input from the native host, and publishes each presented frame.
"""
from __future__ import annotations

import mmap
import os
import struct
import threading
import time

import pygame

_W, _H = 1280, 720
_HEADER_FMT = "<6I512B2iI4xQ"
_HEADER = struct.calcsize(_HEADER_FMT)
_PATH = "/dev/shm/settlewest_frame"
_mm = None
_g = None

# SDL scancodes for the controls the game actually uses.
_KEYMAP = {
    4: pygame.K_a, 7: pygame.K_d, 22: pygame.K_s, 26: pygame.K_w,
    82: pygame.K_UP, 81: pygame.K_DOWN, 80: pygame.K_LEFT,
    79: pygame.K_RIGHT, 40: pygame.K_RETURN, 41: pygame.K_ESCAPE,
    43: pygame.K_TAB, 44: pygame.K_SPACE,
    224: pygame.K_LCTRL, 225: pygame.K_LSHIFT,
    8: pygame.K_e, 9: pygame.K_f, 10: pygame.K_g, 11: pygame.K_h,
    12: pygame.K_i, 13: pygame.K_j, 14: pygame.K_k, 15: pygame.K_l,
    16: pygame.K_m, 17: pygame.K_n, 18: pygame.K_o, 19: pygame.K_p,
    20: pygame.K_q, 21: pygame.K_r, 23: pygame.K_t, 24: pygame.K_u,
    25: pygame.K_v, 27: pygame.K_x, 28: pygame.K_y, 29: pygame.K_z,
    30: pygame.K_1, 31: pygame.K_2, 32: pygame.K_3, 33: pygame.K_4,
    34: pygame.K_5, 35: pygame.K_6, 36: pygame.K_7, 37: pygame.K_8,
    38: pygame.K_9, 39: pygame.K_0,
}


def _open():
    global _mm
    fd = os.open(_PATH, os.O_RDWR | os.O_CREAT, 0o600)
    os.ftruncate(fd, _HEADER + _W * _H * 4)
    _mm = mmap.mmap(fd, _HEADER + _W * _H * 4,
                    access=mmap.ACCESS_WRITE)
    os.close(fd)
    struct.pack_into(_HEADER_FMT, _mm, 0,
                     0x53574652, 1, _W, _H, 0, 0,
                     *([0] * 512), _W // 2, _H // 2, 0, 0)


def _read_input():
    keys = bytearray(512)
    buttons = 0
    last = None
    while _g is not None and not getattr(_g, "_native_stop", False):
        try:
            raw = _mm[24:24 + 512]
            if raw != keys:
                for code, down in enumerate(raw):
                    if down == keys[code]:
                        continue
                    key = _KEYMAP.get(code)
                    if key is None:
                        continue
                    pygame.event.post(pygame.event.Event(
                        pygame.KEYDOWN if down else pygame.KEYUP,
                        key=key, unicode="", mod=0, scancode=code))
                keys[:] = raw
            mx, my, mb = struct.unpack_from("<2iI", _mm, 536)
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
        seq = struct.unpack_from("<I", _mm, 16)[0] + 1
        struct.pack_into("<I", _mm, 16, seq)
    except Exception:
        pass


def install(g):
    global _g
    _g = g
    _open()
    pygame.display.flip = _flip
    g._native_stop = False
    threading.Thread(target=_read_input, daemon=True).start()
    return _flip
