"""Author the native pickaxe icon in Blender."""
import bpy, os, subprocess
from mathutils import Vector, Euler

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO'
scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True
scene.display.shading.show_cavity=True
scene.render.film_transparent=True
mats={}
def mat(rgb):
    if rgb not in mats:
        m=bpy.data.materials.new('pick_%02x%02x%02x'%rgb);m.diffuse_color=(*[v/255 for v in rgb],1);mats[rgb]=m
    return mats[rgb]
def cube(loc,scale,rgb,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.rotation_euler=Euler(rot);o.data.materials.append(mat(rgb))
    b=o.modifiers.new('bev','BEVEL');b.width=.018;b.segments=1
    return o
# Handle and wrapped grip.
cube((0,0,0),(.13,.13,2.2),(132,86,46),rot=(0,0.28,0))
cube((0,0,-0.72),(.17,.17,.65),(72,44,28),rot=(0,0.28,0))
cube((0,0,-0.7),(.18,.18,.10),(202,164,92),rot=(0,0.28,0))
# Steel pick head: center eye, curved arms and bright tips.
cube((0,0,1.08),(.31,.22,.24),(116,126,138),rot=(0,0.28,0))
cube((-.62,0,1.17),(.72,.15,.16),(178,190,202),rot=(0,0.28,0.28))
cube((.62,0,1.17),(.72,.15,.16),(178,190,202),rot=(0,0.28,-0.28))
cube((-1.12,0,1.36),(.18,.13,.13),(235,242,250),rot=(0,0.28,0.28))
cube((1.12,0,1.36),(.18,.13,.13),(235,242,250),rot=(0,0.28,-0.28))
bpy.ops.object.light_add(type='AREA',location=(-5,-8,7));key=bpy.context.object;key.data.energy=800;key.data.size=7
cam_data=bpy.data.cameras.new('Cam');cam_data.type='ORTHO';cam_data.ortho_scale=3.4
cam=bpy.data.objects.new('Cam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,.5));cam.location=Vector((4,-7,4));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
scene.render.resolution_x=512;scene.render.resolution_y=512;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.filepath=os.path.join(ROOT,'blender','pickaxe_preview.png');bpy.ops.render.render(write_still=True)
scene.render.resolution_x=64;scene.render.resolution_y=64;scene.render.filepath=os.path.join(ROOT,'item_icons','139.png');bpy.ops.render.render(write_still=True)
subprocess.run(['convert',os.path.join(ROOT,'item_icons','139.png'),'-background','none','-gravity','center','-extent','64x64',os.path.join(ROOT,'item_icons','139.bmp')],check=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT,'blender','pickaxe.blend'))
print('wrote pickaxe')
