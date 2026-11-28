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


def bind(screen):
    global _SCREEN
    _SCREEN = screen


def _init():
    global _CTX, _PROG, _VBO
    if _CTX is not None:
        return True
    try:
        import moderngl
        _CTX = moderngl.create_context(require=330)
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
            -1.0, -1.0, 0.0, 1.0,
             3.0, -1.0, 2.0, 1.0,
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
        ctx.viewport = (0, 0, pygame.display.get_window_size()[0],
                        pygame.display.get_window_size()[1])
        raw = pygame.image.tostring(_SCREEN, "RGBA", True)
        tex = ctx.texture(_SCREEN.get_size(), 4, raw)
        tex.filter = (0, 0)
        ctx.clear(0.0, 0.0, 0.0, 1.0)
        tex.use(0)
        _PROG["tex"] = 0
        vao = ctx.vertex_array(_PROG, [(_VBO, "2f 2f", "in_pos", "in_uv")])
        vao.render(mode=ctx.TRIANGLES)
        vao.release()
        tex.release()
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
    global _ORIG_FLIP
    bind(screen)
    if _ORIG_FLIP is None:
        _ORIG_FLIP = pygame.display.flip
        pygame.display.flip = flip
