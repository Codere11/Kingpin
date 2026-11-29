"""GPU rasterizer for SettleWest's projected objects.

The existing scene builders still assemble the draw list, but trees, animals,
buildings, NPCs and props are rasterized by the GPU into the ground framebuffer.
"""
from __future__ import annotations

import os
import sys

import numpy as np
import pygame

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_HERE)
for p in (_HERE, _ROOT):
    if p not in sys.path:
        sys.path.insert(0, p)

IW, IH = 280, 158
_VERT = """
#version 330
in vec2 in_pos; in vec4 in_col; out vec4 v_col;
void main(){v_col=in_col;gl_Position=vec4(in_pos,0.0,1.0);}
"""
_FRAG = """
#version 330
in vec4 v_col; out vec4 color;
void main(){color=v_col;}
"""
_SVERT = """
#version 330
in vec2 in_pos; in vec2 in_uv; out vec2 v_uv;
void main(){v_uv=in_uv;gl_Position=vec4(in_pos,0.0,1.0);}
"""
_SFRAG = """
#version 330
in vec2 v_uv; uniform sampler2D tex; out vec4 color;
void main(){vec4 c=texture(tex,v_uv);if(c.a<0.02)discard;color=c;}
"""


class GPUScene:
    def __init__(self):
        import glpresent
        self.ctx = glpresent.ensure_context()
        self.poly = self.ctx.program(vertex_shader=_VERT, fragment_shader=_FRAG)
        self.sprite = self.ctx.program(vertex_shader=_SVERT,
                                       fragment_shader=_SFRAG)
        self.texs = {}

    def _ndc(self, x, y):
        return (x / IW * 2.0 - 1.0, 1.0 - y / IH * 2.0)

    def _texture(self, image):
        key = id(image)
        got = self.texs.get(key)
        if got is not None:
            return got
        try:
            raw = pygame.image.tostring(image, "RGBA", True)
            tex = self.ctx.texture(image.get_size(), 4, raw)
            tex.filter = (0, 0)
            self.texs[key] = tex
            return tex
        except Exception:
            return None

    def _faces(self, ops):
        rows = []
        for op in ops:
            if op[1] == "face":
                pts, col = op[2], op[3]
            else:
                pts, col = op[3], op[4]
            if len(pts) < 3:
                continue
            c = (col[0] / 255.0, col[1] / 255.0, col[2] / 255.0, 1.0)
            p0 = self._ndc(*pts[0])
            for i in range(1, len(pts) - 1):
                p1 = self._ndc(*pts[i])
                p2 = self._ndc(*pts[i + 1])
                for p in (p0, p1, p2):
                    rows.extend((p[0], p[1], c[0], c[1], c[2], c[3]))
        if not rows:
            return
        vbo = self.ctx.buffer(np.asarray(rows, "f4").tobytes())
        vao = self.ctx.vertex_array(
            self.poly, [(vbo, "2f 4f", "in_pos", "in_col")])
        vao.render(mode=self.ctx.TRIANGLES)
        vao.release(); vbo.release()

    def _sprite(self, image, sx, sy, dw, dh, ax, ay):
        tex = self._texture(image)
        if tex is None:
            return
        x0, y0 = sx - ax, sy - ay
        x1, y1 = x0 + dw, y0 + dh
        a = self._ndc(x0, y0); b = self._ndc(x1, y0)
        c = self._ndc(x1, y1); d = self._ndc(x0, y1)
        # The texture upload is vertically flipped for OpenGL.  Screen-top
        # must sample v=1 and screen-bottom v=0, or every tree/animal is
        # upside down.
        rows = ((a[0],a[1],0,1),(b[0],b[1],1,1),(c[0],c[1],1,0),
                (a[0],a[1],0,1),(c[0],c[1],1,0),(d[0],d[1],0,0))
        vbo = self.ctx.buffer(np.asarray(rows, "f4").tobytes())
        tex.use(0); self.sprite["tex"] = 0
        vao = self.ctx.vertex_array(self.sprite, [(vbo, "2f 2f", "in_pos", "in_uv")])
        vao.render(mode=self.ctx.TRIANGLES)
        vao.release(); vbo.release()

    def draw(self, scene, width, height):
        ctx = self.ctx
        ctx.viewport = (0, 0, int(width), int(height))
        ctx.enable(ctx.BLEND)
        ctx.blend_func = ctx.SRC_ALPHA, ctx.ONE_MINUS_SRC_ALPHA
        self._faces(scene.ground_ops)
        scene.ops.sort(key=lambda op: op[0], reverse=True)
        run = []
        for op in scene.ops:
            if op[1] == "face":
                run.append(op)
            else:
                if run:
                    self._faces(run); run = []
                self._sprite(op[2], op[3], op[4], op[5], op[6], op[7], op[8])
        if run:
            self._faces(run)
        ctx.disable(ctx.BLEND)


_scene = None


def get_scene():
    global _scene
    if _scene is None:
        _scene = GPUScene()
    return _scene
