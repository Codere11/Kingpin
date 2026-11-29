from __future__ import annotations
import ctypes, os, sys
import numpy as np

_LIB = None

def load():
    global _LIB
    if _LIB is None:
        p = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                         "libblockmesher.so")
        _LIB = ctypes.CDLL(p)
        _LIB.mesh_top.argtypes = [ctypes.POINTER(ctypes.c_uint8),
                                  ctypes.c_int, ctypes.c_int,
                                  ctypes.POINTER(ctypes.c_float),
                                  ctypes.c_int]
        _LIB.mesh_top.restype = ctypes.c_int
    return _LIB

def mesh(ids):
    ids = np.ascontiguousarray(ids, dtype=np.uint8)
    n = int(ids.size)
    out = np.zeros((n * 6, 6), dtype=np.float32)
    verts = load().mesh_top(
        ids.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)),
        int(ids.shape[1]), int(ids.shape[0]),
        out.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
        int(out.shape[0]))
    return out[:verts]
