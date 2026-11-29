"""Ground-only backend for SettleWest.

Renders the block ground with the BlockProject mesher into an offscreen
framebuffer and returns a transparent RGBA surface.  It does not own NPCs,
animals, buildings or gameplay; those remain on SettleWest's existing path.
"""
from __future__ import annotations

import math
import os
import queue
import sys
import threading

import moderngl
import numpy as np
import pygame

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
for p in (HERE, ROOT):
    if p not in sys.path:
        sys.path.insert(0, p)

import atlas
import game_source
import mesher

def _log(*a):
    try:
        import plog
        plog.log("BLOCKGROUND", *a)
    except Exception:
        pass

BLOCK = 32.0
CHUNK = 16
IW, IH = 280, 158
FOV = math.radians(78.0)
EYE_Z = 56.0

VERT = """
#version 330
in vec3 in_pos;
in vec2 in_uv;
in float in_mat;
out vec2 v_uv;
out float v_mat;
uniform mat4 mvp;
void main() { v_uv=in_uv; v_mat=in_mat; gl_Position=mvp*vec4(in_pos,1.0); }
"""
FRAG = """
#version 330
in vec2 v_uv; in float v_mat;
uniform sampler2DArray tex;
out vec4 color;
void main() {
    int mi = clamp(int(floor(v_mat + 0.5)) - 1, 0, 4);
    vec3 c = texture(tex, vec3(v_uv, float(mi))).rgb;
    color = vec4(c, 1.0);
}
"""


def perspective(fov, aspect, near=1.0, far=12000.0):
    f = 1.0 / math.tan(fov * 0.5)
    m = np.zeros((4, 4), np.float32)
    m[0, 0] = f / aspect; m[1, 1] = f
    m[2, 2] = (far + near) / (near - far)
    m[2, 3] = (2 * far * near) / (near - far)
    m[3, 2] = -1.0
    return m


def look(eye, fwd, right, up):
    eye = np.asarray(eye, np.float32)
    f = np.asarray(fwd, np.float32)
    r = np.asarray(right, np.float32)
    u = np.asarray(up, np.float32)
    m = np.eye(4, dtype=np.float32)
    m[0, :3], m[0, 3] = r, -r.dot(eye)
    m[1, :3], m[1, 3] = u, -u.dot(eye)
    m[2, :3], m[2, 3] = -f, f.dot(eye)
    return m


