"""Author a chunky, pixelated tilled-soil tile in Blender.

The actual soil is 3D: raised furrow ridges, a darker furrow bed, clods and
small stones.  It is rendered straight down at low resolution so the final
tile keeps crisp pixel-art edges instead of turning into a smooth smear.
"""
import bpy, os, math, subprocess
from mathutils import Vector, Euler
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO';scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True;scene.display.shading.show_cavity=True
scene.render.film_transparent=False
scene.render.resolution_x=512;scene.render.resolution_y=512
mats={}
def mat(rgb):
    if rgb not in mats:
        m=bpy.data.materials.new('soil_%02x%02x%02x'%rgb);m.diffuse_color=(*[v/255 for v in rgb],1);mats[rgb]=m
    return mats[rgb]
def box(loc,scale,rgb,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.rotation_euler=Euler(rot);o.data.materials.append(mat(rgb))
    b=o.modifiers.new('bev','BEVEL');b.width=.035;b.segments=1
    return o
# Dark damp soil bed.
box((0,0,-.16),(10,10,.22),(78,49,31))
# Long raised ridges. Uneven ends and colors read as hand-tilled earth.
for i,y in enumerate([-3.75,-2.25,-.75,.75,2.25,3.75]):
    col=(105,66,39) if i%2 else (116,74,43)
    box((0,y,.04),(8.6,.58,.26),col,rot=(0,0,(i-2.5)*.008))
    # chunky crest
    box((0,y,.17),(7.7,.30,.12),(134,86,49))
    # a few dark breaks in each ridge
    for x in (-2.8,0.4,2.7):
        box((x+(i%2)*.6,y-.02,.22),(.55,.36,.07),(64,42,27))
# Furrow shade between ridges.
for y in [-3.0,-1.5,0,1.5,3.0]:
    box((0,y,-.015),(9.2,.24,.12),(55,35,23))
# Clods, pebbles and straw flecks break up the grid.
clods=[(-4.1,-4.1),(3.2,-4.3),(-3.6,-1.1),(4.0,-.4),(-2.6,1.7),(3.5,2.9),(-4.2,3.2),(1.1,4.2),(-.4,-2.2),(2.2,0.2)]
for i,(x,y) in enumerate(clods):
    box((x,y,.19),(.28,.24,.18),(128,82,48) if i%3 else (88,57,36))
pebbles=[(-2.0,-3.1),(2.9,1.2),(-4.4,.9),(.8,-.9),(1.8,3.6)]
for x,y in pebbles:
    box((x,y,.24),(.16,.12,.12),(132,124,108))
# Top-down orthographic camera: every texel is a deliberate square.
cam_data=bpy.data.cameras.new('Cam');cam_data.type='ORTHO';cam_data.ortho_scale=10.0
cam=bpy.data.objects.new('Cam',cam_data);scene.collection.objects.link(cam)
cam.location=(0,0,14);cam.rotation_euler=(0,0,0);scene.camera=cam
bpy.ops.object.light_add(type='AREA',location=(-2,-3,9));key=bpy.context.object;key.data.energy=1100;key.data.size=7
scene.render.filepath=os.path.join(ROOT,'blender','tilled_soil_preview.png');bpy.ops.render.render(write_still=True)
# Low-resolution pixel-art tile, deliberately nearest-neighbour.
scene.render.resolution_x=64;scene.render.resolution_y=64
scene.render.filter_size=0.0
png=os.path.join(ROOT,'tilled_soil.png');scene.render.filepath=png;bpy.ops.render.render(write_still=True)
subprocess.run(['convert',png,'-filter','point','-resize','64x64',os.path.join(ROOT,'tilled_soil.bmp')],check=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT,'blender','tilled_soil.blend'))
print('wrote tilled soil')
