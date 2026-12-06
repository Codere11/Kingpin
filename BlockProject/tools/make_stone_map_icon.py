"""Generate the 16x16 multi-colour stone-clump map icon."""
from PIL import Image
import os

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT=os.path.join(ROOT,"map_icons")
art=[
"................",
"................",
"................",
"......BB........",
"....BBBBBB......",
"...BBBCCBBB.....",
"..BBBBCCBBBB....",
"..DDDBBBBBDDD...",
".DDDDDBBBBDDDD..",
".DDEEDDDDDDEEDD.",
"DDDEEDDDDDDEEDDD",
"DDDDDDDDDDDDDDDD",
"DDDDDDDDDDDDDDDD",
".DDDDDDDDDDDDDD.",
"..DDDDDDDDDDDD..",
"................"]
colors={
 '.':(0,0,0,0),
 'B':(122,138,158,255),
 'C':(244,224,180,255),
 'D':(142,126,108,255),
 'E':(196,192,180,255),
}
im=Image.new("RGBA",(16,16),(0,0,0,0));p=im.load()
for y,row in enumerate(art):
    for x,ch in enumerate(row):p[x,y]=colors[ch]
im.save(os.path.join(OUT,"stoneclump.bmp"))
im.resize((256,256),Image.Resampling.NEAREST).save(os.path.join(OUT,"stoneclump.png"))
print("wrote stoneclump icon")
