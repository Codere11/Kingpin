"""Blender cuboid horse preview, Minecraft-style.

Every part is an axis-aligned or simply rotated cube/rectangular prism.
No smooth spheres. This is still preview-only; it is not wired into the game.
"""
import bpy, os, math
from mathutils import Vector, Euler

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PNG=os.path.join(ROOT,'blender','horse_cubes_preview.png')
OUT_BLEND=os.path.join(ROOT,'blender','horse_cubes.blend')

def mat(name,rgb,rough=.8):
    m=bpy.data.materials.new(name);m.diffuse_color=(*[v/255 for v in rgb],1);m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    if bs:
        bs.inputs['Base Color'].default_value=(*[v/255 for v in rgb],1)
        bs.inputs['Roughness'].default_value=rough
    return m
COAT=mat('Coat chestnut',(126,88,56));COAT_L=mat('Coat light',(164,120,76))
COAT_D=mat('Coat dark',(84,57,38));BELLY=mat('Belly/muzzle',(178,146,106))
MANE=mat('Mane',(48,33,24));MANE_L=mat('Mane light',(78,53,37))
HOOF=mat('Hoof',(42,34,28));SOCK=mat('Sock',(218,206,184))
SADDLE=mat('Saddle leather',(103,53,43));BLANKET=mat('Saddle blanket',(138,76,58))
TRIM=mat('Trim',(203,166,98));EYE=mat('Eye',(18,13,10));WHITE=mat('Eye shine',(255,244,220))
GROUND=mat('Ground',(72,82,60));NOSTRIL=mat('Nostril',(28,19,14))

# Each box carries an animation group.  Group 0 is the static body; groups
# 1..4 are the four legs, whose boxes rotate around a shared hip pivot.
BOXES=[]; HORSE_TRIS=[]; CURRENT_GROUP=0; PIVOTS={}

def add_box_triangles(loc,size,rgb,group,rot=(0,0,0)):
    x,y,z=loc;w,h,d=size
    # Local half-extents.  Apply the SAME Euler rotation the Blender object
    # has, around the object's centre.  The old exporter ignored rotation,
    # which is why the game did not match the Blender preview.
    R=Euler(rot,'XYZ').to_matrix()
    C=[]
    for sx,sy,sz in ((-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),
                     (-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)):
        # Blender's size tuple is (X, Y, Z), so h is Y and d is Z.
        v=R @ Vector((sx*w/2,sy*h/2,sz*d/2))
        C.append((x+v.x,y+v.y,z+v.z))
    # six faces, with a simple baked directional shade so the export keeps its
    # readable volume when the game renderer has no Blender lighting.
    faces=[
      ((4,5,6,7),1.00), # top
      ((0,3,2,1),0.50), # bottom
      ((0,1,5,4),0.86), # front
      ((2,3,7,6),0.72), # back
      ((3,0,4,7),0.80), # left
      ((1,2,6,5),0.66), # right
    ]
    for idx,shade in faces:
        r=min(255,int(rgb[0]*shade));g=min(255,int(rgb[1]*shade));bl=min(255,int(rgb[2]*shade))
        a,b,c,dd=idx
        tris=((a,b,c),(a,c,dd))
        for tri in tris:
            p=[C[q] for q in tri]
            HORSE_TRIS.append((p[0],p[1],p[2],r,g,bl,group))

for ob in list(bpy.data.objects):bpy.data.objects.remove(ob,do_unlink=True)

def box(name,loc,size,material,rot=(0,0,0),export_box=True):
    bpy.ops.mesh.primitive_cube_add(size=1.0,location=loc)
    ob=bpy.context.object;ob.name=name;ob.scale=size;ob.rotation_euler=rot
    ob.data.materials.append(material)
    if export_box:
        c=material.diffuse_color
        BOXES.append((float(loc[0]),float(loc[1]),float(loc[2]),
                      float(size[0]),float(size[1]),float(size[2]),
                      int(c[0]*255),int(c[1]*255),int(c[2]*255),CURRENT_GROUP))
        add_box_triangles(loc,size,(int(c[0]*255),int(c[1]*255),int(c[2]*255)),CURRENT_GROUP,rot)
    return ob

# ---------------------------------------------------------------------------
# Barrel/chest/rump: blocky masses, no smoothing or bevel.
# ---------------------------------------------------------------------------
box('barrel',(0,0,106),(86,42,42),COAT)
box('chest',(37,0,107),(25,44,44),COAT)
box('rump',(-39,0,109),(26,44,42),COAT_L)
box('belly', (0,0,86),(62,38,18),BELLY)
box('back_stripe',(-4,0,126),(62,32,4),COAT_L)
box('shoulder_l',(31,-22,108),(14,7,28),COAT_L)
box('shoulder_r',(31,22,108),(14,7,28),COAT_L)
box('haunch_l',(-39,-22,108),(16,7,28),COAT_L)
box('haunch_r',(-39,22,108),(16,7,28),COAT_L)
# flank highlights / blocky muscle planes
box('flank_l',(-6,-22,104),(34,3,16),COAT_L)
box('flank_r',(-6,22,104),(34,3,16),COAT_L)

