"""Blender-authored wild pigeon, Minecraft-style blocky design.

Preview-only for now: this script authors the shape, renders a 3D hero view,
saves the Blender file, and writes a box audit.  It does not add the pigeon to
the C++ game yet.

Coordinates: local +X is forward (beak), +Y is the pigeon's left, +Z is up.
Feet touch z=0.  The scale is deliberately roomy for inspection; the game
scale can be applied later without changing the design.
"""
import bpy, os, math, json
from mathutils import Vector, Euler

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PNG=os.path.join(ROOT,'blender','pigeon_preview.png')
OUT_BLEND=os.path.join(ROOT,'blender','pigeon.blend')
OUT_JSON=os.path.join(ROOT,'blender','pigeon_boxes.json')
OUT_H=os.path.join(ROOT,'pigeon_assets.hpp')

# Clear the startup scene.
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)

def mat(name,rgb,rough=0.82):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*[v/255.0 for v in rgb],1.0)
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    if bs:
        bs.inputs['Base Color'].default_value=(*[v/255.0 for v in rgb],1.0)
        bs.inputs['Roughness'].default_value=rough
    return m

# Rock-dove palette, with the iridescent neck kept as separate faces so it
# reads as plumage rather than a painted-on stripe.
SLATE=mat('Slate plumage',(105,112,124))
SLATE_L=mat('Light slate',(139,146,156))
SLATE_D=mat('Dark slate',(73,80,92))
BELLY=mat('Pale belly',(169,171,172))
WING=mat('Wing grey',(89,97,110))
WING_D=mat('Wing shadow',(56,63,75))
WING_BAR=mat('Black wing bars',(34,37,44))
TAIL=mat('Tail charcoal',(70,76,88))
TAIL_L=mat('Tail edge',(104,110,120))
NECK_G=mat('Neck green iridescence',(47,119,93))
NECK_P=mat('Neck purple iridescence',(101,57,126))
HEAD=mat('Head slate',(119,126,137))
CROWN=mat('Crown light',(151,157,164))
BEAK=mat('Beak horn',(48,44,43))
CERE=mat('White cere',(231,226,210))
EYE=mat('Eye orange',(220,129,40))
PUPIL=mat('Pupil',(15,13,12))
FEET=mat('Pink feet',(198,94,101))
FEET_D=mat('Toe shadow',(136,54,65))
WHITE=mat('White rump',(218,216,207))
GROUND=mat('Studio ground',(67,73,68))

BOXES=[]
PIGEON_TRIS=[]

def wing_group(name):
    if name.startswith('primary_'):
        side=int(name.split('_')[1])
        return 1 if side>0 else 2
    if name.startswith('wing_'):
        side=int(name.rsplit('_',1)[1])
        return 1 if side>0 else 2
    return 0

def add_box_triangles(loc,size,rgb,rot,group):
    x,y,z=loc;w,h,d=size
    R=Euler(rot,'XYZ').to_matrix()
    C=[]
    for sx,sy,sz in ((-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),
                     (-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)):
        v=R @ Vector((sx*w/2,sy*h/2,sz*d/2))
        C.append((x+v.x,y+v.y,z+v.z))
    faces=[((4,5,6,7),1.00),((0,3,2,1),0.50),((0,1,5,4),0.86),
           ((2,3,7,6),0.72),((3,0,4,7),0.80),((1,2,6,5),0.66)]
    for idx,shade in faces:
        rr=min(255,int(rgb[0]*shade));gg=min(255,int(rgb[1]*shade));bb=min(255,int(rgb[2]*shade))
        a,b,c,dd=idx
        for tri in ((a,b,c),(a,c,dd)):
            p=[C[q] for q in tri]
            PIGEON_TRIS.append((p[0],p[1],p[2],rr,gg,bb,group))

def box(name,loc,size,material,rot=(0,0,0),export_box=True):
    bpy.ops.mesh.primitive_cube_add(size=1.0,location=loc)
    ob=bpy.context.object;ob.name=name
    ob.scale=size;ob.rotation_euler=Euler(rot,'XYZ')
    ob.data.materials.append(material)
    if export_box:
        c=material.diffuse_color
        rgb=(int(c[0]*255),int(c[1]*255),int(c[2]*255))
        group=wing_group(name)
        BOXES.append({'name':name,'loc':[float(v) for v in loc],
                      'size':[float(v) for v in size],
                      'rot':[float(v) for v in rot],'rgb':list(rgb),'group':group})
        add_box_triangles(loc,size,rgb,rot,group)
    return ob

