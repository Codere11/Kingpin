"""World-space GPU tree renderer.

Tree meshes are generated once from the existing low-poly tree geometry and
uploaded as GPU vertex buffers.  The CPU no longer projects every tree vertex
on every frame; the camera is only a uniform.
"""
from __future__ import annotations

import os
import sys

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
for p in (_HERE, _ROOT):
    if p not in sys.path:
        sys.path.insert(0, p)

import mesh3d

_VERT = """
#version 330
in vec3 in_pos;
in vec3 in_col;
out vec3 v_col;
uniform mat4 mvp;
void main(){v_col=in_col;gl_Position=mvp*vec4(in_pos,1.0);}
"""
_FRAG = """
#version 330
in vec3 v_col;
out vec4 color;
void main(){color=vec4(v_col,1.0);}
"""


class GPUTrees:
    def __init__(self):
        import glpresent
        self.ctx = glpresent.ensure_context()
        self.prog = self.ctx.program(vertex_shader=_VERT, fragment_shader=_FRAG)
        self.cache = {}

    def _mesh(self, tree):
        key = (id(tree), bool(getattr(tree, "felled", False)))
        got = self.cache.get(key)
        if got is not None:
            return got
        rows = []
        try:
            faces = mesh3d._tree_faces(tree)
        except Exception:
            faces = ()
        for pts, col in faces:
            if len(pts) < 3:
                continue
            c = (col[0] / 255.0, col[1] / 255.0, col[2] / 255.0)
            p0 = pts[0]
            for i in range(1, len(pts) - 1):
                for p in (p0, pts[i], pts[i + 1]):
                    rows.extend((float(p[0]), float(p[1]), float(p[2]),
                                 c[0], c[1], c[2]))
        if not rows:
            got = None
        else:
            vbo = self.ctx.buffer(np.asarray(rows, "f4").tobytes())
            got = (vbo, len(rows) // 6)
        if len(self.cache) > 256:
            for k, val in list(self.cache.items())[:64]:
                if val is not None:
                    val[0].release()
                self.cache.pop(k, None)
        self.cache[key] = got
        return got

    def draw(self, trees, mvp):
        self.prog["mvp"].write(np.asarray(mvp, np.float32).T.tobytes())
        for tree in trees:
            got = self._mesh(tree)
            if got is None:
                continue
            vbo, count = got
            vao = self.ctx.vertex_array(
                self.prog, [(vbo, "3f 3f", "in_pos", "in_col")])
            vao.render(mode=self.ctx.TRIANGLES)
            vao.release()


_renderer = None


def get_renderer():
    global _renderer
    if _renderer is None:
        _renderer = GPUTrees()
    return _renderer


def invalidate(tree=None):
    if _renderer is None:
        return
    if tree is None:
        _renderer.cache.clear()
        return
    for key in list(_renderer.cache):
        if key[0] == id(tree):
            val = _renderer.cache.pop(key, None)
            if val is not None:
                val[0].release()