# ---------------------------------------------------------------------------
# Neck and head: one animated group (5) pivoting at the base of the neck.
# ---------------------------------------------------------------------------
HEAD_PIVOT=(38.0,0.0,120.0)
PIVOTS[5]=HEAD_PIVOT
CURRENT_GROUP=5
box('neck_low',(46,0,132),(27,30,44),COAT,rot=(0,math.radians(-14),0))
box('neck_high',(60,0,158),(24,26,36),COAT_L,rot=(0,math.radians(-20),0))
box('neck_side_l',(57,-14,146),(17,4,42),COAT_D,rot=(0,math.radians(-18),0))
box('neck_side_r',(57,14,146),(17,4,42),COAT_D,rot=(0,math.radians(-18),0))
# ---------------------------------------------------------------------------
# Head, squared muzzle, ears, eyes.
# ---------------------------------------------------------------------------
box('head',(75,0,181),(29,28,28),COAT)
box('brow',(78,0,192),(22,25,6),COAT_L)
box('muzzle',(94,0,170),(25,22,18),BELLY)
box('nose_block',(107,0,168),(5,20,15),COAT_D)
box('jaw',(91,0,160),(22,20,12),COAT_D)
for side in (-1,1):
    box('ear_%d'%side,(75,side*8,199),(7,6,13),COAT,rot=(0,math.radians(side*8),0))
    box('ear_inner_%d'%side,(75.5,side*8,198),(3,2,9),MANE,rot=(0,math.radians(side*8),0))
    # eye inset + shine
    box('eye_%d'%side,(89,side*14.2,185),(2.2,1.0,4),EYE)
    box('eye_hi_%d'%side,(89.4,side*14.8,186.2),(0.7,0.4,1.3),WHITE)
    box('nostril_%d'%side,(108,side*6,168),(2,2,3),NOSTRIL)
# mouth line
box('mouth',(104,0,160),(17,10,1.5),COAT_D)
# blaze
for i,(x,z,w,h) in enumerate(((79,200,8,5),(83,192,9,7),(87,183,7,7),(92,175,5,6),(98,169,3,4))):
    box('blaze_%d'%i,(x,0,z),(w,2,h),SOCK)

# ---------------------------------------------------------------------------
# Mane: cubic locks along the crest and forelock.
# ---------------------------------------------------------------------------
for i in range(14):
    t=i/13.0;x=41+38*t;z=135+51*t;side=1 if i%2 else -1
    box('mane_%02d'%i,(x,side*3.2,z+5),(8,7,10),MANE if i%3 else MANE_L,
        rot=(0,math.radians(-18),math.radians(side*4)))
for i in range(4):
    box('forelock_%d'%i,(77-i*1.5,-3+i*1.8,195-i*3),(5,5,10),MANE,rot=(0,math.radians(-12),0))
CURRENT_GROUP=0

# ---------------------------------------------------------------------------
# Four cuboid legs: upper, cannon, fetlock sock, hoof.
# ---------------------------------------------------------------------------
def leg(name,x,y,hind=False,gid=1):
    global CURRENT_GROUP
    CURRENT_GROUP=gid; PIVOTS[gid]=(float(x),float(y),93.0)
    hipz=93; knee=55; lowz=12
    # thighs are broader, front legs straighter
    # The thigh reaches all the way from inside the barrel down to the knee.
    # The old 38-high block stopped well above the knee, leaving a visible gap.
    box(name+'_upper',(x,y,85),(16 if hind else 13,17,50),COAT)
    box(name+'_knee',(x+(3 if not hind else -6),y,knee),(13,14,13),COAT_L)
    box(name+'_cannon',(x+(4 if not hind else -8),y,34),(9,11,40),COAT_D)
    box(name+'_sock',(x+(4 if not hind else -8),y,15),(10,12,26),SOCK)
    box(name+'_fet',(x+(4 if not hind else -8),y,12),(12,13,7),SOCK)
    box(name+'_hoof',(x+(6 if not hind else -10),y,3),(14,15,6),HOOF)
    # blocky feathering
    feather_x=(x+4) if not hind else (x-8)
    for j in range(3):
        box(name+'_feather%d'%j,(feather_x-3+j*3,y+(3 if y>0 else -3),18+j*3),(3,4,8),MANE)
    CURRENT_GROUP=0
leg('front_l',34,-18,False,1);leg('front_r',34,18,False,2)
leg('rear_l',-35,-20,True,3);leg('rear_r',-35,20,True,4)

