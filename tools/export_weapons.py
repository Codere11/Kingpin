"""Export Python's exact weapon icons and first-person viewmodel frames."""
import math, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
os.environ.setdefault('SDL_VIDEODRIVER','dummy')
import pygame
pygame.init(); pygame.display.set_mode((1,1))
import items, mesh3d

class P:
    gun_cd=0.0
    moving=False
class G:
    def __init__(self, aim=0.0, pull=0.0, cd=0.0):
        self.player=P(); self.player.gun_cd=cd
        self._v3_gun_aim=aim; self._v3_bow_charge=pull

W,H=400,225
for item, fid in [('musket',47),('double_shot',48),('rifle',49),('bow',50),('ammo',52),('arrow',51)]:
    s=items.icon(item,48)
    pygame.image.save(s, os.path.join(ROOT,'BlockProject','item_icons',f'{fid}.png'))

# gun frames: aim 0/0.5/1 plus recoil at both ends
for kind, base in [('musket',47),('double_shot',48),('rifle',49)]:
    frames=[]
    for aim,cd in [(0.0,0.0),(0.5,0.0),(1.0,0.0),(1.0,0.22),(0.0,0.22)]:
        surf=pygame.Surface((W,H),pygame.SRCALPHA)
        mesh3d._draw_gun_viewmodel(G(aim=aim,cd=cd),surf,kind)
        frames.append(surf)
    sheet=pygame.Surface((W*len(frames),H),pygame.SRCALPHA)
    for i,f in enumerate(frames): sheet.blit(f,(i*W,0))
    pygame.image.save(sheet, os.path.join(ROOT,'BlockProject',f'weapon_{base}.png'))
# bow frames -- thinner limb sections, keeping the approved silhouette
frames=[]
_orig_bow_cube = mesh3d._bow_cube_faces
def _thin_bow_cube(cx,cy,cz,sx,sy,sz,base):
    return _orig_bow_cube(cx,cy,cz,sx*0.62,sy*0.62,sz*0.62,base)
mesh3d._bow_cube_faces = _thin_bow_cube
for pull in (0.0,0.2,0.4,0.6,0.8,1.0):
    surf=pygame.Surface((W,H),pygame.SRCALPHA)
    mesh3d._draw_bow_viewmodel(G(pull=pull),surf)
    frames.append(surf)
mesh3d._bow_cube_faces = _orig_bow_cube
sheet=pygame.Surface((W*len(frames),H),pygame.SRCALPHA)
for i,f in enumerate(frames):sheet.blit(f,(i*W,0))
pygame.image.save(sheet,os.path.join(ROOT,'BlockProject','weapon_50.png'))
print('wrote weapon icons and viewmodel sheets')
