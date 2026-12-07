"""Generate the 16x16 clay-clump map icon."""
from PIL import Image
import os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT=os.path.join(ROOT,"map_icons")
art=[
"................","................","................","................",
"......WWW.......","....WWWWWWW.....","...WWRRRWWWW....","..WWRRRRRWWBB...",
"..RRRRRRRRBBBB..",".RRRRRRRRBBBBBB.",".RRRRRRRBBBBBBB.","..RRRRRRBBBBBB..",
"...RRRRRBBBBB...","....RRRRBBBB....","................","................"]
cols={'.':(0,0,0,0),'W':(226,206,168,255),'R':(190,92,54,255),'B':(112,132,158,255)}
assert len(art)==16 and all(len(r)==16 for r in art)
im=Image.new('RGBA',(16,16),(0,0,0,0));p=im.load()
for y,row in enumerate(art):
    for x,ch in enumerate(row):p[x,y]=cols[ch]
im.save(os.path.join(OUT,"clayclump.bmp"))
im.resize((256,256),Image.Resampling.NEAREST).save(os.path.join(OUT,"clayclump.png"))
print("wrote clayclump icon")