# ---------------------------------------------------------------------------
# Plump body.  Stacked masses give the pigeon its chest-heavy silhouette.
# ---------------------------------------------------------------------------
box('rump',       (-9.0,0.0,12.8),(9.0,10.0,7.0),SLATE_L)
box('back',       (-2.0,0.0,14.6),(16.0,11.0,5.0),SLATE)
box('barrel',     (2.0,0.0,11.0),(16.0,13.0,10.0),SLATE)
box('belly',      (1.0,0.0,8.6),(15.0,12.0,5.5),BELLY)
box('breast',     (7.0,0.0,10.5),(8.0,13.5,8.0),SLATE_L)
box('lower_breast',(7.0,0.0,7.6),(7.0,11.5,4.0),BELLY)
box('white_rump', (-13.0,0.0,13.0),(3.0,9.0,3.0),WHITE)
box('shoulder_l', (4.0,-6.8,14.0),(8.0,2.0,7.0),SLATE_D)
box('shoulder_r', (4.0, 6.8,14.0),(8.0,2.0,7.0),SLATE_D)
# Subtle back/neck transition.
box('mantle',     (4.0,0.0,16.0),(11.0,10.0,3.0),SLATE_L)

# ---------------------------------------------------------------------------
# Neck and head.  The neck is stepped forward, not a smooth cylinder.
# ---------------------------------------------------------------------------
box('neck_low',   (8.0,0.0,17.0),(8.0,8.5,8.0),SLATE)
box('neck_high',  (11.0,0.0,20.0),(7.0,8.0,7.0),HEAD,rot=(0,math.radians(-12),0))
box('neck_green', (10.7,0.0,18.6),(3.8,8.7,3.4),NECK_G)
box('neck_purple',(8.2,0.0,19.9),(2.8,8.6,2.5),NECK_P)
box('throat',     (11.8,0.0,16.6),(3.0,6.0,3.5),NECK_G)
box('head',       (15.0,0.0,23.0),(8.0,8.0,7.0),HEAD)
box('crown',      (15.0,0.0,26.0),(6.5,7.0,2.2),CROWN)
box('nape',       (12.0,0.0,22.5),(3.0,7.5,4.5),SLATE_D)
box('forehead',   (18.0,0.0,24.0),(2.8,6.0,3.8),CROWN)
# Beak and cere.
box('beak_base',  (20.0,0.0,22.4),(4.0,3.4,2.8),BEAK)
box('beak_tip',   (23.0,0.0,22.0),(2.4,2.0,1.8),BEAK)
box('beak_lower', (21.8,0.0,21.2),(3.0,2.2,0.7),BEAK)
box('cere',       (18.4,0.0,23.6),(2.6,4.0,1.3),CERE)
# Eyes, set into both sides.  Orange ring first, then a dark pupil.
for side in (-1,1):
    box('eye_rim_%d'%side,(16.4,side*4.25,24.0),(1.8,0.8,2.4),EYE)
    box('eye_pupil_%d'%side,(16.6,side*4.70,24.0),(0.8,0.30,1.2),PUPIL)
    box('eye_glint_%d'%side,(16.9,side*4.86,24.6),(0.30,0.16,0.45),CERE)
    box('cheek_%d'%side,(14.2,side*4.25,21.0),(2.5,0.6,2.0),SLATE_L)
# Tiny nostrils on the beak base.
for side in (-1,1):
    box('nostril_%d'%side,(19.4,side*0.9,22.7),(0.6,0.6,0.5),PUPIL)

# ---------------------------------------------------------------------------
# Folded wings.  Layered panels, black wing bars and pale tips.
# ---------------------------------------------------------------------------
for side in (-1,1):
    yy=side*6.4
    box('wing_root_%d'%side,(3.0,yy,13.5),(10.0,3.0,7.5),WING)
    box('wing_mid_%d'%side,(-4.0,side*7.2,12.7),(13.0,2.4,6.0),WING)
    box('wing_outer_%d'%side,(-12.0,side*7.0,11.2),(8.0,2.2,4.5),WING_D)
    # Two iconic dark wing bars.
    box('wing_bar_a_%d'%side,(-1.0,side*8.55,12.6),(2.1,0.70,5.5),WING_BAR)
    box('wing_bar_b_%d'%side,(-5.5,side*8.50,12.2),(2.1,0.70,5.0),WING_BAR)
    box('wing_bar_c_%d'%side,(-8.8,side*8.25,11.7),(1.3,0.50,3.8),WING_BAR)
    # Pale leading edge and a cool grey trailing highlight.
    box('wing_leading_%d'%side,(2.0,side*8.0,15.0),(9.0,0.55,1.0),SLATE_L)
    box('wing_tip_%d'%side,(-16.0,side*6.6,10.8),(3.5,2.0,2.4),SLATE_D)
    # Long primaries folded back over the tail base.
    for k in range(3):
        box('primary_%d_%d'%(side,k),(-17.0-k*1.6,side*(5.8-k*0.45),10.4-k*0.25),
            (7.0-k*0.7,1.6,1.7),WING_D if k%2 else WING)

