"""Generate clear palm-face reference images from the calibrated dimensions."""
import math, pygame
pygame.init()
W,H=1600,1100
BG=(24,26,32); FG=(236,232,220); DIM=(154,150,138)
PW,PL,PD=78.0,75.833,134.0
# local axes: X=width, Y=length, Z=depth. Faces in the order used by the app.
FACES=[
 ("FACE 0", "-Z  /  FRONT", (231,72,72), "width x length", PW,PL),
 ("FACE 1", "+Z  /  BACK",  (72,105,231), "width x length", PW,PL),
 ("FACE 2", "-X  /  LEFT",  (62,196,98),  "depth x length", PD,PL),
 ("FACE 3", "+X  /  RIGHT", (231,205,62), "depth x length", PD,PL),
 ("FACE 4", "-Y  /  FAR END",(207,72,215),"width x depth", PW,PD),
 ("FACE 5", "+Y  /  NEAR END",(62,205,220),"width x depth", PW,PD),
]
font=pygame.font.SysFont("dejavusans",24,bold=True)
small=pygame.font.SysFont("dejavusans",17)
tiny=pygame.font.SysFont("dejavusans",15)
def text(s,f,c,x,y):
    im=f.render(s,True,c); screen.blit(im,(x,y)); return im.get_width(),im.get_height()
# Isometric projection: X right, Y up-ish, Z depth.
def iso(p):
    x,y,z=p
    return (int(760 + x*1.45 + z*1.15), int(330 - y*1.05 + z*0.58))
def cube(highlight=None, ox=0, oy=0):
    # 8 corners: x +/-PW/2, y 0..PL, z +/-PD/2
    hw,hd=PW/2,PD/2
    p=[(-hw,0,-hd),(hw,0,-hd),(hw,0,hd),(-hw,0,hd),
       (-hw,PL,-hd),(hw,PL,-hd),(hw,PL,hd),(-hw,PL,hd)]
    P=[iso(v) for v in p]
    faces=[(0,1,3,2),(4,5,7,6),(0,1,5,4),(2,3,7,6),(0,2,6,4),(1,3,7,5)]
    for i,q in enumerate(faces):
        col=FACES[i][2] if i==highlight else tuple(int(c*0.48) for c in FACES[i][2])
        pts=[(P[j][0]+ox,P[j][1]+oy) for j in q]
        pygame.draw.polygon(screen,col,pts)
        pygame.draw.polygon(screen,(18,18,22),pts,2)
    # axes
    O=iso((-hw-30,0,-hd-30)); X=iso((hw+40,0,-hd-30)); Y=iso((-hw-30,PL+40,-hd-30)); Z=iso((-hw-30,0,hd+40))
    for end,lab,col in ((X,"X  width",(240,120,100)),(Y,"Y  length",(120,230,120)),(Z,"Z  depth",(120,160,240))):
        pygame.draw.line(screen,col,(O[0]+ox,O[1]+oy),(end[0]+ox,end[1]+oy),3)
        text(lab,tiny,col,end[0]+ox+4,end[1]+oy-8)
    # player/camera direction arrow from front/bottom toward palm
    text("PLAYER / CAMERA LOOKS FROM -Z TOWARD +Z",tiny,DIM,ox+410,oy+480)

def face_card(face, x,y,w,h):
    title,sub,col,desc,a,b=face
    pygame.draw.rect(screen,(35,37,44),(x,y,w,h),border_radius=8)
    pygame.draw.rect(screen,col,(x,y,w,h),3,border_radius=8)
    text(title,font,col,x+14,y+12)
    text(sub,small,FG,x+14,y+44)
    text(desc,small,DIM,x+14,y+70)
    text(f"{a:.1f} x {b:.1f}",small,FG,x+14,y+96)

# Overview
screen=pygame.Surface((W,H)); screen.fill(BG)
text("SETTLEWEST PALM — SIX LOCAL SURFACES",pygame.font.SysFont("dejavusans",30,bold=True),FG,32,22)
text("Calibrated palm: width 78, length 75.833, depth 134",small,DIM,34,62)
text("Axes: +X right / +Y along arm toward wrist / +Z depth",small,DIM,34,86)
cube(None, -140, 0)
text("ALL SIX FACES",font,FG,930,110)
for i,f in enumerate(FACES):
    face_card(f, 930+(i%2)*320, 160+(i//2)*135, 300, 120)
pygame.image.save(screen,"palm_faces_all.png")

# Individual highlighted views
for hi,face in enumerate(FACES):
    screen=pygame.Surface((1000,760)); screen.fill(BG)
    text(f"PALM {face[0]} — {face[1]}",pygame.font.SysFont("dejavusans",28,bold=True),face[2],30,24)
    text(f"outward normal: {face[1]}",small,FG,32,66)
    text(f"surface size: {face[5]:.1f} x {face[4]:.1f}",small,FG,32,92)
    cube(hi, 0, 0)
    text("highlighted face is the surface to use for fingers",small,FG,32,700)
    pygame.image.save(screen,f"palm_face_{hi}.png")
print("wrote palm_faces_all.png and palm_face_0..5.png")