# ---------------------------------------------------------------------------
# Tail: chunky rectangular locks stepping back and down.
# ---------------------------------------------------------------------------
box('dock',(-57,0,121),(11,15,15),MANE)
for i in range(9):
    box('tail_%02d'%i,(-62-i*3.2,0,116-i*8.0),(8,13,14),MANE if i%3 else MANE_L,
        rot=(0,math.radians(-18-i*2),0))
    box('tail_tip_%d'%i,(-64-i*3.2,0,107-i*8.0),(5,9,10),COAT_D,
        rot=(0,math.radians(-18-i*2),0))

# ---------------------------------------------------------------------------
# Saddle, blanket, girth, stirrups, reins.
# ---------------------------------------------------------------------------
box('blanket',(-3,0,128),(58,47,4),BLANKET)
box('blanket_edge_l',(-3,-23,132),(58,3,6),TRIM)
box('blanket_edge_r',(-3,23,132),(58,3,6),TRIM)
box('saddle_seat',(-4,0,134),(34,27,10),SADDLE)
box('saddle_pommel',(11,0,142),(6,16,8),SADDLE)
box('saddle_cantle',(-21,0,141),(6,18,8),SADDLE)
box('girth_l',(-3,-22,106),(4,3,34),SADDLE)
box('girth_r',(-3,22,106),(4,3,34),SADDLE)
for side in (-1,1):
    box('stirrup_strap_%d'%side,(-3,side*23,116),(5,3,30),SADDLE)
    box('stirrup_%d'%side,(-3,side*25,101),(8,8,3),TRIM)
    # rein from bit to saddle
    box('rein_%d'%side,(55,side*12,151),(77,2,2),SADDLE,rot=(0,math.radians(-13),0))

# ---------------------------------------------------------------------------
# Ground plane.  Hooves touch z=0.
# ---------------------------------------------------------------------------
box('ground',(0,0,-2),(160,110,2),GROUND,export_box=False)

# ---------------------------------------------------------------------------
# Camera and flat Minecraft-style lighting.
# ---------------------------------------------------------------------------
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO'
scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.display.shading.studio_light='paint.sl'
scene.render.film_transparent=False
scene.world.color=(0.035,0.045,0.035)
scene.render.resolution_x=1200;scene.render.resolution_y=800
scene.render.image_settings.file_format='PNG'
scene.view_settings.view_transform='Standard'
cam_data=bpy.data.cameras.new('HorseCam');cam_data.type='ORTHO';cam_data.ortho_scale=300
cam=bpy.data.objects.new('HorseCam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,105));cam.location=Vector((300,-380,190))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
# useful if opened in Blender later
bpy.ops.object.light_add(type='AREA',location=(160,-220,300));key=bpy.context.object;key.data.energy=1500;key.data.size=120
bpy.ops.object.light_add(type='AREA',location=(-220,-120,180));fill=bpy.context.object;fill.data.energy=700;fill.data.size=150
bpy.ops.object.light_add(type='AREA',location=(20,240,220));rim=bpy.context.object;rim.data.energy=1100;rim.data.size=100
scene.render.filepath=OUT_PNG
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
# ---------------------------------------------------------------------------
# Export the EXACT Blender cuboid faces as triangles.  The game projects these
# vertices directly; it no longer reconstructs box dimensions in C++.
# ---------------------------------------------------------------------------
OUT_H=os.path.join(ROOT,'horse_assets.hpp')
with open(OUT_H,'w') as f:
    f.write('// Generated by blender/make_horse_cubes.py\n#pragma once\n#include <cstdint>\n')
    f.write('struct HorseTriangle { float ax,ay,az,bx,by,bz,cx,cy,cz; uint8_t r,g,b,group; };\n')
    f.write('static const HorseTriangle HORSE_TRIANGLES[] = {\n')
    for a,b,c,r,g,bl,gid in HORSE_TRIS:
        f.write('  {%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%d,%d,%d,%d},\n'%
                (a[0],a[1],a[2],b[0],b[1],b[2],c[0],c[1],c[2],r,g,bl,gid))
    f.write('};\nstatic const int HORSE_TRIANGLE_COUNT=sizeof(HORSE_TRIANGLES)/sizeof(HORSE_TRIANGLES[0]);\n')
    f.write('static const float HORSE_LEG_PIVOTS[5][3] = {\n')
    for g in range(5):
        p=PIVOTS.get(g,(0,0,93))
        f.write('  {%.3ff,%.3ff,%.3ff},\n'%(p[0],p[1],p[2]))
    f.write('};\n')
    f.write('static const float HORSE_HEAD_PIVOT[3]={%.3ff,%.3ff,%.3ff};\n'%(HEAD_PIVOT[0],HEAD_PIVOT[1],HEAD_PIVOT[2]))
# Also write a plain box audit alongside the render for coordinate checks.
import json
with open(os.path.join(ROOT,'blender','horse_boxes.json'),'w') as jf:
    json.dump([{'x':b[0],'y':b[1],'z':b[2],'w':b[3],'h':b[4],'d':b[5],'group':b[9]} for b in BOXES],jf,indent=1)
print('cuboid horse preview:',OUT_PNG, 'boxes:',len(BOXES))
