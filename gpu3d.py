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
_SIZE = (560, 316)
_WORLD = None
_RAW = None
_RAW_KEY = None
_TEXTURES = {}
_SPRITE_PROG = None
_SPRITE_VBO = None
_ATLAS = None
_CHUNKS = {}
_PENDING = []
_PENDING_RAW = None
_FORCE_FULL = False
_SKY_PROG = None
_ATLAS_N = 4
_ATLAS_TILE = 32


def _ctx():
    global _CTX, _FBO
    if _CTX is not None:
        return _CTX
    # Use the same context as the SDL/OpenGL presenter.  A second context
    # leaves the presenter drawing into a non-current context.
    import glpresent
    ctx = glpresent.ensure_context()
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
    # OpenGL cameras look down -Z.  Putting +forward in row 2 made the
    # rendered world face the opposite way and inverted perceived mouse/WASD
    # movement.
    m[2, :3], m[2, 3] = -f, float(np.dot(f, eye))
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


def invalidate(g=None):
    """Drop static GPU meshes after a world/build edit."""
    global _RAW, _RAW_KEY, _PENDING, _PENDING_RAW, _FORCE_FULL
    _RAW = None
    _RAW_KEY = None
    # The pending raw key must also be cleared.  It used to survive an
    # invalidation, so the next build saw the same key, skipped queueing all
    # chunks, and left the world empty (usually grey).
    _PENDING = []
    _PENDING_RAW = None
    _FORCE_FULL = True
    for _key, _item in list(_CHUNKS.items()):
        try:
            _item[0].release()
        except Exception:
            pass
    _CHUNKS.clear()


def _raw(g, fwd, right, up, ex, ey, now):
    global _RAW, _RAW_KEY
    # Static world geometry only needs rebuilding when the local region or a
    # ticked world state changes.  Actor billboards are supplied separately.
    # Yaw affects which trees/houses/props survive build-time culling.
    # Ground itself is no longer yaw-culled, but the rest of the scene is.
    yaw_bucket = int(math.atan2(fwd[1], fwd[0]) / (math.pi / 6.0))
    key = (int(ex // 192), int(ey // 192), yaw_bucket,
           int(getattr(g, "_BUILD_VER", [0])[0])
           if isinstance(getattr(g, "_BUILD_VER", None), list) else 0)
    if _RAW is not None and key == _RAW_KEY:
        return _RAW
    raw = mesh3d.RawScene(fwd, right, up, ex, ey,
                          bool(getattr(g, "night", False)))
    try:
        mesh3d.build_scene(g, fwd, right, up, ex, ey, scene=raw)
    except Exception as exc:
        # Never replace a valid world with an empty/grey one.  Let draw()
        # fall back to the software renderer if scene building fails.
        try:
            import plog
            plog.log("GPU3D-SCENE", repr(exc)[:200])
        except Exception:
            pass
        raise
    raw._key = key
    _RAW, _RAW_KEY = raw, key
    return raw


def _atlas_texture(ctx):
    """Small pixel-material atlas: terrain, wood, stone, roof, cloth, metal."""
    global _ATLAS
    if _ATLAS is not None:
        return _ATLAS
    import random as _random
    n, size = _ATLAS_N, _ATLAS_TILE
    surf = pygame.Surface((n * size, n * size), pygame.SRCALPHA)
    rng = _random.Random(7719)

    def tile(index, base, accent, mode):
        x0, y0 = (index % n) * size, (index // n) * size
        surf.fill(base + (255,), (x0, y0, size, size))
        for yy in range(size):
            for xx in range(size):
                if mode == "grass":
                    if rng.random() < 0.18:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))
                elif mode == "wood":
                    if yy % 7 == 0:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))
                elif mode == "stone":
                    if rng.random() < 0.10:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))
                elif mode == "roof":
                    if yy % 6 == 0 or (xx + (yy // 6) * 4) % 10 == 0:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))
                elif mode == "cloth":
                    if (xx + yy) % 8 == 0:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))
                elif mode == "metal":
                    if xx % 8 == 0:
                        surf.set_at((x0 + xx, y0 + yy), accent + (255,))

    tile(0, (84, 132, 64), (66, 112, 52), "grass")
    tile(1, (118, 82, 48), (92, 58, 32), "wood")
    tile(2, (123, 118, 106), (94, 90, 82), "stone")
    tile(3, (146, 72, 54), (112, 48, 38), "roof")
    tile(4, (196, 176, 142), (166, 144, 112), "cloth")
    tile(5, (130, 136, 146), (98, 102, 112), "metal")
    tile(6, (106, 72, 44), (82, 54, 30), "wood")
    tile(7, (168, 146, 94), (142, 120, 72), "cloth")
    try:
        data = pygame.image.tostring(surf, "RGBA", True)
        tex = ctx.texture((n * size, n * size), 4, data)
        tex.filter = (0, 0)
        tex.build_mipmaps()
        _ATLAS = tex
    except Exception:
        _ATLAS = False
    return _ATLAS


