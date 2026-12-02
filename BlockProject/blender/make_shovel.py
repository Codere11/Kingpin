"""A deliberately shovel-shaped held tool, authored and rendered in Blender."""
import bpy, os, math, subprocess
from mathutils import Vector, Euler
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO';scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True;scene.display.shading.show_cavity=True
scene.render.film_transparent=True
scene.render.resolution_x=700;scene.render.resolution_y=700
mats={}
def mat(rgb):
    if rgb not in mats:
        m=bpy.data.materials.new('sh_%02x%02x%02x'%rgb);m.diffuse_color=(*[v/255 for v in rgb],1);mats[rgb]=m
    return mats[rgb]
def cube(loc,scale,rgb,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.rotation_euler=Euler(rot);o.data.materials.append(mat(rgb))
    b=o.modifiers.new('bev','BEVEL');b.width=.045;b.segments=2
    return o
# Handle up the back, broad spade blade at the bottom, D-grip at the top.
cube((0,0,2.25),(0.13,0.13,2.7),(142,96,48))
cube((0,0,4.15),(0.38,0.24,0.55),(96,64,34))
cube((0,0,4.55),(0.45,0.22,0.18),(176,122,62))
# steel socket and a broad rounded spade blade, not an axe head
cube((0,-0.02,0.55),(0.34,0.22,0.55),(92,102,112))
cube((0.40,-0.02,0.05),(1.55,0.16,1.05),(166,178,190),rot=(0,0,0))
cube((-0.40,-0.02,-0.35),(1.05,0.14,1.10),(150,162,176),rot=(0.0,0.0,0.08))
cube((0,-0.02,-0.88),(1.20,0.12,0.48),(198,210,220),rot=(0,0,0))
# cutting edge
cube((0.05,-0.02,-1.16),(1.15,0.08,0.16),(232,240,246))
# a small steel rivet
cube((0,0.12,0.55),(0.11,0.08,0.11),(210,218,226))
# Camera looking at the whole tool from a hand-like three-quarter angle.
bpy.ops.object.light_add(type='AREA',location=(-5,-8,8));key=bpy.context.object;key.data.energy=900;key.data.size=8
cam_data=bpy.data.cameras.new('Cam');cam_data.type='ORTHO';cam_data.ortho_scale=5.8
cam=bpy.data.objects.new('Cam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,1.75));cam.location=Vector((5,-8,5));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
scene.render.filepath=os.path.join(ROOT,'blender','shovel_preview.png');bpy.ops.render.render(write_still=True)
# Transparent held sprite.
scene.render.resolution_x=512;scene.render.resolution_y=512
heldpng=os.path.join(ROOT,'shovel_held.png');scene.render.filepath=heldpng;bpy.ops.render.render(write_still=True)
# Inventory icon.
scene.render.resolution_x=64;scene.render.resolution_y=64
icon=os.path.join(ROOT,'item_icons','45.png');scene.render.filepath=icon;bpy.ops.render.render(write_still=True)
subprocess.run(['convert',heldpng,'-background','none','-gravity','center','-extent','512x512',os.path.join(ROOT,'shovel_held.bmp')],check=False)
subprocess.run(['convert',icon,'-background','none','-gravity','center','-extent','64x64',os.path.join(ROOT,'item_icons','45.bmp')],check=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT,'blender','shovel.blend'))
print('wrote shovel preview/held/icon')
