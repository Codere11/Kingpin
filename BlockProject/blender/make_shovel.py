"""A real spade shovel authored in Blender and rendered for the hand."""
import bpy, os, math, subprocess
from mathutils import Vector, Euler
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for ob in list(bpy.data.objects): bpy.data.objects.remove(ob,do_unlink=True)
scene=bpy.context.scene
scene.render.engine='BLENDER_WORKBENCH'
scene.display.shading.light='STUDIO';scene.display.shading.color_type='MATERIAL'
scene.display.shading.show_shadows=True;scene.display.shading.show_cavity=True
scene.render.film_transparent=True
mats={}
def mat(rgb):
    if rgb not in mats:
        m=bpy.data.materials.new('sh_%02x%02x%02x'%rgb);m.diffuse_color=(*[v/255 for v in rgb],1);mats[rgb]=m
    return mats[rgb]
def bevel(o,w=.035):
    b=o.modifiers.new('bev','BEVEL');b.width=w;b.segments=2
def cube(loc,scale,rgb,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object;o.scale=scale;o.rotation_euler=Euler(rot);o.data.materials.append(mat(rgb));bevel(o)
    return o
# Long wooden handle with a D-grip, socket and broad steel spade point.
bpy.ops.mesh.primitive_cylinder_add(vertices=10,radius=.105,depth=3.7,location=(0,0,2.15))
h=bpy.context.object;h.data.materials.append(mat((142,96,48)));bevel(h,.025)
cube((0,0,4.05),(.42,.25,.42),(98,64,34))
cube((0,0,4.35),(.52,.24,.16),(184,128,66))
cube((0,0,-.35),(.24,.20,.55),(84,94,106))
# Custom extruded spade blade: broad shoulders, tapered rounded point.
profile=[(-.85,.36),(.85,.36),(.95,-.25),(.62,-.82),(0,-1.16),(-.62,-.82),(-.95,-.25)]
y=0.085
verts=[]
for yy in (-y,y):
    for x,z in profile: verts.append((x,yy,z))
nv=len(profile)
faces=[]
for i in range(nv):
    j=(i+1)%nv
    faces.append((i,j,nv+j,nv+i))
faces.append(tuple(range(nv)))
faces.append(tuple(range(nv,nv*2)))
me=bpy.data.meshes.new('spade_blade');me.from_pydata(verts,[],faces);me.update()
o=bpy.data.objects.new('spade_blade',me);scene.collection.objects.link(o);o.data.materials.append(mat((168,184,198)));bevel(o,.055)
# cutting edge as a thin bright lip
edge=[(-.82,-.30),(.82,-.30),(.58,-.78),(0,-1.08),(-.58,-.78)]
verts=[];y=.11
for yy in (-y,y):
    for x,z in edge: verts.append((x,yy,z))
faces=[]
for i in range(len(edge)):
    j=(i+1)%len(edge);faces.append((i,j,len(edge)+j,len(edge)+i))
faces.append(tuple(range(len(edge))));faces.append(tuple(range(len(edge),2*len(edge))))
me=bpy.data.meshes.new('spade_edge');me.from_pydata(verts,[],faces);me.update()
e=bpy.data.objects.new('spade_edge',me);scene.collection.objects.link(e);e.data.materials.append(mat((238,244,250)));bevel(e,.025)
# rivet
cube((0,.13,-.35),(.10,.08,.10),(210,218,226))
bpy.ops.object.light_add(type='AREA',location=(-5,-8,8));key=bpy.context.object;key.data.energy=900;key.data.size=8
cam_data=bpy.data.cameras.new('Cam');cam_data.type='ORTHO';cam_data.ortho_scale=5.7
cam=bpy.data.objects.new('Cam',cam_data);scene.collection.objects.link(cam)
target=Vector((0,0,1.6));cam.location=Vector((5,-8,5));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.camera=cam
scene.render.resolution_x=700;scene.render.resolution_y=700;scene.render.filepath=os.path.join(ROOT,'blender','shovel_preview.png');bpy.ops.render.render(write_still=True)
scene.render.resolution_x=512;scene.render.resolution_y=512;held=os.path.join(ROOT,'shovel_held.png');scene.render.filepath=held;bpy.ops.render.render(write_still=True)
scene.render.resolution_x=64;scene.render.resolution_y=64;icon=os.path.join(ROOT,'item_icons','45.png');scene.render.filepath=icon;bpy.ops.render.render(write_still=True)
subprocess.run(['convert',held,'-background','none','-gravity','center','-extent','512x512',os.path.join(ROOT,'shovel_held.bmp')],check=False)
subprocess.run(['convert',icon,'-background','none','-gravity','center','-extent','64x64',os.path.join(ROOT,'item_icons','45.bmp')],check=False)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT,'blender','shovel.blend'))
print('wrote shovel')
