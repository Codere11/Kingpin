"""Render the wild-harvest item icons with Blender.

Run:
    blender -b --python blender/make_item_icons.py

Each icon is a small 3D model rendered orthographically on transparency, then
converted to BMP for the SDL native app.  Keeping the source in Blender means
the shapes and palette can be edited visually instead of buried in C++.
"""
import bpy
import os
import subprocess
from mathutils import Euler

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "item_icons")
os.makedirs(OUT, exist_ok=True)

# id: (name, model builder key)
ITEMS = {
    7: "tobacco", 8: "bread", 9: "seed_bag", 10: "berry_seed",
    11: "mushroom_spore", 12: "cactus_seed", 13: "agave_seed",
    14: "cotton", 15: "cotton_seed", 16: "chili", 17: "chili_seed",
    18: "hardberries", 19: "hardberry_seed", 20: "pipeleaf",
    21: "pipeleaf_seed", 22: "banana_seed", 23: "cocoa_seed",
    24: "honeyflower_seed", 25: "highflower", 26: "highflower_seed",
    27: "honeycomb", 28: "raw_honey", 29: "berries", 30: "cactus_fruit",
    31: "red_mushroom", 32: "agave", 33: "wheat_seed",
    34: "rose", 35: "tulip", 36: "violet", 37: "daisy", 38: "poppy",
}

# palette
GREEN=(48,112,48); GREEN_L=(92,168,68); GREEN_X=(146,212,96)
BROWN=(112,68,34); BROWN_L=(176,116,62); DARK=(38,24,16)
GOLD=(232,178,52); GOLD_L=(255,220,110)
RED=(188,42,42); RED_L=(244,92,72)
PINK=(228,104,138); PINK_L=(255,166,190)
PURPLE=(142,72,190); PURPLE_L=(206,142,238)
WHITE=(242,238,220); CREAM=(224,208,172)
YELLOW=(246,210,72); ORANGE=(232,132,42); BLUE=(72,138,156)

materials={}
def mat(rgb):
    if rgb in materials:return materials[rgb]
    m=bpy.data.materials.get("item_%02x%02x%02x"%rgb)
    if m is None:
        m=bpy.data.materials.new("item_%02x%02x%02x"%rgb)
    m.diffuse_color=(rgb[0]/255,rgb[1]/255,rgb[2]/255,1)
    materials[rgb]=m
    return m

def cube(loc,scale,rgb,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.rotation_euler=Euler(rot)
    o.data.materials.append(mat(rgb))
    b=o.modifiers.new("soft","BEVEL");b.width=0.035;b.segments=1
    return o

def sphere(loc,scale,rgb):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=10,ring_count=6,radius=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.data.materials.append(mat(rgb))
    return o

def leaf(x,y,z,dx,dy,dz,rgb):
    cube((x,y,z),(dx,dy,dz),rgb,rot=(0,0,0.12))
    cube((x+dx*0.4,y,z+0.02),(dx*0.7,dy*0.12,dz*0.15),rgb)

def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o,do_unlink=True)

