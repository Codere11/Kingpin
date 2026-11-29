"""BlockProject -- standalone block/chunk renderer prototype.

This is deliberately separate from SettleWest gameplay.  It tests the intended
architecture: 32 px blocks, native top-face meshing, cached GPU buffers,
multiple streamed chunks, real SettleWest ground textures, and a walkable
camera.  No NPCs, saves, economy, or game state live here.
"""
from __future__ import annotations

import math
import os
import sys

import moderngl
import numpy as np
import pygame

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import atlas
import mesher
import game_source

W, H = 960, 540
BLOCK = 1.0           # one world unit = one block; the 32px art is a texture
CHUNK = 16            # 16x16 blocks per chunk
RADIUS = 6            # chunks around the camera
EYE = 1.70             # flat ground; only built blocks create elevation

VERT = """
#version 330
in vec3 in_pos;
in vec2 in_uv;
in float in_mat;
out vec2 v_uv;
out float v_mat;
out float v_dist;
uniform mat4 mvp;
uniform vec3 eye;
void main() {
    v_uv = in_uv; v_mat = in_mat;
    v_dist = distance(in_pos, eye);
    gl_Position = mvp * vec4(in_pos, 1.0);
}
"""
FRAG = """
#version 330
in vec2 v_uv; in float v_mat; in float v_dist;
uniform sampler2D tex;
out vec4 color;
void main() {
    int mi = int(floor(v_mat + 0.5)) - 1;
    vec2 tile = vec2(float(mi % 2), float(mi / 2));
    vec2 local = fract(v_uv);
    vec3 c = texture(tex, (tile + local) * 0.5).rgb;
    // Keep the streamed ground visible across the whole loaded radius; the
    // old fog started at 80 units and hid almost the entire world.
    float fog = clamp((v_dist - 70.0) / 35.0, 0.0, 1.0);
    c = mix(c, vec3(0.45, 0.65, 0.85), fog);
    color = vec4(c, 1.0);
}
"""


def perspective(fov, aspect, near, far):
    f = 1.0 / math.tan(fov * 0.5)
    m = np.zeros((4, 4), np.float32)
    m[0, 0] = f / aspect; m[1, 1] = f
    m[2, 2] = (far + near) / (near - far)
    m[2, 3] = (2 * far * near) / (near - far)
    m[3, 2] = -1.0
    return m


def look(eye, yaw, pitch):
    cp, sp = math.cos(pitch), math.sin(pitch)
    cy, sy = math.cos(yaw), math.sin(yaw)
    f = np.array((cy*cp, sy*cp, sp), np.float32)
    r = np.array((-sy, cy, 0.0), np.float32)
    u = np.cross(f, r)
    eye = np.array(eye, np.float32)
    m = np.eye(4, dtype=np.float32)
    m[0, :3], m[0, 3] = r, -r.dot(eye)
    m[1, :3], m[1, 3] = u, -u.dot(eye)
    m[2, :3], m[2, 3] = -f, f.dot(eye)
    return m


class Chunk:
    def __init__(self, cx, cy, vbo, count):
        self.cx, self.cy = cx, cy
        self.vbo, self.count = vbo, count