def _colour_tile(color):
    r, g, b = color[:3]
    if g > r * 1.15 and g > b * 1.15:
        return 0                     # grass / foliage
    if b > r * 1.12 and b > g * 0.95:
        return 5                     # metal / blue-grey
    if r > g * 1.35 and r > b * 1.25:
        return 3                     # roof / warm red
    if abs(r - g) < 28 and abs(g - b) < 28:
        return 2                     # stone / grey
    if r > 160 and g > 135:
        return 4                     # wall / cloth
    return 1                         # wood / soil / hide


def _ensure_world(ctx):
    global _WORLD
    if _WORLD is not None:
        return _WORLD
    prog = ctx.program(
        vertex_shader="""
        #version 330
        in vec3 in_pos;
        in vec3 in_col;
        in vec2 in_uv;
        uniform mat4 mvp;
        uniform vec3 eye;
        out vec3 v_col;
        out vec2 v_uv;
        out float v_fog;
        out float v_ao;
        void main() {
            gl_Position = mvp * vec4(in_pos, 1.0);
            v_col = in_col;
            v_uv = in_uv;
            float d = distance(in_pos, eye);
            v_fog = clamp((d - 1200.0) / 5200.0, 0.0, 0.66);
            // Cheap contact darkening: low faces sit in the world's shadow.
            v_ao = clamp(0.78 + in_pos.z * 0.0045, 0.72, 1.0);
        }
        """,
        fragment_shader="""
        #version 330
        in vec3 v_col;
        in vec2 v_uv;
        in float v_fog;
        in float v_ao;
        uniform sampler2D atlas;
        out vec4 f_color;
        void main() {
            vec3 mat = texture(atlas, v_uv).rgb;
            vec3 lit = (v_col / 255.0) * (0.55 + 0.55 * mat) * v_ao;
            vec3 fog = vec3(0.74, 0.76, 0.73);
            f_color = vec4(mix(lit, fog, v_fog), 1.0);
        }
        """)
    _WORLD = {"prog": prog, "vbo": None, "n": 0}
    return _WORLD


