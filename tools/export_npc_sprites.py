"""Bake the exact Python NPC drawing into 8-facing, extruded-sprite frames.

This calls village.NPC.draw directly, so the sprites are not a redraw or an
approximation of the Python game: they are the same pixels it draws, with the
same body, face, hair and clothing palette.  Four clothing variants match the
four colours village.NPC chooses from.
"""
import math, os, sys
ROOT0 = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT0)
os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
import pygame
pygame.init()
pygame.display.set_mode((1, 1))
import village

ROOT = ROOT0
OUT = os.path.join(ROOT, "BlockProject")
FRAME = 32
DIRS = 8
VARIANTS = [(150, 110, 70), (118, 92, 150), (92, 132, 112), (176, 142, 92)]
sheet = pygame.Surface((FRAME * DIRS * len(VARIANTS), FRAME * 4), pygame.SRCALPHA)
black = pygame.Surface(sheet.get_size(), pygame.SRCALPHA)
for v, clothing in enumerate(VARIANTS):
    for d in range(DIRS):
        a = d * (2.0 * math.pi / DIRS)
        n = village.NPC(0, 0, 0x4E504300 + v * 101 + d, name="")
        n.x, n.y = 32, 36
        n.facing = (math.cos(a), math.sin(a))
        n.clothing = clothing
        # Row 0: ordinary.  Row 1: the exact hurt face Python uses after a
        # blow.  hurt_flash is what face.mood_of() checks, so this is not a
        # hand-drawn approximation of the expression.
        for row, (hurt, asleep, warrior) in enumerate(((0.0, False, False),
                                                        (__import__("face").HURT_SECONDS, False, False),
                                                        (0.0, True, False),
                                                        (0.0, False, True))):
            n.hurt_flash = hurt
            n.asleep = asleep
            n.hide_armor = warrior
            canvas = pygame.Surface((64, 64), pygame.SRCALPHA)
            n.draw(canvas, 0, 0)
            # The Python figure occupies roughly x=15..44, y=19..47 when
            # centred at (32,36).  Crop a fixed 32x32 frame around it.
            frame = canvas.subsurface(pygame.Rect(12, 16, FRAME, FRAME)).copy()
            x = (v * DIRS + d) * FRAME
            y = row * FRAME
            sheet.blit(frame, (x, y))
            for yy in range(FRAME):
                for xx in range(FRAME):
                    r, g, b, alpha = frame.get_at((xx, yy))
                    if alpha > 0:
                        black.set_at((x + xx, y + yy), (8, 8, 10, 255))
# Save both with alpha.  Convert to BMP because SDL_LoadBMP is the game's
# dependency-free loader.
sheet_png = os.path.join(OUT, "npc_sheet.png")
black_png = os.path.join(OUT, "npc_silhouette.png")
pygame.image.save(sheet, sheet_png)
pygame.image.save(black, black_png)
print("sheet", sheet.get_size(), "black", black.get_size())