class GroundBackend:
    def __init__(self, seed=20240501, world_obj=None):
        _log("init ctx")
        # Use the SDL window's real OpenGL context.  A standalone context
        # renders correctly into its own FBO but cannot present to the game
        # window, which was the black-screen failure.
        import glpresent
        self.ctx = glpresent.ensure_context()
        _log("ctx ok")
        self.fbo = self.ctx.simple_framebuffer((IW, IH), components=4)
        self.prog = self.ctx.program(vertex_shader=VERT, fragment_shader=FRAG)
        _log("atlas build")
        layers = atlas.build()
        _log("atlas ok")
        data = b"".join(pygame.image.tostring(a, "RGBA", True) for a in layers)
        self.tex = self.ctx.texture_array((512, 512, len(layers)), 4, data)
        self.tex.filter = (0, 0)
        self.tex.repeat_x = True
        self.tex.repeat_y = True
        _log("source build")
        self.source = game_source.SettleWestSource(seed=seed, world_obj=world_obj)
        _log("source ok")
        self.chunks = {}
        self.vaos = {}
        self.budget = 1
        self.max_chunks = 384
        self._use = {}
        self._use_n = 0
        self._jobs = queue.Queue()
        self._done = queue.Queue()
        self._queued = set()
        threading.Thread(target=self._worker, daemon=True).start()

    def _build_cpu(self, cx, cy):
        ids, heights = self.source.ids_and_heights(cx, cy, CHUNK)
        verts = mesher.mesh(ids, heights)
        if len(verts):
            lx = verts[:, 0].copy()
            ly = verts[:, 1].copy()
            ux = np.clip(lx, 0.0, float(CHUNK))
            uy = np.clip(ly, 0.0, float(CHUNK))
            verts[:, 3] = (cx * CHUNK + ux) / 16.0
            verts[:, 4] = (cy * CHUNK + uy) / 16.0
            verts[:, 0] = lx * BLOCK + cx * CHUNK * BLOCK
            verts[:, 1] = ly * BLOCK + cy * CHUNK * BLOCK
        return verts

    def _worker(self):
        while True:
            cx, cy = self._jobs.get()
            try:
                verts = self._build_cpu(cx, cy)
                self._done.put(((cx, cy), verts))
            except Exception as exc:
                _log("chunk worker failed", repr(exc)[:120])
                self._done.put(((cx, cy), None))

    def _drain(self):
        while True:
            try:
                key, verts = self._done.get_nowait()
            except queue.Empty:
                break
            self._queued.discard(key)
            if verts is None:
                continue
            if key in self.chunks:
                continue
            self.chunks[key] = self.ctx.buffer(verts.tobytes())

    def ensure(self, px, py, fwd, right, radius=4):
        """Build only chunks in front of the player; keep built chunks cached.

        Chunks are never rebuilt while they remain in the LRU cache.  Only
        missing, in-view chunks are queued, one per frame.
        """
        pcx = int(px // (CHUNK * BLOCK))
        pcy = int(py // (CHUNK * BLOCK))
        fx, fy = float(fwd[0]), float(fwd[1])
        rx, ry = float(right[0]), float(right[1])
        span = CHUNK * BLOCK
        needed = []
        for cy in range(pcy - radius, pcy + radius + 1):
            for cx in range(pcx - radius, pcx + radius + 1):
                wx = (cx + 0.5) * span
                wy = (cy + 0.5) * span
                dx, dy = wx - px, wy - py
                forward = dx * fx + dy * fy
                side = dx * rx + dy * ry
                if forward < -span * 0.55:
                    continue
                if abs(side) > max(span * 1.6, forward * 1.9):
                    continue
                needed.append((cx, cy))
        self._use_n += 1
        missing = []
        for key in needed:
            self._use[key] = self._use_n
            if key not in self.chunks:
                missing.append(key)
        missing.sort(key=lambda k: (k[0]*span-px)**2 + (k[1]*span-py)**2)
        self._drain()
        for key in missing:
            if len(self._queued) >= 16:
                break
            if key in self._queued:
                continue
            self._queued.add(key)
            self._jobs.put(key)
        # LRU eviction only when the cache is genuinely full, never just
        # because the player looked away.
        if len(self.chunks) > self.max_chunks:
            keep = set(needed)
            for key in sorted(self.chunks, key=lambda k: self._use.get(k, 0)):
                if len(self.chunks) <= self.max_chunks:
                    break
                if key in keep:
                    continue
                self.chunks.pop(key).release()
                vao = self.vaos.pop(key, None)
                if vao:
                    vao.release()
                self._use.pop(key, None)


    def render_direct(self, ex, ey, fwd, right, up, width, height, scene=None,
                      trees=None):
        self.ensure(ex, ey, fwd, right)
        self._drain()
        ctx = self.ctx
        ctx.screen.use()
        ctx.viewport = (0, 0, int(width), int(height))
        ctx.clear(0.45, 0.65, 0.85, 1.0)
        ctx.disable(ctx.DEPTH_TEST)
        proj = perspective(FOV, float(width) / max(1.0, float(height)),
                           1.0, 12000.0)
        mvp = proj @ look((ex, ey, EYE_Z), fwd, right, up)
        self.prog["mvp"].write(mvp.T.tobytes())
        self.tex.use(0)
        self.prog["tex"] = 0
        for key, vbo in self.chunks.items():
            ccx = (key[0] + 0.5) * CHUNK * BLOCK
            ccy = (key[1] + 0.5) * CHUNK * BLOCK
            dx, dy = ccx - ex, ccy - ey
            forward = dx * fwd[0] + dy * fwd[1]
            side = dx * right[0] + dy * right[1]
            if forward < -CHUNK * BLOCK * 0.55:
                continue
            if abs(side) > max(CHUNK * BLOCK * 1.6, forward * 1.9):
                continue
            vao = self.vaos.get(key)
            if vao is None:
                vao = ctx.vertex_array(
                    self.prog, [(vbo, "3f 2f 1f", "in_pos", "in_uv", "in_mat")])
                self.vaos[key] = vao
            vao.render()
        if trees:
            try:
                from BlockProject.gpu_trees import get_renderer
                get_renderer().draw(trees, mvp)
            except Exception as _te:
                _log("gpu trees failed", repr(_te)[:120])
        if scene is not None:
            from BlockProject.gpu_scene import get_scene
            get_scene().draw(scene, width, height)

    def render(self, ex, ey, fwd, right, up, scene=None):
        import time as _time
        _p0 = _time.perf_counter()
        if not getattr(self, "_logged_render", False):
            self._logged_render = True
            _log("first render")
        self.ensure(ex, ey, fwd, right)
        self._drain()
        _p1 = _time.perf_counter()
        self.fbo.use()
        self.ctx.viewport = (0, 0, IW, IH)
        self.ctx.clear(0.0, 0.0, 0.0, 0.0)
        self.ctx.disable(self.ctx.DEPTH_TEST)
        proj = perspective(FOV, IW / float(IH), 1.0, 12000.0)
        mvp = proj @ look((ex, ey, EYE_Z), fwd, right, up)
        self.prog["mvp"].write(mvp.T.tobytes())
        self.tex.use(0)
        self.prog["tex"] = 0
        for key, vbo in self.chunks.items():
            ccx = (key[0] + 0.5) * CHUNK * BLOCK
            ccy = (key[1] + 0.5) * CHUNK * BLOCK
            dx, dy = ccx - ex, ccy - ey
            forward = dx * fwd[0] + dy * fwd[1]
            side = dx * right[0] + dy * right[1]
            if forward < -CHUNK * BLOCK * 0.55:
                continue
            if abs(side) > max(CHUNK * BLOCK * 1.6, forward * 1.9):
                continue
            self._use[key] = self._use_n
            vao = self.vaos.get(key)
            if vao is None:
                vao = self.ctx.vertex_array(
                    self.prog, [(vbo, "3f 2f 1f", "in_pos", "in_uv", "in_mat")])
                self.vaos[key] = vao
            vao.render()
        _p2 = _time.perf_counter()
        if scene is not None:
            try:
                from BlockProject.gpu_scene import get_scene
                get_scene().draw(scene, IW, IH)
            except Exception as _ge:
                _log("gpu objects failed", repr(_ge)[:120])
        _p3 = _time.perf_counter()
        _log("before read")
        data = self.fbo.read(components=4, alignment=1)
        _p4 = _time.perf_counter()
        if os.environ.get("KINGPIN_PROFILE") and (not hasattr(self, "_prof") or _p0 - self._prof > 3.0):
            self._prof = _p0
            _log("BPROF ensure %.1f ground %.1f objects %.1f read %.1f ms"
                 % ((_p1-_p0)*1000.0, (_p2-_p1)*1000.0,
                    (_p3-_p2)*1000.0, (_p4-_p3)*1000.0))
        _log("after read")
        surf = pygame.image.frombuffer(data, (IW, IH), "RGBA")
        surf = pygame.transform.flip(surf, False, True)
        return surf


_backend = None
_backend_seed = None


def get_backend(seed=20240501, world_obj=None):
    global _backend, _backend_seed
    seed = int(seed)
    key = (seed, id(world_obj))
    if _backend is None or _backend_seed != key:
        _backend = GroundBackend(seed=seed, world_obj=world_obj)
        _backend_seed = key
    return _backend
