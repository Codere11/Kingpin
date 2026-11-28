"""gpu3d.py -- first GPU world-rendering path.

The simulation and HUD remain pygame/Python.  This module owns a standalone
OpenGL context, renders the cached world faces and actor billboards on the
GPU, and hands back one pygame surface for the existing HUD compositor.
"""
from __future__ import annotations

import math

import numpy as np
import pygame

import mesh3d

_CTX = None
_FBO = None
_SIZE = (280, 158)
_WORLD = None
_RAW = None
_RAW_KEY = None
_TEXTURES = {}
_SPRITE_PROG = None
_SPRITE_VBO = None


def _ctx():
    global _CTX, _FBO
    if _CTX is not None:
        return _CTX
    import moderngl
    ctx = moderngl.create_standalone_context(require=330)
    fbo = ctx.simple_framebuffer(_SIZE, components=3)
    _CTX, _FBO = ctx, fbo
    return _CTX


def _mat4_view(ex, ey, ez, fwd, right, up):
    # world -> camera: rows are right/up/forward, camera at eye
    f = np.array(fwd, np.float32)
    r = np.array(right, np.float32)
    u = np.array(up, np.float32)
    eye = np.array((ex, ey, ez), np.float32)
    m = np.eye(4, dtype=np.float32)
    m[0, :3], m[0, 3] = r, -float(np.dot(r, eye))
    m[1, :3], m[1, 3] = u, -float(np.dot(u, eye))
    m[2, :3], m[2, 3] = f, -float(np.dot(f, eye))
    return m


def _mat4_proj(fov, aspect, near=0.1, far=6000.0):
    f = 1.0 / math.tan(fov * 0.5)
    m = np.zeros((4, 4), np.float32)
    m[0, 0] = f / aspect
    m[1, 1] = f
    m[2, 2] = (far + near) / (near - far)
    m[2, 3] = (2 * far * near) / (near - far)
    m[3, 2] = -1.0
    return m


