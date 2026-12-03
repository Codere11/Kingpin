"""Blender-authored spawn ship: hull, deck, three masts and cream sails.

The ship is authored as colored boxes in Blender, rendered for a contact
preview, and exported as the same simple box format the C++ renderer uses.
It has no gameplay ownership or collision yet; it is a spawn landmark.
"""
import bpy, os, math
from mathutils import Vector

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H=os.path.join(ROOT,'ship_assets.hpp')
OUT_PNG=os.path.join(ROOT,'blender','ship_preview.png')

BOXES=[]
def box(x,y,z,w,h,d,c):
    BOXES.append((float(x),float(y),float(z),float(w),float(h),float(d),tuple(c)))

# colours
WOOD_D=(70,43,25); WOOD=(119,75,40); WOOD_L=(164,108,58)
WOOD_X=(204,148,80); DECK=(138,92,48); DECK_L=(184,132,72)
TRIM=(205,156,78); BLACK=(35,28,24); RED=(150,43,35)
SAIL=(238,231,204); SAIL_L=(252,248,226); SAIL_D=(202,192,164)
ROPE=(82,60,36); METAL=(117,126,134); GLASS=(139,184,194)

# ---- keel and lower hull (segments along X) --------------------------------
# local X is the long axis, Y is width, Z is up.  The bow is +X.
for seg in range(-10,11):
    x=seg*3.3
    # taper toward bow and stern
    if seg>=8: w=3.2-(seg-8)*0.45
    elif seg<=-8: w=3.8-(abs(seg)-8)*0.45
    else: w=7.8
    z0=0.8+(abs(seg)/10.0)*1.2
    box(x,0,z0,3.5,2.0,w*2, WOOD_D)
    # side planking, slightly stepped outward
    box(x,0,z0+2.0,3.5,2.4,w*2+0.7, WOOD)
    box(x,0,z0+4.4,3.5,2.4,w*2+1.2, WOOD_L if seg%2 else WOOD)
    # lower shadow
    box(x,0,z0-1.4,3.5,1.4,w*1.7, BLACK)

# dark wale stripe and upper rails
for seg in range(-9,10):
    x=seg*3.3
    if seg>=8: w=3.2-(seg-8)*0.45
    elif seg<=-8: w=3.8-(abs(seg)-8)*0.45
    else: w=7.8
    box(x,0,7.3,3.5,0.7,w*2+1.5, WOOD_D)
    box(x,0,8.3,3.5,0.8,w*2+1.8, TRIM)
    # rail posts
    for yy in (-w-0.2,w+0.2):
        box(x,yy,9.0,0.7,2.1,0.7, WOOD_X)

# ---- deck ---------------------------------------------------------------
for seg in range(-9,10):
    x=seg*3.3
    if seg>=8: w=3.2-(seg-8)*0.45
    elif seg<=-8: w=3.8-(abs(seg)-8)*0.45
    else: w=7.8
    box(x,0,8.7,3.6,0.8,w*2+0.8,DECK)
    # deck seam
    box(x,0,9.15,3.64,0.16,w*2,WOOD_D)

# ---- stern cabin --------------------------------------------------------
box(-27.5,0,10.0,8.0,0.8,10.5,DECK_L)
box(-27.5,0,10.8,7.4,4.0,10.0,WOOD)
box(-27.5,0,14.8,8.2,0.8,10.8,TRIM)
box(-27.5,0,15.6,7.2,2.2,9.6,WOOD_L)
for yy in (-4.0,4.0):
    box(-24.5,yy,12.0,2.8,2.0,0.25,GLASS)
    box(-24.5,yy,12.0,3.0,0.35,0.4,WOOD_D)
# stern lanterns
for yy in (-3.0,3.0):
    box(-31.8,yy,16.0,0.8,2.0,0.8,METAL)
    box(-31.8,yy,18.0,1.8,2.0,1.8,(250,196,82))

# ---- bowsprit and bow rails ---------------------------------------------
for i in range(3):
    box(31.0+i*2.4,0,8.4+i*0.55,2.8,0.8,0.9,WOOD_X)
box(37.0,0,9.8,1.0,1.0,0.9,TRIM)
for yy in (-2.6,2.6):
    box(28.0,yy,11.0,0.6,5.0,0.6,WOOD_D)
    box(30.0,yy,15.5,0.6,0.5,0.6,TRIM)