class World:
    def __init__(self, ctx, prog, tex):
        self.ctx = ctx
        self.prog = prog
        self.tex = tex
        self.source = game_source.SettleWestSource(seed=20240501)
        self.chunks = {}
        self.vaos = {}
        self._budget = 2
        self.rng = np.random.default_rng(20240501)

    def block_ids(self, cx, cy):
        # The block grid is SettleWest's actual tile grid: one block is one
        # 32px game tile.  No independent biome generation happens here.
        return self.source.ids_and_heights(cx, cy, CHUNK)

    def ensure(self, px, py):
        pcx, pcy = int(px // (CHUNK * BLOCK)), int(py // (CHUNK * BLOCK))
        needed = set()
        for cy in range(pcy - RADIUS, pcy + RADIUS + 1):
            for cx in range(pcx - RADIUS, pcx + RADIUS + 1):
                needed.add((cx, cy))
        for key in list(self.chunks):
            if key not in needed:
                self.chunks.pop(key).vbo.release()
                vao = self.vaos.pop(key, None)
                if vao:
                    vao.release()
        missing = [k for k in needed if k not in self.chunks]
        # Build nearest chunks first and only a few per frame.  Building the
        # whole radius synchronously before presenting is what made the window
        # sit on an empty/one-chunk frame during startup.
        missing.sort(key=lambda k: (k[0] * CHUNK * BLOCK - px) ** 2 +
                                  (k[1] * CHUNK * BLOCK - py) ** 2)
        for cx, cy in missing[:self._budget]:
            key = (cx, cy)
            ids, heights = self.block_ids(cx, cy)
            verts = mesher.mesh(ids, heights)
            if len(verts):
                # The native mesher emits block-local 0..15 coordinates.  They
                # must be scaled to world units before the chunk offset; the
                # missing *BLOCK left every chunk only 16 units wide while
                # chunks were placed 512 units apart.
                lx = verts[:, 0].copy()
                ly = verts[:, 1].copy()
                # Use unexpanded texture coordinates at chunk edges.  The mesh
                # itself overlaps by 0.02 units to hide raster seams, but if
                # that overlap is used for UVs the texture wraps and creates a
                # thin grey seam exactly at the chunk border.
                ux = np.clip(lx, 0.0, float(CHUNK))
                uy = np.clip(ly, 0.0, float(CHUNK))
                verts[:, 3] = (cx * CHUNK + ux) / 16.0
                verts[:, 4] = (cy * CHUNK + uy) / 16.0
                verts[:, 0] = lx * BLOCK + cx * CHUNK * BLOCK
                verts[:, 1] = ly * BLOCK + cy * CHUNK * BLOCK
            vbo = self.ctx.buffer(verts.tobytes())
            self.chunks[key] = Chunk(cx, cy, vbo, len(verts))

    def draw(self, mvp, eye):
        self.prog["mvp"].write(mvp.T.tobytes())
        self.prog["eye"].value = tuple(float(v) for v in eye)
        self.tex.use(0)
        self.prog["tex"] = 0
        # Whole-chunk distance culling.  The streamer may keep a ring of
        # chunks loaded for movement, but the renderer only submits chunks
        # inside the visible block radius.
        for key, ch in self.chunks.items():
            if not ch.count:
                continue
            ccx = (ch.cx + 0.5) * CHUNK * BLOCK
            ccy = (ch.cy + 0.5) * CHUNK * BLOCK
            if math.hypot(ccx - eye[0], ccy - eye[1]) > RADIUS * CHUNK * BLOCK + CHUNK * BLOCK:
                continue
            vao = self.vaos.get(key)
            if vao is None:
                vao = self.ctx.vertex_array(
                    self.prog, [(ch.vbo, "3f 2f 1f", "in_pos", "in_uv", "in_mat")])
                self.vaos[key] = vao
            vao.render()


def main():
    pygame.init()
    pygame.display.gl_set_attribute(pygame.GL_CONTEXT_MAJOR_VERSION, 3)
    pygame.display.gl_set_attribute(pygame.GL_CONTEXT_MINOR_VERSION, 3)
    pygame.display.set_mode((W, H), pygame.OPENGL | pygame.DOUBLEBUF)
    ctx = moderngl.create_context()
    prog = ctx.program(vertex_shader=VERT, fragment_shader=FRAG)
    _atlas_path = os.path.join(HERE, "atlas.png")
    if os.path.exists(_atlas_path):
        tex_surf = pygame.image.load(_atlas_path)
    else:
        tex_surf = atlas.build()
    tex = ctx.texture(tex_surf.get_size(), 4,
                      pygame.image.tostring(tex_surf, "RGBA", True))
    tex.filter = (0, 0)
    tex.repeat_x = True
    tex.repeat_y = True
    world3d = World(ctx, prog, tex)

    # A continuous ground underlay.  Chunk-edge raster gaps can then only
    # reveal more ground texture, never the grey/blue clear colour.
    base = np.array([
        [-5000, -5000, -0.05, -312.5, -312.5, 1],
        [ 5000, -5000, -0.05,  312.5, -312.5, 1],
        [ 5000,  5000, -0.05,  312.5,  312.5, 1],
        [-5000, -5000, -0.05, -312.5, -312.5, 1],
        [ 5000,  5000, -0.05,  312.5,  312.5, 1],
        [-5000,  5000, -0.05, -312.5,  312.5, 1],
    ], dtype=np.float32)
    base_vbo = ctx.buffer(base.tobytes())
    base_vao = ctx.vertex_array(prog, [(base_vbo, "3f 2f 1f", "in_pos", "in_uv", "in_mat")])

    eye = [0.0, 0.0, EYE]
    world3d._budget = 25
    world3d.ensure(eye[0], eye[1])
    world3d._budget = 2
    yaw, pitch = 0.0, -0.08
    running = True
    clock = pygame.time.Clock()
    pygame.mouse.set_visible(False)
    pygame.mouse.set_relative_mode(True)
    while running:
        for e in pygame.event.get():
            if e.type == pygame.QUIT or (e.type == pygame.KEYDOWN and e.key == pygame.K_ESCAPE):
                running = False
        mdx, mdy = pygame.mouse.get_rel()
        yaw += mdx * 0.0025
        pitch = max(-1.3, min(1.3, pitch - mdy * 0.0025))
        keys = pygame.key.get_pressed()
        dt = clock.tick(60) / 1000.0
        speed = 14.0 * dt
        fx, fy = math.cos(yaw), math.sin(yaw)
        rx, ry = -fy, fx
        if keys[pygame.K_w]: eye[0] += fx*speed; eye[1] += fy*speed
        if keys[pygame.K_s]: eye[0] -= fx*speed; eye[1] -= fy*speed
        if keys[pygame.K_d]: eye[0] += rx*speed; eye[1] += ry*speed
        if keys[pygame.K_a]: eye[0] -= rx*speed; eye[1] -= ry*speed
        # Walk on the block surface: no flying through the floor.
        eye[2] = EYE
        world3d.ensure(eye[0], eye[1])
        ctx.clear(0.45, 0.65, 0.85)
        mvp = perspective(math.radians(75), W/H, 0.05, RADIUS * CHUNK * BLOCK + 50.0) @ look(eye, yaw, pitch)
        prog["mvp"].write(mvp.T.tobytes())
        prog["eye"].value = tuple(float(v) for v in eye)
        tex.use(0)
        prog["tex"] = 0
        base_vao.render()
        world3d.draw(mvp, eye)
        pygame.display.flip()
    pygame.quit()


if __name__ == "__main__":
    main()