def _raw(g, fwd, right, up, ex, ey, now):
    global _RAW, _RAW_KEY
    # Static world geometry only needs rebuilding when the local region or a
    # ticked world state changes.  Actor billboards are supplied separately.
    key = (int(ex // 96), int(ey // 96), int(now * 2.0))
    if _RAW is not None and key == _RAW_KEY:
        return _RAW
    raw = mesh3d.RawScene(fwd, right, up, ex, ey,
                          bool(getattr(g, "night", False)))
    try:
        mesh3d.build_scene(g, fwd, right, up, ex, ey, scene=raw)
    except Exception:
        raw.faces = []
    raw._key = key
    _RAW, _RAW_KEY = raw, key
    return raw


def _ensure_world(ctx):
    global _WORLD
    if _WORLD is not None:
        return _WORLD
    prog = ctx.program(
        vertex_shader="""
        #version 330
        in vec3 in_pos;
        in vec3 in_col;
        uniform mat4 mvp;
        uniform vec3 eye;
        out vec3 v_col;
        out float v_fog;
        void main() {
            gl_Position = mvp * vec4(in_pos, 1.0);
            v_col = in_col;
            float d = distance(in_pos, eye);
            v_fog = clamp((d - 1200.0) / 5200.0, 0.0, 0.66);
        }
        """,
        fragment_shader="""
        #version 330
        in vec3 v_col;
        in float v_fog;
        out vec4 f_color;
        void main() {
            vec3 fog = vec3(0.74, 0.76, 0.73);
            f_color = vec4(mix(v_col / 255.0, fog, v_fog), 1.0);
        }
        """)
    _WORLD = {"prog": prog, "vbo": None, "n": 0}
    return _WORLD


def _upload_faces(ctx, world, raw):
    verts, cols = [], []
    for pts, color in raw.faces:
        if len(pts) < 3:
            continue
        # Bake the same soft directional light into the static mesh once,
        # rather than paying for it per frame.
        ax, ay, az = (float(pts[1][0]) - float(pts[0][0]),
                      float(pts[1][1]) - float(pts[0][1]),
                      float(pts[1][2]) - float(pts[0][2]))
        bx, by, bz = (float(pts[2][0]) - float(pts[0][0]),
                      float(pts[2][1]) - float(pts[0][1]),
                      float(pts[2][2]) - float(pts[0][2]))
        nx, ny, nz = ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx
        nl = (nx * nx + ny * ny + nz * nz) ** 0.5 or 1.0
        lx, ly, lz = -0.38, -0.42, 0.82
        light = abs((nx * lx + ny * ly + nz * lz) / nl)
        shade = 0.60 + 0.42 * light
        col = tuple(max(0, min(255, int(v * shade))) for v in color[:3])
        for i in range(1, len(pts) - 1):
            for p in (pts[0], pts[i], pts[i + 1]):
                verts.append((float(p[0]), float(p[1]), float(p[2])))
                cols.append(col)
    if not verts:
        world["n"] = 0
        return
    data = np.hstack((np.asarray(verts, np.float32),
                      np.asarray(cols, np.float32))).astype("f4").tobytes()
    if world["vbo"] is None:
        world["vbo"] = ctx.buffer(data)
    else:
        world["vbo"].write(data)
    world["n"] = len(verts)


def _sprite_texture(ctx, image):
    key = (id(image), image.get_size())
    got = _TEXTURES.get(key)
    if got is not None:
        return got
    try:
        raw = pygame.image.tostring(image, "RGBA", True)
        tex = ctx.texture(image.get_size(), 4, raw)
        tex.build_mipmaps()
        tex.filter = (0, 0)  # nearest, keeping the pixel-art look
        _TEXTURES[key] = tex
        if len(_TEXTURES) > 512:
            for k, v in list(_TEXTURES.items())[:128]:
                v.release()
                _TEXTURES.pop(k, None)
        return tex
    except Exception:
        return None


def _sprite_program(ctx):
    global _SPRITE_PROG, _SPRITE_VBO
    if _SPRITE_PROG is not None:
        return _SPRITE_PROG
    _SPRITE_PROG = ctx.program(
        vertex_shader="""
        #version 330
        in vec3 in_pos;
        in vec2 in_uv;
        out vec2 v_uv;
        out float v_fog;
        uniform mat4 mvp;
        uniform vec3 eye;
        void main() {
            gl_Position = mvp * vec4(in_pos, 1.0);
            v_uv = in_uv;
            v_fog = clamp((distance(in_pos, eye) - 1200.0) / 5200.0, 0.0, 0.6);
        }
        """,
        fragment_shader="""
        #version 330
        in vec2 v_uv;
        in float v_fog;
        uniform sampler2D tex;
        out vec4 f_color;
        void main() {
            vec4 c = texture(tex, v_uv);
            if (c.a < 0.02) discard;
            vec3 fog = vec3(0.74, 0.76, 0.73);
            f_color = vec4(mix(c.rgb, fog, v_fog), c.a);
        }
        """)
    _SPRITE_VBO = None
    return _SPRITE_PROG


def _make_sprite_batch(ctx, sprites, fwd, right, up, ex, ey, ez):
    verts, uvs = [], []
    r = np.asarray(right, np.float32)
    u = np.asarray(up, np.float32)
    for (img, x, y, z, wh, ax, ay) in sprites:
        if img is None:
            continue
        tex = _sprite_texture(ctx, img)
        if tex is None:
            continue
        iw, ih = img.get_size()
        if ax is None:
            ax = iw * 0.5
        if ay is None:
            ay = ih
        scale = float(wh) / max(1.0, float(ih))
        left = -float(ax) * scale
        bottom = -float(ay) * scale
        top = float(ih - ay) * scale
        # billboard plane facing the camera
        p0 = np.array((x, y, z), np.float32) + r * left + u * bottom
        p1 = np.array((x, y, z), np.float32) + r * (left + iw * scale) + u * bottom
        p2 = np.array((x, y, z), np.float32) + r * (left + iw * scale) + u * top
        p3 = np.array((x, y, z), np.float32) + r * left + u * top
        for p in (p0, p1, p2, p3):
            verts.append((float(p[0]), float(p[1]), float(p[2])))
        uvs.extend(((0, 1), (1, 1), (1, 0), (0, 0)))
        # one texture per batch is impossible; caller groups by texture
    return verts, uvs


def render(g, sprites=()):
    """Render the static world + billboards and return a pygame surface."""
    ctx = _ctx()
    now = float(getattr(g, "now", 0.0))
    fwd, right, up = _cam(g)
    ex, ey = _eye_xy(g)
    raw = _raw(g, fwd, right, up, ex, ey, now)
    world = _ensure_world(ctx)
    _upload_faces(ctx, world, raw)
    proj = _mat4_proj(math.radians(78.0), _SIZE[0] / float(_SIZE[1]))
    ez = float(mesh3d.EYE_Z)
    view = _mat4_view(ex, ey, ez, fwd, right, up)
    mvp = proj @ view
    ctx.clear(*( (0.30, 0.38, 0.48, 1.0) if getattr(g, "night", False)
                 else (0.63, 0.74, 0.82, 1.0) ))
    ctx.enable(ctx.DEPTH_TEST)
    ctx.disable(ctx.CULL_FACE)
    if world["n"]:
        world["prog"]["mvp"].write(mvp.T.tobytes())
        world["prog"]["eye"].write(np.asarray((ex, ey, ez), "f4").tobytes())
        vao = ctx.vertex_array(
            world["prog"],
            [(world["vbo"], "3f 3f", "in_pos", "in_col")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
    # Billboards are drawn with depth testing against the static world.
    ctx.enable(ctx.BLEND)
    ctx.blend_func = ctx.SRC_ALPHA, ctx.ONE_MINUS_SRC_ALPHA
    ctx.depth_mask = False
    prog = _sprite_program(ctx)
    # group by texture because each batch is one draw call
    groups = {}
    _all_sprites = list(getattr(raw, "sprites", ())) + list(sprites or ())
    for item in _all_sprites:
        if len(item) == 7 and isinstance(item[6], str):
            # _collect gives (image, x, y, wh, ax, ay, label)
            item = (item[0], item[1], item[2], 0.0, item[3], item[4], item[5])
        img = item[0]
        if img is None:
            continue
        groups.setdefault(id(img), []).append(item)
    for items in groups.values():
        img = items[0][0]
        tex = _sprite_texture(ctx, img)
        if tex is None:
            continue
        verts, uvs = _make_sprite_batch(ctx, items, fwd, right, up, ex, ey, ez)
        if not verts:
            continue
        data = np.hstack((np.asarray(verts, np.float32),
                          np.asarray(uvs, np.float32))).astype("f4").tobytes()
        vbo = ctx.buffer(data)
        tex.use(0)
        prog["tex"] = 0
        prog["mvp"].write(mvp.T.tobytes())
        prog["eye"].write(np.asarray((ex, ey, ez), "f4").tobytes())
        vao = ctx.vertex_array(prog, [(vbo, "3f 2f", "in_pos", "in_uv")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
        vbo.release()
    ctx.depth_mask = True
    ctx.disable(ctx.BLEND)
    data = _FBO.read(components=3, alignment=1)
    surf = pygame.image.frombuffer(data, _SIZE, "RGB")
    surf = pygame.transform.flip(surf, False, True)
    try:
        surf = surf.convert()
    except Exception:
        pass
    return surf


def _cam(g):
    yaw = float(getattr(g, "v3d_yaw", 0.0))
    pitch = float(getattr(g, "v3d_pitch", 0.0))
    cp, sp = math.cos(pitch), math.sin(pitch)
    cy, sy = math.cos(yaw), math.sin(yaw)
    fwd = np.array((cy * cp, sy * cp, sp), np.float32)
    right = np.array((-sy, cy, 0.0), np.float32)
    up = np.array((-sp * cy, -sp * sy, cp), np.float32)
    return fwd, right, up


def _eye_xy(g):
    try:
        # use the smoothed eye from view3d when available
        import view3d
        return view3d._eye_xy(g, update=False)
    except Exception:
        return float(g.player.x), float(g.player.y)