def build(kind):
    if kind=="tobacco":
        # Cured tobacco: a tied bundle of brown, dry leaves -- no green.
        cube((0,0,-0.15),(0.34,0.52,0.20),BROWN)
        for i in range(4):
            z=-0.34+i*0.22
            cube((0,0,z),(0.72,0.42,0.10),BROWN_L if i%2 else BROWN,rot=(0,0,0.10))
            cube((0,0,z+0.055),(0.58,0.28,0.035),DARK,rot=(0,0,0.10))
        for i in range(3):
            cube((-0.2+i*0.2,0,-0.08),(0.06,0.46,0.34),BROWN if i%2 else BROWN_L,rot=(0,0.15,0.05))
        cube((0,0,-0.55),(0.82,0.52,0.10),DARK)
        cube((0,0,-0.48),(0.12,0.55,0.08),(214,152,82))
    elif kind=="bread":
        cube((0,0,-0.02),(0.72,0.34,0.42),BROWN_L)
        cube((0,0,0.20),(0.58,0.30,0.10),GOLD)
        for x in (-0.2,0,0.2):cube((x,0,0.28),(0.07,0.25,0.06),DARK,rot=(0,0,0.4))
    elif kind=="seed_bag":
        sphere((0,0,-0.12),(0.42,0.32,0.34),CREAM)
        cube((0,0,0.28),(0.22,0.20,0.12),BROWN)
        cube((0,0,0.36),(0.08,0.08,0.13),GREEN)
        for x,y in ((-0.16,0.12),(0.12,0.1),(0.0,-0.12)):sphere((x,y,-0.22),(0.07,0.07,0.07),GOLD)
    elif kind in ("berry_seed","mushroom_spore","cactus_seed","agave_seed","cotton_seed","chili_seed","hardberry_seed","pipeleaf_seed","banana_seed","cocoa_seed","honeyflower_seed","highflower_seed","wheat_seed"):
        cols={"berry_seed":RED,"mushroom_spore":BROWN_L,"cactus_seed":GREEN_L,"agave_seed":GREEN,"cotton_seed":CREAM,"chili_seed":ORANGE,"hardberry_seed":RED_L,"pipeleaf_seed":GREEN,"banana_seed":YELLOW,"cocoa_seed":BROWN,"honeyflower_seed":GOLD,"highflower_seed":PURPLE_L,"wheat_seed":GOLD_L}
        c=cols[kind]
        for i,(x,y,z) in enumerate(((-0.25,0.1,-0.1),(0.2,0.15,-0.05),(0, -0.18,0.08),(0.25,-0.15,-0.15),(-0.18,-0.16,0.12))):
            sphere((x,y,z),(0.12,0.10,0.16 if i%2 else 0.12),c)
        cube((0,0,-0.35),(0.45,0.32,0.08),BROWN)
    elif kind=="cotton":
        cube((0,0,-0.3),(0.10,0.10,0.4),GREEN)
        for x,y,z in ((-0.3,0,0.0),(0.3,0,0.05),(0,-0.28,0.1),(0,0.28,0.0),(0,0,0.22)):
            sphere((x,y,z),(0.25,0.25,0.25),WHITE)
            sphere((x,y,z+0.12),(0.13,0.13,0.13),CREAM)
    elif kind=="chili":
        cube((0,0,-0.35),(0.12,0.10,0.35),GREEN)
        for x,rot in ((-0.28,0.3),(0.28,-0.3),(0,0.1)):
            cube((x,0.04,-0.02),(0.17,0.14,0.42),RED if x else RED_L,rot=(0,0.30,rot))
            cube((x,0.04,0.22),(0.08,0.06,0.10),GREEN)
    elif kind in ("berries","hardberries"):
        c=RED if kind=="berries" else RED_L
        cube((0,0,-0.35),(0.10,0.10,0.35),GREEN)
        for i,(x,y,z) in enumerate(((0,0,-0.1),(-0.3,0.05,0.05),(0.3,-0.03,0.07),(0,0.25,0.12),(-0.18,-0.2,0.18))):
            sphere((x,y,z),(0.22,0.20,0.22),c)
            sphere((x-0.07,y-0.08,z+0.08),(0.07,0.07,0.07),PINK_L)
        leaf(-0.35,0,0.05,0.45,0.2,0.08,GREEN_L)
    elif kind=="cactus_fruit":
        sphere((0,0,0.02),(0.36,0.28,0.45),GREEN_L)
        sphere((0,0,0.35),(0.18,0.16,0.18),PINK)
        for x,y in ((-0.2,0.15),(0.2,-0.12),(0,0.22)):cube((x,y,0.02),(0.05,0.05,0.05),WHITE)
    elif kind=="red_mushroom":
        cube((0,0,-0.28),(0.15,0.15,0.35),CREAM)
        sphere((0,0,0.15),(0.48,0.40,0.30),RED)
        for x,y,z in ((-0.2,0.1,0.28),(0.18,-0.1,0.30),(0,0.2,0.26),(0.1,0.1,0.18)):
            sphere((x,y,z),(0.09,0.09,0.05),WHITE)
    elif kind=="agave":
        for i in range(7):
            import math
            a=i*2*math.pi/7
            cube((0.34*math.cos(a),0.34*math.sin(a),0.02),(0.45,0.12,0.10),GREEN_L,rot=(0,0,a))
        sphere((0,0,-0.20),(0.28,0.28,0.20),GREEN)
    elif kind=="pipeleaf":
        for i,(x,y,z) in enumerate(((-0.1,0,0.05),(0.18,0.04,0.0),(-0.05,0.1,-0.15))):
            leaf(x,y,z,0.58,0.34,0.12,GREEN_L if i%2 else GREEN)
        sphere((0,0,0.34),(0.24,0.22,0.20),PURPLE)
        sphere((0,0,0.46),(0.12,0.12,0.12),PURPLE_L)
    elif kind=="highflower":
        cube((0,0,-0.42),(0.09,0.09,0.8),GREEN)
        for x,y in ((-0.25,0),(0.25,0),(0,-0.25),(0,0.25),(0,0)):
            sphere((x,y,0.35),(0.18,0.18,0.14),PURPLE)
        sphere((0,0,0.5),(0.12,0.12,0.12),PURPLE_L)
    elif kind=="honeycomb":
        for i in range(7):
            import math
            a=i*2*math.pi/7
            cube((0.28*math.cos(a),0.18*math.sin(a),0.05),(0.22,0.22,0.32),GOLD if i%2 else GOLD_L,rot=(0,0,a))
        cube((0,0,-0.28),(0.55,0.35,0.10),BROWN)
    elif kind=="raw_honey":
        cube((0,0,-0.10),(0.42,0.42,0.55),GOLD)
        cube((0,0,0.24),(0.48,0.48,0.10),GOLD_L)
        cube((0,0,-0.38),(0.50,0.50,0.10),BROWN)
        cube((0,0,0.30),(0.12,0.12,0.10),WHITE)
    else: # flowers
        cols={"rose":(RED,RED_L),"tulip":(PINK,PINK_L),"violet":(PURPLE,PURPLE_L),"daisy":(WHITE,CREAM),"poppy":(RED,RED_L)}
        c,hi=cols.get(kind,(GOLD,GOLD_L))
        cube((0,0,-0.45),(0.08,0.08,0.8),GREEN)
        leaf(-0.18,0,-0.12,0.42,0.22,0.08,GREEN_L)
        for x,y in ((-0.22,0),(0.22,0),(0,-0.22),(0,0.22),(0,0)):
            sphere((x,y,0.28),(0.18,0.18,0.13),c)
        sphere((0,0,0.42),(0.12,0.12,0.12),hi)