# ---------------------------------------------------------------------------
# Tail fan.  Five stepped feathers, broad and slightly darker than the wings.
# ---------------------------------------------------------------------------
box('tail_base',(-14.5,0.0,11.4),(7.0,8.0,2.6),TAIL)
for i in range(5):
    y=(i-2)*2.2
    box('tail_feather_%d'%i,(-22.0-i*0.35,y,10.8),(9.0-i*0.35,1.9,1.6),
        TAIL if i%2 else TAIL_L,rot=(0,0,math.radians((i-2)*4.0)))
    # Slightly stepped tips make the fan read in silhouette.
    box('tail_edge_%d'%i,(-26.2-i*0.35,y,10.75),(1.6,1.7,1.2),WING_BAR)

# ---------------------------------------------------------------------------
# Pink feet and toes.  The feet are deliberately oversized enough to read.
# ---------------------------------------------------------------------------
for side in (-1,1):
    xx=1.0; yy=side*3.2
    box('leg_%d'%side,(xx,yy,4.7),(1.8,1.7,8.0),FEET)
    box('ankle_%d'%side,(xx,yy,8.2),(2.6,2.4,1.5),FEET_D)
    for toe in range(3):
        tx=3.8+toe*0.25
        box('toe_%d_%d'%(side,toe),(tx,yy+(toe-1)*1.5,1.0),(5.0,1.1,1.2),FEET)
        box('claw_%d_%d'%(side,toe),(6.2,yy+(toe-1)*1.5,0.9),(0.8,0.8,0.7),FEET_D)
    # Rear toe.
    box('back_toe_%d'%side,(-1.3,yy,1.0),(2.2,1.1,1.1),FEET_D)

# ---------------------------------------------------------------------------
# Studio floor.  Not part of the pigeon; excluded from the box audit.
# ---------------------------------------------------------------------------
bpy.ops.mesh.primitive_plane_add(size=240,location=(0,0,-0.12))
ground=bpy.context.object;ground.name='StudioGround';ground.data.materials.append(GROUND)

# ---------------------------------------------------------------------------
# Workbench render, matching the existing Blender preview language.
# ---------------------------------------------------------------------------
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO'
scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.display.shading.studio_light='paint.sl'
scene.render.film_transparent=False
scene.world.color=(0.028,0.034,0.032)
scene.render.resolution_x=1200
scene.render.resolution_y=800
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.view_settings.view_transform='Standard'

# Hero angle: front three-quarter, beak and folded wing bars clearly visible.
cam_data=bpy.data.cameras.new('PigeonCam')
cam_data.type='ORTHO'
cam_data.ortho_scale=55.0
cam=bpy.data.objects.new('PigeonCam',cam_data)
scene.collection.objects.link(cam)
target=Vector((0.0,0.0,13.5))
cam.location=Vector((54.0,-67.0,38.0))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
scene.camera=cam

bpy.ops.object.light_add(type='AREA',location=(40,-45,70));key=bpy.context.object;key.data.energy=1400;key.data.size=80
bpy.ops.object.light_add(type='AREA',location=(-40,25,45));fill=bpy.context.object;fill.data.energy=700;fill.data.size=90
bpy.ops.object.light_add(type='AREA',location=(0,0,90));rim=bpy.context.object;rim.data.energy=900;rim.data.size=50

scene.render.filepath=OUT_PNG
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

with open(OUT_JSON,'w') as f:
    json.dump(BOXES,f,indent=1)
with open(OUT_H,'w') as f:
    f.write('// Generated by blender/make_pigeon.py\n#pragma once\n#include <cstdint>\n')
    f.write('struct PigeonTriangle { float ax,ay,az,bx,by,bz,cx,cy,cz; uint8_t r,g,b,group; };\n')
    f.write('static const PigeonTriangle PIGEON_TRIANGLES[] = {\n')
    for a,b,c,r,g,bl,gid in PIGEON_TRIS:
        f.write('  {%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%d,%d,%d,%d},\n'%
                (a[0],a[1],a[2],b[0],b[1],b[2],c[0],c[1],c[2],r,g,bl,gid))
    f.write('};\nstatic const int PIGEON_TRIANGLE_COUNT=sizeof(PIGEON_TRIANGLES)/sizeof(PIGEON_TRIANGLES[0]);\n')
    f.write('static const float PIGEON_WING_PIVOT[3]={4.000f,6.500f,14.000f};\n')
print('pigeon preview:',OUT_PNG,'boxes:',len(BOXES),'tris:',len(PIGEON_TRIS))
