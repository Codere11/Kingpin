"""BlockProject -- standalone voxel/block rendering prototype.

This is intentionally separate from SettleWest gameplay.  It borrows only
ground textures from the main game and tests the block/chunk pipeline:
32px blocks, a native top-face mesher, cached GPU mesh buffers, camera and
atlas rendering.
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
import atlas
import mesher

W, H = 960, 540
GRID = 64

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
uniform sampler2D tex;
out vec4 color;
void main() {
    float col = mod(v_mat - 1.0, 4.0);
    float row = floor((v_mat - 1.0) / 4.0);
    vec2 uv = (vec2(col, row) + v_uv) * 0.25;
    color = texture(tex, uv);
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


def main():
    pygame.init()
    pygame.display.gl_set_attribute(pygame.GL_CONTEXT_MAJOR_VERSION, 3)
    pygame.display.gl_set_attribute(pygame.GL_CONTEXT_MINOR_VERSION, 3)
    pygame.display.set_mode((W, H), pygame.OPENGL | pygame.DOUBLEBUF)
    ctx = moderngl.create_context()
    prog = ctx.program(vertex_shader=VERT, fragment_shader=FRAG)
    tex_surf = atlas.build()
    tex = ctx.texture(tex_surf.get_size(), 4,
                      pygame.image.tostring(tex_surf, "RGBA", True))
    tex.filter = (0, 0)

    rng = np.random.default_rng(20240501)
    ids = np.ones((GRID, GRID), np.uint8)
    # A few biome-ish material patches so the atlas is visibly in use.
    ids[:GRID//3] = 2
    ids[:, :GRID//4] = 3
    ids[GRID//2:] = 1
    verts = mesher.mesh(ids)
    vbo = ctx.buffer(verts.tobytes())
    vao = ctx.vertex_array(prog, [(vbo, "3f 2f 1f", "in_pos", "in_uv", "in_mat")])

    eye = np.array([GRID/2, GRID/2, 1.7], np.float32)
    yaw, pitch = 0.0, -0.05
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
        pitch = max(-1.35, min(1.35, pitch - mdy * 0.0025))
        keys = pygame.key.get_pressed()
        dt = clock.tick(60) / 1000.0
        speed = 14.0 * dt
        dx, dy = math.cos(yaw), math.sin(yaw)
        if keys[pygame.K_w]: eye[0] += dx*speed; eye[1] += dy*speed
        if keys[pygame.K_s]: eye[0] -= dx*speed; eye[1] -= dy*speed
        if keys[pygame.K_a]: eye[0] -= dy*speed; eye[1] += dx*speed
        if keys[pygame.K_d]: eye[0] += dy*speed; eye[1] -= dx*speed
        if keys[pygame.K_LSHIFT]: eye[2] += speed
        if keys[pygame.K_LCTRL]: eye[2] -= speed
        if keys[pygame.K_LEFT]: yaw -= 1.7*dt
        if keys[pygame.K_RIGHT]: yaw += 1.7*dt
        ctx.clear(0.45, 0.65, 0.85)
        mvp = perspective(math.radians(75), W/H, 0.05, 200.0) @ look(eye, yaw, pitch)
        prog["mvp"].write(mvp.T.tobytes())
        tex.use(0); prog["tex"] = 0
        vao.render()
        pygame.display.flip()
    pygame.quit()


if __name__ == "__main__":
    main()