clear()
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO'
scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.render.film_transparent=True
scene.render.resolution_x=64
scene.render.resolution_y=64
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.world.color=(0.02,0.02,0.02)

cam_data=bpy.data.cameras.new("IconCam");cam_data.type='ORTHO';cam_data.ortho_scale=2.3
cam=bpy.data.objects.new("IconCam",cam_data);scene.collection.objects.link(cam)
cam.location=(0,-6,0.7);cam.rotation_euler=(1.5708,0,0);scene.camera=cam
bpy.ops.object.light_add(type='AREA',location=(-3,-4,5));light=bpy.context.object;light.data.energy=500;light.data.size=5

for iid,kind in ITEMS.items():
    clear()
    # camera/light are recreated after every clear
    cam_data=bpy.data.cameras.new("IconCam");cam_data.type='ORTHO';cam_data.ortho_scale=2.3
    cam=bpy.data.objects.new("IconCam",cam_data);scene.collection.objects.link(cam)
    cam.location=(0,-6,0.7);cam.rotation_euler=(1.5708,0,0);scene.camera=cam
    bpy.ops.object.light_add(type='AREA',location=(-3,-4,5));light=bpy.context.object;light.data.energy=500;light.data.size=5
    build(kind)
    png=os.path.join(OUT,"%d.png"%iid);scene.render.filepath=png
    bpy.ops.render.render(write_still=True)
    bmp=os.path.join(OUT,"%d.bmp"%iid)
    subprocess.run(["convert",png,"-background","none","-gravity","center","-extent","64x64",bmp],check=False)
    print("icon",iid,kind)
print("wrote",OUT)