# ---- three masts -------------------------------------------------------
masts=[(-11,20.0,13.0),(4,27.0,15.0),(19,17.0,10.0)]
for mx,height,mw in masts:
    box(mx,0,9.2,1.1,height,mw,WOOD_D)
    box(mx,0,9.2,1.4,2.0,mw+0.7,TRIM)
    box(mx,0,9.2+height-1.0,1.5,1.0,mw+0.9,WOOD_X)
    # crow's nest
    box(mx,0,9.2+height*0.62,2.6,1.0,4.0,TRIM)
    box(mx,0,9.2+height*0.62+1.0,0.7,1.4,0.7,WOOD_D)

# ---- sails: broad cream rectangles with red/blue trim ------------------
def sail(mx, z0, z1, halfw, curve=0.0):
    # three vertical panels so the sail has a readable belly shape
    for j in (-1,0,1):
        xx=mx+j*0.35
        ww=halfw*(1.0-0.09*abs(j))
        box(xx,0,(z0+z1)*0.5,0.28,z1-z0,ww*2,SAIL if j else SAIL_L)
        box(xx,0,z1-0.5,0.34,0.7,ww*2+0.7,SAIL_D)
        box(xx,0,z0+0.35,0.34,0.7,ww*2+0.7,RED)
    # horizontal buntlines
    for z in (z0+(z1-z0)*0.25,z0+(z1-z0)*0.55,z0+(z1-z0)*0.8):
        box(mx,0,z,0.42,0.18,halfw*2+0.5,ROPE)
    # top spar
    box(mx,0,z1+0.4,0.8,0.6,halfw*2+1.6,WOOD_X)

sail(-11,13.5,28.0,8.0)
sail(4,18.0,39.0,9.5)
sail(19,13.0,24.5,6.8)

# ---- rigging -----------------------------------------------------------
for mx,h in ((-11,28),(4,39),(19,24)):
    for sx in (-14,14):
        box(mx+sx*0.32,0,12.0,0.16,h*0.8,0.16,ROPE)
box(31,0,10.4,0.35,0.35,0.35,RED)

# ---- flags -------------------------------------------------------------
box(4,0,48.8,0.5,5.0,0.5,WOOD_D)
for j in range(4):
    box(4.0+0.7+j*1.1,0,50.0-j*0.45,1.0,2.2-j*0.25,0.2,RED if j<2 else TRIM)

# ---- Blender scene/preview --------------------------------------------
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO'
scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.render.film_transparent=True
mats={}
def mat(c):
    if c not in mats:
        m=bpy.data.materials.new('ship_%02x%02x%02x'%c)
        m.diffuse_color=(*[v/255.0 for v in c],1);mats[c]=m
    return mats[c]
for b in BOXES:
    x,y,z,w,h,d,c=b
    bpy.ops.mesh.primitive_cube_add(size=1,location=(x,y,z+h*0.5))
    o=bpy.context.object;o.scale=(w,h,d);o.data.materials.append(mat(c))
    be=o.modifiers.new('soft bevel','BEVEL');be.width=0.08;be.segments=1

bpy.ops.object.light_add(type='AREA',location=(-30,-45,55));key=bpy.context.object;key.data.energy=1800;key.data.size=45
cam_data=bpy.data.cameras.new('ShipCam');cam_data.type='ORTHO';cam_data.ortho_scale=82
cam=bpy.data.objects.new('ShipCam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,22));cam.location=Vector((42,-65,43));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
scene.render.resolution_x=1200;scene.render.resolution_y=700
scene.render.filepath=OUT_PNG
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT,'blender','ship.blend'))

with open(OUT_H,'w') as f:
    f.write('// Generated by blender/make_ship.py\n#pragma once\n#include <cstdint>\n')
    f.write('struct ShipBox { float x,y,z,w,h,d; uint8_t r,g,b; };\n')
    f.write('static const ShipBox SHIP_BOXES[] = {\n')
    for x,y,z,w,h,d,c in BOXES:
        f.write('  {%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%d,%d,%d},\n'%(x,y,z,w,h,d,c[0],c[1],c[2]))
    f.write('};\nstatic const int SHIP_BOX_COUNT=sizeof(SHIP_BOXES)/sizeof(SHIP_BOXES[0]);\n')
print('ship boxes',len(BOXES),'wrote',OUT_H,OUT_PNG)
