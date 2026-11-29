"""Thin ctypes bridge to the optional native triangle rasterizer."""
from __future__ import annotations

import ctypes
import os
import sys

import numpy as np

_LIB = None
_TRIES = False


def _path():
    base = getattr(sys, "_MEIPASS", None)
    if base:
        p = os.path.join(base, "native_raster.so")
        if os.path.exists(p):
            return p
    here = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(here, "native_raster.so")


def load():
    global _LIB, _TRIES
    if _TRIES:
        return _LIB
    _TRIES = True
    try:
        lib = ctypes.CDLL(_path())
        lib.raster_triangles.argtypes = [ctypes.POINTER(ctypes.c_uint8),
                                         ctypes.c_int, ctypes.c_int,
                                         ctypes.POINTER(ctypes.c_float),
                                         ctypes.c_int]
        lib.raster_triangles.restype = ctypes.c_int
        _LIB = lib
    except Exception:
        _LIB = None
    return _LIB


def raster(surface, triangles):
    """Fill screen-space triangles into a pygame RGB surface.

    triangles is an (n, 3, 5) float32 array: x, y, r, g, b per vertex.
    Returns True if the native path ran, False to let Pygame fall back.
    """
    lib = load()
    if lib is None or not isinstance(triangles, np.ndarray) or triangles.size == 0:
        return False
    try:
        import pygame
        w, h = surface.get_size()
        arr = pygame.surfarray.pixels3d(surface)
        data = np.ascontiguousarray(triangles, dtype=np.float32)
        lib.raster_triangles(
            arr.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)),
            int(w), int(h),
            data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            int(data.shape[0]))
        del arr
        return True
    except Exception:
        return False


def raster_scatter(surface, scene, cells):
    """Rasterize native flat ground detail from cell descriptors in C++."""
    lib = load()
    if lib is None or not cells:
        return False
    try:
        import pygame
        arr = pygame.surfarray.pixels3d(surface)
        data = np.ascontiguousarray(cells, dtype=np.float32)
        right = np.ascontiguousarray(scene.right, dtype=np.float32)
        up = np.ascontiguousarray(scene.up, dtype=np.float32)
        fwd = np.ascontiguousarray(scene.fwd, dtype=np.float32)
        lib.raster_scatter.argtypes = [
            ctypes.POINTER(ctypes.c_uint8), ctypes.c_int, ctypes.c_int,
            ctypes.c_float, ctypes.c_float, ctypes.c_float,
            ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_float),
            ctypes.POINTER(ctypes.c_float), ctypes.c_float,
            ctypes.POINTER(ctypes.c_float), ctypes.c_int]
        lib.raster_scatter.restype = ctypes.c_int
        w, h = surface.get_size()
        lib.raster_scatter(
            arr.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)), int(w), int(h),
            float(scene.ex), float(scene.ey), float(56.0),
            right.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            up.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            fwd.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            float(280.0 / (2.0 * __import__("math").tan(__import__("math").radians(78.0) * 0.5))),
            data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            int(data.shape[0]))
        del arr
        return True
    except Exception:
        return False
