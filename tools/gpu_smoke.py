"""Isolated SDL/OpenGL smoke test: no game, no HUD, no FBO indirection."""
import math
import os
import sys

import numpy as np
import pygame
import moderngl

pygame.init()
pygame.display.set_mode((960, 540), pygame.OPENGL | pygame.DOUBLEBUF | pygame.RESIZABLE)
pygame.display.set_caption("GPU smoke test")
ctx = moderngl.create_context(require=330)
prog = ctx.program(
    vertex_shader="""
    #version 330
    in vec3 in_pos;
    in vec3 in_col;
    uniform mat4 mvp;
    out vec3 v_col;
    void main() { gl_Position = mvp * vec4(in_pos, 1.0); v_col = in_col; }
    """,
    fragment_shader="""
    #version 330
    in vec3 v_col;
    out vec4 f_color;
    void main() { f_color = vec4(v_col, 1.0); }
    """)
verts = []
cols = []
# six faces of a cube
faces = [
    ((-1,-1, 1),( 1,-1, 1),( 1, 1, 1),(-1, 1, 1),(0.9,0.2,0.2)),
    (( 1,-1,-1),(-1,-1,-1),(-1, 1,-1),( 1, 1,-1),(0.2,0.9,0.2)),
    ((-1,-1,-1),(-1,-1, 1),(-1, 1, 1),(-1, 1,-1),(0.2,0.2,0.9)),
    (( 1,-1, 1),( 1,-1,-1),( 1, 1,-1),( 1, 1, 1),(0.9,0.9,0.2)),
    ((-1, 1, 1),( 1, 1, 1),( 1, 1,-1),(-1, 1,-1),(0.9,0.2,0.9)),
    ((-1,-1,-1),( 1,-1,-1),( 1,-1, 1),(-1,-1, 1),(0.2,0.9,0.9)),
]
for a,b,c,d,col in faces:
    for p in (a,b,c,a,c,d):
        verts.append(p); cols.append(col)
vbo = ctx.buffer(np.hstack((np.asarray(verts,np.float32),np.asarray(cols,np.float32))).astype('f4').tobytes())
vao = ctx.vertex_array(prog, [(vbo, '3f 3f', 'in_pos', 'in_col')])
clock = pygame.time.Clock()
t0 = pygame.time.get_ticks()
frames = 0
while pygame.time.get_ticks() - t0 < 12000:
    for e in pygame.event.get():
        if e.type == pygame.QUIT:
            pygame.quit(); sys.exit(0)
    w,h = pygame.display.get_window_size()
    ctx.viewport=(0,0,w,h)
    ctx.clear(0.17,0.35,0.55,1.0)
    a = pygame.time.get_ticks()/1000.0
    c,s = math.cos(a),math.sin(a)
    # rotate around Y and X, simple perspective
    ry = np.array([[c,0,s,0],[0,1,0,0],[-s,0,c,0],[0,0,0,1]],np.float32)
    cx,sx = math.cos(a*.5),math.sin(a*.5)
    rx = np.array([[1,0,0,0],[0,cx,-sx,0],[0,sx,cx,0],[0,0,0,1]],np.float32)
    p = np.array([[1.5,0,0,0],[0,1.5,0,0],[0,0,-1,-3],[0,0,-1,0]],np.float32)
    mvp = p @ rx @ ry
    prog['mvp'].write(mvp.T.tobytes())
    vao.render(mode=ctx.TRIANGLES)
    pygame.display.flip()
    frames += 1
    clock.tick(60)
print('frames',frames)
pygame.quit()
