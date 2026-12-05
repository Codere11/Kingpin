"""Blender-authored pigeon coop for the native workbench.

The coop occupies a 2x1 workbench footprint.  Local +X is the long axis and
the entrance faces +X; local +Y is depth; +Z is up.  All geometry is exported
as world-unit boxes for the game's block renderer.
"""
import bpy, os, math, json
from mathutils import Vector

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PNG=os.path.join(ROOT,'blender','pigeon_coop_preview.png')
OUT_ICON=os.path.join(ROOT,'blender','pigeon_coop_icon.png')
OUT_BLEND=os.path.join(ROOT,'blender','pigeon_coop.blend')
OUT_JSON=os.path.join(ROOT,'blender','pigeon_coop_boxes.json')
OUT_H=os.path.join(ROOT,'pigeon_coop_assets.hpp')

for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)

def mat(name,rgb,rough=.82):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*[v/255.0 for v in rgb],1.0)
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    if bs:
        bs.inputs['Base Color'].default_value=(*[v/255.0 for v in rgb],1.0)
        bs.inputs['Roughness'].default_value=rough
    return m

WOOD=mat('Coop warm wood',(137,91,51))
WOOD_L=mat('Coop light wood',(181,130,74))
WOOD_D=mat('Coop dark wood',(83,53,30))
TRIM=mat('Coop pale trim',(207,164,91))
ROOF=mat('Coop roof',(73,59,43))
ROOF_L=mat('Coop roof edge',(111,83,54))
DARK=mat('Coop opening',(25,21,18))
WIRE=mat('Coop wire',(78,83,79))
WATER=mat('Coop water',(78,128,139))
FEED=mat('Coop feed',(188,151,80))
GROUND=mat('Studio ground',(67,73,68))

BOXES=[]
def box(name,loc,size,material,rot=(0,0,0),export=True):
    bpy.ops.mesh.primitive_cube_add(size=1.0,location=loc)
    ob=bpy.context.object;ob.name=name;ob.scale=size;ob.rotation_euler=rot
    ob.data.materials.append(material)
    if export:
        c=material.diffuse_color
        BOXES.append({'name':name,'loc':[float(v) for v in loc],
                      'size':[float(v) for v in size],
                      'rgb':[int(c[0]*255),int(c[1]*255),int(c[2]*255)]})
    return ob

# Footprint: 64 x 32 units, 84 high.  It sits in two adjacent 32-unit cells.
# Four raised legs and a deep deck keep the hutch clear of the ground.
for sx in (-1,1):
    for sy in (-1,1):
        box('leg_%d_%d'%(sx,sy),(sx*24,sy*9,8),(4,4,16),WOOD_D)
box('deck',(0,0,18),(60,28,3),WOOD_L)
box('deck_rim_front',(28,0,19.5),(3,28,2),TRIM)
box('deck_rim_back',(-28,0,19.5),(3,28,2),TRIM)
# Lower cross-bracing.
box('brace_left',(0,-12,15),(52,2,3),WOOD_D)
box('brace_right',(0,12,15),(52,2,3),WOOD_D)

# Hutch body: a solid back and sides, with a proper dark entrance in the front.
box('floor',(0,0,22),(56,24,3),WOOD)
box('back_wall',(-25.5,0,39),(4,24,34),WOOD)
box('side_left',(0,-12,39),(51,3,34),WOOD_L)
box('side_right',(0,12,39),(51,3,34),WOOD_L)
box('front_below',(25,0,29),(3,24,13),WOOD)
box('front_above',(25,0,51),(3,24,7),WOOD)
box('front_side_l',(25,-9.25,42),(3,5.5,12),WOOD)
box('front_side_r',(25,9.25,42),(3,5.5,12),WOOD)
box('entrance_dark',(23.4,0,39),(1.5,10,12),DARK)
box('landing_shelf',(29,0,33),(8,16,2),WOOD_L)
box('landing_lip',(33,0,34),(2,17,2),TRIM)
box('entrance_sill',(27,0,34),(4,13,2),TRIM)
# Perches for the birds to stand outside the door.
for yy in (-5,5):
    box('perch_%d'%yy,(35,yy,42),(9,2,2),WOOD_L)
    box('perch_tip_%d'%yy,(40,yy,43),(2,3,2),TRIM)
# Front little sign plank.
box('sign',(26.5,0,54),(2,13,5),TRIM)
box('sign_dark',(27.6,0,54),(0.5,10,3),WOOD_D)

