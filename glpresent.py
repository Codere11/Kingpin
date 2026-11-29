"""SDL/OpenGL presentation for the Pygame software surface.

The game still paints its HUD and 2D views into an ordinary pygame.Surface.
That surface is uploaded as a full-screen texture after the GPU world render,
so the world and HUD share the SDL window's real OpenGL context.
"""
from __future__ import annotations

import pygame

_CTX = None
_PROG = None
_VBO = None
_SCREEN = None
_ORIG_FLIP = None
_FAILED = False
_DRAWABLE = None
_ORIG_GET_POS = None
_PRESERVE = False


def set_preserve(flag):
    global _PRESERVE
    _PRESERVE = bool(flag)


def bind(screen):
    global _SCREEN
    _SCREEN = screen


def refresh_drawable(size=None):
    """Re-read the drawable size after a resize/fullscreen transition."""
    global _DRAWABLE
    try:
        if _CTX:
            vp = _CTX.viewport
            _DRAWABLE = (int(vp[2]), int(vp[3]))
            return
    except Exception:
        pass
    if size is not None:
        _DRAWABLE = (int(size[0]), int(size[1]))


def drawable_size():
    if _DRAWABLE is not None:
        return _DRAWABLE
    return pygame.display.get_window_size()


def scale_event(event):
    try:
        if _SCREEN is None or not hasattr(event, "pos") or event.pos is None:
            return
        dw, dh = drawable_size()
        sw, sh = _SCREEN.get_size()
        if dw and dh and (dw, dh) != (sw, sh):
            event.pos = (int(event.pos[0] * sw / dw),
                         int(event.pos[1] * sh / dh))
    except Exception:
        pass


def mouse_pos():
    try:
        x, y = _ORIG_GET_POS()
        dw, dh = drawable_size()
        sw, sh = _SCREEN.get_size()
        if dw and dh and (dw, dh) != (sw, sh):
            return (int(x * sw / dw), int(y * sh / dh))
        return (x, y)
    except Exception:
        return _ORIG_GET_POS()


def _init():
    global _CTX, _PROG, _VBO
    if _CTX is not None:
        return True
    try:
        import moderngl
        _CTX = moderngl.create_context(require=330)
        global _DRAWABLE
        try:
            _vp = _CTX.viewport
            _DRAWABLE = (int(_vp[2]), int(_vp[3]))
            try:
                import plog
                plog.log("GLPRESENT", "viewport", tuple(_vp),
                         "surface", _SCREEN.get_size() if _SCREEN else None,
                         "window", pygame.display.get_window_size())
            except Exception:
                pass
        except Exception:
            _DRAWABLE = None
        _PROG = _CTX.program(
            vertex_shader="""
            #version 330
            in vec2 in_pos;
            in vec2 in_uv;
            out vec2 v_uv;
            void main() { v_uv = in_uv; gl_Position = vec4(in_pos, 0.0, 1.0); }
            """,
            fragment_shader="""
            #version 330
            in vec2 v_uv;
            uniform sampler2D tex;
            out vec4 f_color;
            void main() { f_color = texture(tex, v_uv); }
            """)
        import numpy as np
        # Each row is one vertex: x, y, u, v.  A single oversized triangle
        # covers the whole viewport.  Interleaving the old position and UV
        # tuples with zip() produced invalid (x, y) pairs and left the
        # physical window black.
        _VBO = _CTX.buffer(np.asarray((
            -1.0, -1.0, 0.0, 0.0,
             3.0, -1.0, 2.0, 0.0,
            -1.0,  3.0, 0.0, 2.0,
        ), dtype='f4').tobytes())
        return True
    except Exception:
        _CTX = False
        return False


def ensure_context():
    global _CTX
    if _CTX is None and not _init():
        raise RuntimeError("Could not create the SDL OpenGL context")
    return _CTX


def flip():
    global _FAILED, _SCREEN, _ORIG_FLIP
    if _SCREEN is None:
        if _ORIG_FLIP is not None:
            _ORIG_FLIP()
        return
    if _FAILED or not _init():
        if _ORIG_FLIP is not None:
            _ORIG_FLIP()
        return
    try:
        ctx = _CTX
        # The GPU world renderer leaves its offscreen FBO bound.  The
        # presenter must explicitly return to the SDL window's default
        # framebuffer or it draws the HUD texture into the hidden FBO.
        try:
            ctx.screen.use()
        except Exception:
            try:
                ctx.fbo = ctx.screen
            except Exception:
                pass
        if _DRAWABLE is not None:
            ctx.viewport = (0, 0, _DRAWABLE[0], _DRAWABLE[1])
        else:
            ctx.viewport = (0, 0, pygame.display.get_window_size()[0],
                            pygame.display.get_window_size()[1])
        raw = pygame.image.tostring(_SCREEN, "RGBA", True)
        tex = ctx.texture(_SCREEN.get_size(), 4, raw)
        tex.filter = (0, 0)
        if not _PRESERVE:
            ctx.clear(0.0, 0.0, 0.0, 1.0)
            try:
                ctx.disable(ctx.BLEND)
            except Exception:
                pass
        else:
            try:
                ctx.enable(ctx.BLEND)
                ctx.blend_func = ctx.SRC_ALPHA, ctx.ONE_MINUS_SRC_ALPHA
            except Exception:
                pass
        tex.use(0)
        _PROG["tex"] = 0
        vao = ctx.vertex_array(_PROG, [(_VBO, "2f 2f", "in_pos", "in_uv")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
        tex.release()
        try:
            ctx.disable(ctx.BLEND)
        except Exception:
            pass
        if _ORIG_FLIP is not None:
            _ORIG_FLIP()
    except Exception as _e:
        _FAILED = True
        try:
            import plog
            plog.log("GLPRESENT-ERR", repr(_e)[:180])
        except Exception:
            pass
        if _ORIG_FLIP is not None:
            _ORIG_FLIP()


def install(screen) -> None:
    global _ORIG_FLIP, _ORIG_GET_POS, _PRESERVE
    bind(screen)
    _PRESERVE = False
    if _ORIG_FLIP is None:
        _ORIG_FLIP = pygame.display.flip
        pygame.display.flip = flip
    if _ORIG_GET_POS is None:
        _ORIG_GET_POS = pygame.mouse.get_pos
        pygame.mouse.get_pos = mouse_pos
