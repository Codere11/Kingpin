"""Versioned world-space scene descriptor protocol (C++ scene builder 3A)."""
from __future__ import annotations
import struct

VERSION = 1
TREE, ANIMAL, NPC, BUILDING, PLANT, EFFECT = 1, 2, 3, 4, 5, 6
FMT = "<II8fII"
DESC_SIZE = struct.calcsize(FMT)
assert DESC_SIZE == 48


def pack(kind, ident, x, y, z, fx, fy, scale=1.0, phase=0.0,
         species=0, color=0):
    return struct.pack(FMT, int(kind), int(ident), float(x), float(y),
                       float(z), float(fx), float(fy), float(scale),
                       float(phase), int(species), int(color))