# Roof: stepped blocky pyramid, matching the game's Minecraft construction.
box('roof_base',(0,0,58),(62,30,3),ROOF)
box('roof_mid',(0,0,61),(52,25,3),ROOF_L)
box('roof_high',(0,0,64),(40,19,3),ROOF)
box('roof_cap',(0,0,67),(24,13,3),ROOF_L)
box('ridge',(0,0,70),(9,7,3),TRIM)
box('roof_eave_l',(0,-15,58),(62,2,3),TRIM)
box('roof_eave_r',(0,15,58),(62,2,3),TRIM)
# Cupola and tiny weather vane.
box('cupola',(0,0,71),(16,13,8),WOOD_L)
box('cupola_dark',(8.4,0,71),(0.8,7,5),DARK)
box('cupola_roof',(0,0,76),(19,16,3),ROOF)
box('vane_post',(0,0,79),(1,1,6),WIRE)
box('vane_bar',(0,0,82),(11,1,1),TRIM)

# Nesting holes / boxes on the side.
for i in range(3):
    box('nest_%d'%i,(-12+i*12,13.5,36),(7,1.0,6),DARK)
    box('nest_rim_%d'%i,(-12+i*12,14.3,36),(9,1.0,8),TRIM)

# Small shade awning and wire mesh on the left side.
for i in range(8):
    box('wire_v_%d'%i,(-20+i*5.5,-13.2,34),(0.7,0.7,26),WIRE)
for i in range(5):
    box('wire_h_%d'%i,(-0.5,-13.2,23+i*6),(44,0.7,0.7),WIRE)
box('wire_top',(-0.5,-13.2,47),(46,1.2,1.2),WOOD_L)

# A feed tray and water bowl on the deck, both visible from the front.
box('feeder',(18,-8,21),(13,8,4),FEED)
box('feeder_rim',(18,-8,23.5),(14,9,1.2),WOOD_L)
box('water',(18,8,21),(11,7,3),WIRE)
box('water_top',(18,8,22.6),(9,5,0.9),WATER)

# Studio floor; excluded from the game asset.
bpy.ops.mesh.primitive_plane_add(size=280,location=(0,0,-0.2))
ground=bpy.context.object;ground.name='StudioGround';ground.data.materials.append(GROUND)

# Workbench render.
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

cam_data=bpy.data.cameras.new('CoopCam');cam_data.type='ORTHO';cam_data.ortho_scale=118
cam=bpy.data.objects.new('CoopCam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,38))
cam.location=Vector((112,-138,88))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
bpy.ops.object.light_add(type='AREA',location=(70,-80,140));key=bpy.context.object;key.data.energy=1500;key.data.size=100
bpy.ops.object.light_add(type='AREA',location=(-80,50,100));fill=bpy.context.object;fill.data.energy=700;fill.data.size=110
bpy.ops.object.light_add(type='AREA',location=(0,0,180));rim=bpy.context.object;rim.data.energy=900;rim.data.size=80
scene.render.filepath=OUT_PNG
bpy.ops.render.render(write_still=True)
# A clean transparent icon render for item_icons/83.bmp.
scene.render.film_transparent=True
ground.hide_render=True
scene.render.resolution_x=256
scene.render.resolution_y=256
scene.render.filepath=OUT_ICON
bpy.ops.render.render(write_still=True)
scene.render.film_transparent=False
ground.hide_render=False
scene.render.resolution_x=1200
scene.render.resolution_y=800
scene.render.filepath=OUT_PNG
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

with open(OUT_JSON,'w') as f: json.dump(BOXES,f,indent=1)
with open(OUT_H,'w') as f:
    f.write('// Generated by blender/make_pigeon_coop.py\n#pragma once\n#include <cstdint>\n')
    f.write('struct PigeonCoopBox { float x,y,z,sx,sy,sz; uint8_t r,g,b; };\n')
    f.write('static const PigeonCoopBox PIGEON_COOP_BOXES[] = {\n')
    for b in BOXES:
        loc=b['loc'];sz=b['size'];rgb=b['rgb']
        f.write('  {%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%.3ff,%d,%d,%d},\n'%(loc[0],loc[1],loc[2],sz[0],sz[1],sz[2],rgb[0],rgb[1],rgb[2]))
    f.write('};\nstatic const int PIGEON_COOP_BOX_COUNT=sizeof(PIGEON_COOP_BOXES)/sizeof(PIGEON_COOP_BOXES[0]);\n')
print('pigeon coop preview:',OUT_PNG,'boxes:',len(BOXES))