def _face_data(faces):
    verts, cols, uvs = [], [], []
    for pts, color in faces:
        if len(pts) < 3:
            continue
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
        tile_i = _colour_tile(col)
        tx = (tile_i % _ATLAS_N) / float(_ATLAS_N)
        ty = (tile_i // _ATLAS_N) / float(_ATLAS_N)
        uv = ((tx, ty), (tx + 1.0 / _ATLAS_N, ty),
              (tx, ty + 1.0 / _ATLAS_N))
        for i in range(1, len(pts) - 1):
            for p, q in zip((pts[0], pts[i], pts[i + 1]), uv):
                verts.append((float(p[0]), float(p[1]), float(p[2])))
                cols.append(col)
                uvs.append(q)
    if not verts:
        return None, 0
    return (np.hstack((np.asarray(verts, np.float32),
                       np.asarray(cols, np.float32),
                       np.asarray(uvs, np.float32))).astype("f4").tobytes(),
            len(verts))


def _upload_chunks(ctx, raw, version, ex, ey):
    """Queue all chunks, but upload only a small nearest batch per frame."""
    global _PENDING, _PENDING_RAW, _FORCE_FULL
    rkey = getattr(raw, "_key", (version,))
    if rkey != _PENDING_RAW:
        groups = {}
        for pts, color in raw.faces:
            if not pts:
                continue
            cx = int(float(pts[0][0]) // 256.0)
            cy = int(float(pts[0][1]) // 256.0)
            groups.setdefault((cx, cy), []).append((pts, color))
        pending = []
        for (cx, cy), faces in groups.items():
            key = (cx, cy, int(version))
            if key in _CHUNKS:
                continue
            wx, wy = cx * 256.0 + 128.0, cy * 256.0 + 128.0
            d = (wx - ex) ** 2 + (wy - ey) ** 2
            pending.append((d, key, faces))
        pending.sort(key=lambda z: z[0])
        _PENDING = pending
        _PENDING_RAW = rkey
    # After a tree/world edit, upload the whole rebuilt set now.  Streaming
    # only the nearest six chunks made the rest of the world vanish for a
    # few frames -- exactly the disappearing-world bug.
    budget = len(_PENDING) if _FORCE_FULL else 6
    _FORCE_FULL = False
    while _PENDING and budget > 0:
        _d, key, faces = _PENDING.pop(0)
        if key in _CHUNKS:
            continue
        data, n = _face_data(faces)
        if data is not None:
            _CHUNKS[key] = (ctx.buffer(data), n, key[0], key[1])
        budget -= 1
    if len(_CHUNKS) > 2048:
        for key, item in list(_CHUNKS.items())[:1024]:
            item[0].release()
            _CHUNKS.pop(key, None)




def _draw_ground_backstop(ctx, prog, ex, ey):
    """Always-present ground beneath the chunked terrain.

    If a chunk is being rebuilt, uploaded, or culled for one frame, this
    prevents the whole floor from becoming sky.  Real terrain draws on top.
    """
    s = 7000.0
    z = 0.50
    verts = ((ex - s, ey - s, z), (ex + s, ey - s, z),
             (ex + s, ey + s, z), (ex - s, ey + s, z))
    col = (74, 118, 60)
    tx, ty = 0.0, 0.0
    uv = ((tx, ty), (tx + 1.0 / _ATLAS_N, ty),
          (tx + 1.0 / _ATLAS_N, ty + 1.0 / _ATLAS_N),
          (tx, ty + 1.0 / _ATLAS_N))
    order = (0, 1, 2, 0, 2, 3)
    rows = []
    for i in order:
        rows.extend(verts[i])
        rows.extend(col)
        rows.extend(uv[i])
    vbo = ctx.buffer(np.asarray(rows, "f4").tobytes())
    vao = ctx.vertex_array(prog, [(vbo, "3f 3f 2f",
                                   "in_pos", "in_col", "in_uv")])
    vao.render(mode=ctx.TRIANGLES)
    vao.release()
    vbo.release()

def _draw_sky(ctx, night):
    """A full-screen vertical sky gradient behind the world."""
    global _SKY_PROG
    if _SKY_PROG is None:
        _SKY_PROG = ctx.program(
            vertex_shader="""
            #version 330
            in vec2 in_pos;
            out vec2 v_p;
            void main() { v_p = in_pos; gl_Position = vec4(in_pos, 0.0, 1.0); }
            """,
            fragment_shader="""
            #version 330
            in vec2 v_p;
            uniform vec3 top;
            uniform vec3 bottom;
            out vec4 f_color;
            void main() {
                float t = clamp(v_p.y * 0.5 + 0.5, 0.0, 1.0);
                f_color = vec4(mix(bottom, top, t), 1.0);
            }
            """)
        vbo = ctx.buffer(np.asarray((-1, -1, 3, -1, -1, 3), "f4").tobytes())
        _SKY_PROG._vbo = vbo
    prog = _SKY_PROG
    vbo = prog._vbo
    prog["top"].value = (0.28, 0.43, 0.65) if night else (0.35, 0.61, 0.86)
    prog["bottom"].value = (0.06, 0.08, 0.14) if night else (0.66, 0.78, 0.84)
    vao = ctx.vertex_array(prog, [(vbo, "2f", "in_pos")])
    ctx.disable(ctx.DEPTH_TEST)
    vao.render(mode=ctx.TRIANGLES)
    vao.release()
    ctx.enable(ctx.DEPTH_TEST)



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
        # p0/p1 are the bottom edge and p2/p3 the top edge.  The texture was
        # uploaded flipped for OpenGL, so bottom must sample v=0, not v=1.
        uvs.extend(((0, 0), (1, 0), (1, 1), (0, 1)))
        # one texture per batch is impossible; caller groups by texture
    return verts, uvs


def render(g, sprites=()):
    """Render the static world + billboards and return a pygame surface."""
    ctx = _ctx()
    # Render into the offscreen framebuffer.  Without this the draw calls went
    # to the standalone context's default framebuffer and _FBO.read() returned
    # a black image.
    _FBO.use()
    ctx.viewport = (0, 0, _SIZE[0], _SIZE[1])
    now = float(getattr(g, "now", 0.0))
    fwd, right, up = _cam(g)
    ex, ey = _eye_xy(g)
    raw = _raw(g, fwd, right, up, ex, ey, now)
    world = _ensure_world(ctx)
    proj = _mat4_proj(math.radians(78.0), _SIZE[0] / float(_SIZE[1]))
    ez = float(mesh3d.EYE_Z)
    view = _mat4_view(ex, ey, ez, fwd, right, up)
    mvp = proj @ view
    ctx.clear(*( (0.18, 0.20, 0.28, 1.0) if getattr(g, "night", False)
                 else (0.58, 0.72, 0.80, 1.0) ))
    _draw_sky(ctx, bool(getattr(g, "night", False)))
    ctx.enable(ctx.DEPTH_TEST)
    ctx.disable(ctx.CULL_FACE)
    _upload_chunks(ctx, raw, raw._key[2], ex, ey)
    prog = world["prog"]
    prog["mvp"].write(mvp.T.tobytes())
    prog["eye"].write(np.asarray((ex, ey, ez), "f4").tobytes())
    atlas = _atlas_texture(ctx)
    if atlas:
        atlas.use(0)
        prog["atlas"] = 0
    _draw_ground_backstop(ctx, prog, ex, ey)
    eye = np.asarray((ex, ey), np.float32)
    f2 = np.asarray((fwd[0], fwd[1]), np.float32)
    for _key, (vbo, n, ccx, ccy) in list(_CHUNKS.items()):
        wx, wy = ccx * 256.0 + 128.0, ccy * 256.0 + 128.0
        dx, dy = wx - ex, wy - ey
        dist = math.hypot(dx, dy)
        if dist > 3600.0:
            continue
        # cheap frustum: a chunk farther sideways than forward is off-screen
        if float(dx * f2[0] + dy * f2[1]) < -220.0:
            continue
        if abs(dx * -f2[1] + dy * f2[0]) > 1800.0:
            continue
        vao = ctx.vertex_array(
            prog, [(vbo, "3f 3f 2f", "in_pos", "in_col", "in_uv")])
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
            item = (item[0], item[1], item[2], 1.2, item[3], item[4], item[5])
        elif len(item) == 6:
            item = (item[0], item[1], item[2], 1.2, item[3], item[4], item[5])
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
    # A black readback means the framebuffer/driver path is broken.  Fail the
    # frame so the caller can fall back to the software renderer instead of
    # leaving the player on a black screen.
    if not any(v > 8 for v in data[::97]):
        raise RuntimeError("GPU framebuffer returned a black frame")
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


# ---------------------------------------------------------------------------
# Exact GPU port of the software scene rasterizer
# ---------------------------------------------------------------------------
# The old GPU path rebuilt its own world, camera, lighting and caches.  That is
# why it could disagree with the CPU view.  This path consumes the exact same
# mesh3d.Scene that the software renderer draws: the same projected polygons,
# the same actor sprites, the same ground image, in the same order.  Only the
# pixel rasterization is moved to OpenGL.

_EXACT_PROG = None
_EXACT_SPRITE_PROG = None
_EXACT_FBO = None
_EXACT_SIZE = (mesh3d.IW, mesh3d.IH)


def _exact_programs(ctx):
    global _EXACT_PROG, _EXACT_SPRITE_PROG
    if _EXACT_PROG is None:
        _EXACT_PROG = ctx.program(
            vertex_shader="""
            #version 330
            in vec2 in_pos;
            in vec4 in_col;
            out vec4 v_col;
            void main() {
                v_col = in_col;
                gl_Position = vec4(in_pos, 0.0, 1.0);
            }
            """,
            fragment_shader="""
            #version 330
            in vec4 v_col;
            out vec4 f_color;
            void main() { f_color = v_col; }
            """)
    if _EXACT_SPRITE_PROG is None:
        _EXACT_SPRITE_PROG = ctx.program(
            vertex_shader="""
            #version 330
            in vec2 in_pos;
            in vec2 in_uv;
            out vec2 v_uv;
            void main() {
                v_uv = in_uv;
                gl_Position = vec4(in_pos, 0.0, 1.0);
            }
            """,
            fragment_shader="""
            #version 330
            in vec2 v_uv;
            uniform sampler2D tex;
            out vec4 f_color;
            void main() {
                vec4 c = texture(tex, v_uv);
                if (c.a < 0.02) discard;
                f_color = c;
            }
            """)
    return _EXACT_PROG, _EXACT_SPRITE_PROG


def _px_ndc(x, y):
    return (float(x) / float(mesh3d.IW) * 2.0 - 1.0,
            1.0 - float(y) / float(mesh3d.IH) * 2.0)


def _exact_ground(ctx, ground, prog):
    """Upload the software ground frame and cover the exact framebuffer."""
    if ground is None:
        return
    try:
        raw = pygame.image.tostring(ground, "RGBA", True)
        tex = ctx.texture(ground.get_size(), 4, raw)
        tex.filter = (0, 0)
        # Screen-space quad.  Bottom has v=0 because the upload is flipped.
        verts = ((-1.0, -1.0, 0.0, 0.0), (1.0, -1.0, 1.0, 0.0),
                 (1.0, 1.0, 1.0, 1.0), (-1.0, -1.0, 0.0, 0.0),
                 (1.0, 1.0, 1.0, 1.0), (-1.0, 1.0, 0.0, 1.0))
        data = np.asarray(verts, "f4").tobytes()
        vbo = ctx.buffer(data)
        tex.use(0)
        prog["tex"] = 0
        vao = ctx.vertex_array(prog, [(vbo, "2f 2f", "in_pos", "in_uv")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
        vbo.release()
        tex.release()
    except Exception:
        pass


def _exact_faces(ctx, ops, prog):
    """Batch a run of already-projected face polygons as GPU triangles."""
    rows = []
    outline_rows = []
    for op in ops:
        try:
            if op[1] == "face":
                pts, color, outline = op[2], op[3], op[4]
            else:
                pts, color, outline = op[3], op[4], op[5]
            if len(pts) < 3:
                continue
            col = (float(color[0]) / 255.0, float(color[1]) / 255.0,
                   float(color[2]) / 255.0, 1.0)
            p0 = _px_ndc(pts[0][0], pts[0][1])
            for i in range(1, len(pts) - 1):
                p1 = _px_ndc(pts[i][0], pts[i][1])
                p2 = _px_ndc(pts[i + 1][0], pts[i + 1][1])
                for p in (p0, p1, p2):
                    rows.extend((p[0], p[1], col[0], col[1], col[2], col[3]))
            if outline is not None:
                oc = (float(outline[0]) / 255.0, float(outline[1]) / 255.0,
                      float(outline[2]) / 255.0, 1.0)
                for i in range(len(pts)):
                    a = _px_ndc(pts[i][0], pts[i][1])
                    b = _px_ndc(pts[(i + 1) % len(pts)][0],
                                pts[(i + 1) % len(pts)][1])
                    outline_rows.extend((a[0], a[1], oc[0], oc[1], oc[2], oc[3],
                                         b[0], b[1], oc[0], oc[1], oc[2], oc[3]))
        except Exception:
            continue
    if rows:
        vbo = ctx.buffer(np.asarray(rows, "f4").tobytes())
        vao = ctx.vertex_array(prog, [(vbo, "2f 4f", "in_pos", "in_col")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
        vbo.release()
    if outline_rows:
        vbo = ctx.buffer(np.asarray(outline_rows, "f4").tobytes())
        vao = ctx.vertex_array(prog, [(vbo, "2f 4f", "in_pos", "in_col")])
        try:
            ctx.line_width = 1.0
        except Exception:
            pass
        vao.render(mode=ctx.LINES)
        vao.release()
        vbo.release()


def _exact_sprite(ctx, image, x0, y0, dw, dh, prog):
    tex = _sprite_texture(ctx, image)
    if tex is None:
        return
    x1, y1 = x0 + dw, y0 + dh
    a = _px_ndc(x0, y0)
    b = _px_ndc(x1, y0)
    c = _px_ndc(x1, y1)
    d = _px_ndc(x0, y1)
    # The texture upload is flipped for OpenGL.  Screen-top must sample v=1
    # and screen-bottom v=0, otherwise every actor is rendered upside down.
    rows = ((a[0], a[1], 0.0, 1.0), (b[0], b[1], 1.0, 1.0),
            (c[0], c[1], 1.0, 0.0), (a[0], a[1], 0.0, 1.0),
            (c[0], c[1], 1.0, 0.0), (d[0], d[1], 0.0, 0.0))
    vbo = ctx.buffer(np.asarray(rows, "f4").tobytes())
    tex.use(0)
    prog["tex"] = 0
    vao = ctx.vertex_array(prog, [(vbo, "2f 2f", "in_pos", "in_uv")])
    vao.render(mode=ctx.TRIANGLES)
    vao.release()
    vbo.release()


def render_exact(g, ground, scene):
    """Rasterize the exact CPU scene (polygons + sprites) with OpenGL."""
    global _EXACT_FBO
    ctx = _ctx()
    if _EXACT_FBO is None:
        _EXACT_FBO = ctx.simple_framebuffer(_EXACT_SIZE, components=3)
    _EXACT_FBO.use()
    ctx.viewport = (0, 0, _EXACT_SIZE[0], _EXACT_SIZE[1])
    ctx.clear(0.0, 0.0, 0.0, 1.0)
    face_prog, sprite_prog = _exact_programs(ctx)
    ctx.disable(ctx.DEPTH_TEST)
    ctx.disable(ctx.CULL_FACE)
    ctx.disable(ctx.BLEND)
    _exact_ground(ctx, ground, sprite_prog)
    scene.ground_ops.sort(key=lambda op: (op[0], -op[1]))
    _exact_faces(ctx, scene.ground_ops, face_prog)
    scene.ops.sort(key=lambda op: op[0], reverse=True)
    ctx.enable(ctx.BLEND)
    ctx.blend_func = ctx.SRC_ALPHA, ctx.ONE_MINUS_SRC_ALPHA
    run = []
    for op in scene.ops:
        if op[1] == "face":
            run.append(op)
        else:
            if run:
                _exact_faces(ctx, run, face_prog)
                run = []
            try:
                # Windows are already final screen-space rectangles.
                _exact_sprite(ctx, op[2], op[3], op[4], op[5], op[6],
                              sprite_prog)
            except Exception:
                pass
    if run:
        _exact_faces(ctx, run, face_prog)
    ctx.disable(ctx.BLEND)
    data = _EXACT_FBO.read(components=3, alignment=1)
    surf = pygame.image.frombuffer(data, _EXACT_SIZE, "RGB")
    surf = pygame.transform.flip(surf, False, True)
    try:
        surf = surf.convert()
    except Exception:
        pass
    return surf
