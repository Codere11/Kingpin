"""Blender-authored horse preview: a detailed 3/4 view for approval.

This is a preview asset only. It is deliberately kept out of the game until
the shape and camera framing are accepted.
"""
import bpy, os, math
from mathutils import Vector

ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PNG=os.path.join(ROOT,'blender','horse_preview.png')
OUT_BLEND=os.path.join(ROOT,'blender','horse.blend')

# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------
def mat(name, rgb, rough=0.72, metallic=0.0):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*[v/255.0 for v in rgb],1.0)
    m.use_nodes=True
    bsdf=m.node_tree.nodes.get('Principled BSDF')
    if bsdf:
        bsdf.inputs['Base Color'].default_value=(*[v/255.0 for v in rgb],1.0)
        bsdf.inputs['Roughness'].default_value=rough
        bsdf.inputs['Metallic'].default_value=metallic
    return m

COAT=mat('Coat warm chestnut',(126,88,56))
COAT_L=mat('Coat lit chestnut',(164,120,76))
COAT_D=mat('Coat shadow',(92,62,42))
BELLY=mat('Muzzle and belly',(178,146,106))
MANE=mat('Mane charcoal',(49,34,26))
MANE_L=mat('Mane highlight',(78,54,38))
HOOF=mat('Hoof',(43,34,28))
SOCK=mat('White sock',(218,206,184))
SADDLE=mat('Saddle leather',(103,53,43))
BLANKET=mat('Saddle blanket',(138,76,58))
TRIM=mat('Saddle trim',(203,166,98))
EYE=mat('Eye',(18,13,10),0.28)
EYE_L=mat('Eye highlight',(255,244,220),0.2)
GROUND=mat('Ground',(72,82,60))
NOSTRIL=mat('Nostril',(28,19,14))

for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob,do_unlink=True)

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def sphere(name, loc, scale, material, segments=32, rings=20, smooth=True):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings,
                                         radius=1.0, location=loc)
    ob=bpy.context.object;ob.name=name;ob.scale=scale;ob.data.materials.append(material)
    if smooth:
        for p in ob.data.polygons:p.use_smooth=True
    return ob

def ico(name, loc, scale, material, subdiv=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdiv, radius=1.0, location=loc)
    ob=bpy.context.object;ob.name=name;ob.scale=scale;ob.data.materials.append(material)
    for p in ob.data.polygons:p.use_smooth=True
    return ob

def cyl_between(name, a, b, radius, material, vertices=20):
    a=Vector(a);b=Vector(b);v=b-a;mid=(a+b)*0.5
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=radius,depth=v.length,location=mid)
    ob=bpy.context.object;ob.name=name;ob.rotation_mode='QUATERNION'
    ob.rotation_quaternion=v.to_track_quat('Z','Y');ob.data.materials.append(material)
    for p in ob.data.polygons:p.use_smooth=True
    return ob

def box(name, loc, size, material, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0,location=loc)
    ob=bpy.context.object;ob.name=name;ob.scale=size;ob.data.materials.append(material)
    if bevel>0:
        m=ob.modifiers.new('soft bevel','BEVEL');m.width=bevel;m.segments=2
    return ob

def cone(name, loc, radius, depth, material, rot=(0,0,0)):
    bpy.ops.mesh.primitive_cone_add(vertices=24,radius1=radius,radius2=0,depth=depth,location=loc,rotation=rot)
    ob=bpy.context.object;ob.name=name;ob.data.materials.append(material)
    for p in ob.data.polygons:p.use_smooth=True
    return ob

def curve(name, points, bevel, material, taper=0.0):
    cu=bpy.data.curves.new(name,'CURVE');cu.dimensions='3D';cu.resolution_u=4
    cu.bevel_depth=bevel;cu.bevel_resolution=2;cu.use_fill_caps=True
    sp=cu.splines.new('BEZIER');sp.bezier_points.add(len(points)-1)
    for i,(p,r) in enumerate(points):
        bp=sp.bezier_points[i];bp.co=Vector(p);bp.radius=r
        bp.handle_left_type='AUTO';bp.handle_right_type='AUTO'
    ob=bpy.data.objects.new(name,cu);bpy.context.collection.objects.link(ob)
    ob.data.materials.append(material)
    return ob

# ---------------------------------------------------------------------------
# Body: chest, barrel, rump — overlapping smooth forms make a intentional
# stylised horse silhouette rather than a collection of disconnected blobs.
# ---------------------------------------------------------------------------
ico('barrel', (0,0,104), (43,24,29), COAT, 3)
sphere('chest', (31,0,104), (27,27,30), COAT)
sphere('rump', (-30,0,109), (31,27,28), COAT_L)
sphere('belly', (-2,0,91), (34,21,16), BELLY)
sphere('shoulder_l', (29,-17,107), (15,13,20), COAT_L)
sphere('shoulder_r', (29,17,107), (15,13,20), COAT_L)
sphere('haunch_l', (-31,-17,108), (18,16,21), COAT_L)
sphere('haunch_r', (-31,17,108), (18,16,21), COAT_L)

# subtle shoulder and flank light
sphere('flank_light_l', (-4,-23,108), (22,3,12), COAT_L)
sphere('flank_light_r', (-4,23,108), (22,3,12), COAT_L)

# ---------------------------------------------------------------------------
# Neck and head
# ---------------------------------------------------------------------------
# broad neck root and arched neck
sphere('neck_root', (44,0,125), (17,18,23), COAT)
sphere('neck', (58,0,151), (15,14,30), COAT)
sphere('neck_upper', (68,0,171), (13,12,20), COAT_L)
# head: skull, cheeks, long face
sphere('skull', (79,0,187), (15,13,13), COAT)
sphere('cheek_l', (82,-8,178), (10,8,11), COAT_L)
sphere('cheek_r', (82,8,178), (10,8,11), COAT_L)
sphere('face', (94,0,176), (18,8,9), COAT)
sphere('muzzle', (108,0,166), (11,7,7), BELLY)
sphere('nose', (116,0,164), (4,5,4), COAT_D)
# jaw
sphere('jaw', (91,0,166), (11,8,7), COAT_D)

# ears, cupped and angled
for side in (-1,1):
    cone('ear_%d'%side, (83,side*6,201), 4.2, 11, COAT,
         rot=(math.radians(8),math.radians(side*8),0))
    # inner ear
    cone('ear_inner_%d'%side, (83.4,side*6,200), 2.4, 7.5, MANE,
         rot=(math.radians(8),math.radians(side*8),0))
# eyes with highlights
for side in (-1,1):
    sphere('eye_%d'%side,(91,side*8.2,181),(2.4,1.3,2.1),EYE,20,12)
    sphere('eye_hi_%d'%side,(91.3,side*8.85,182),(0.6,0.35,0.55),EYE_L,16,8)
# nostrils
for side in (-1,1):
    sphere('nostril_%d'%side,(115,side*3.5,164),(1.6,1.0,1.3),NOSTRIL,16,10)
# mouth crease
curve('mouth', [((108,-3.0,158),(1.0)),((111,0,156.5),(1.0)),((115,3.0,157),(1.0))], .45, COAT_D)

# white blaze on the face
curve('blaze',[((83,0,194),(1.1)),((91,0,185),(1.2)),((100,0,174),(1.0)),((108,0,169),(0.65))],1.5,SOCK)

# ---------------------------------------------------------------------------
# Mane: a thick crest plus individual flowing locks
# ---------------------------------------------------------------------------
for i in range(16):
    t=i/15.0
    x=39+42*t; z=132+48*t
    side=1 if i%2 else -1
    curve('mane_lock_%02d'%i,
          [((x,side*3.8,z),(0.8)),((x-3,side*7.2,z+2),(1.5)),((x-8,side*8.4,z-3),(0.4))],
          1.2, MANE if i%3 else MANE_L)
# forelock between the ears
for i in range(4):
    t=i/3.0
    curve('forelock_%02d'%i,[((80+t*5,-2+t*2,199),(1.0)),((83+t*4,-4+t*4,194),(1.3)),((80+t*6,-2+t*7,187),(0.3))],1.0,MANE)

# ---------------------------------------------------------------------------
# Legs and hooves.  Front pair and rear pair, with joint spheres and socks.
# ---------------------------------------------------------------------------
def leg(name, top, knee, fet, side, front):
    # upper leg
    cyl_between(name+'_upper',top,knee,7.2 if front else 8.0,COAT,20)
    sphere(name+'_knee',knee,(6.0,6.0,6.5),COAT_L)
    # cannon
    cyl_between(name+'_cannon',knee,fet,4.8 if front else 5.2,COAT_D,18)
    # sock / fetlock
    sock_top=(fet[0],fet[1],fet[2]+2.0)
    cyl_between(name+'_sock',sock_top,(fet[0],fet[1],10.0),4.9,SOCK,18)
    sphere(name+'_fet',(fet[0],fet[1],10.0),(5.0,4.4,4.0),SOCK)
    # hoof
    box(name+'_hoof',(fet[0],fet[1],4.5),(7.0,8.0,5.0),HOOF,0.4)
    # small feathering
    for j in range(3):
        curve(name+'_feather%d'%j,[((fet[0]-2+j*2,fet[1],20),(0.6)),((fet[0]-3+j*3,fet[1]+side*(2+j),16),(0.8)),((fet[0]-4+j*3,fet[1]+side*(4+j),12),(0.2))],0.7,MANE)

# front legs should be slightly straighter; rear legs angled at hock
leg('front_l',(32,-17,108),(35,-18,58),(38,-18,20),-1,True)
leg('front_r',(32,17,108),(35,18,58),(38,18,20),1,True)
leg('rear_l',(-32,-18,110),(-39,-19,62),(-35,-18,20),-1,False)
leg('rear_r',(-32,18,110),(-39,19,62),(-35,18,20),1,False)

# ---------------------------------------------------------------------------
# Tail: flowing long strands, dock at the rump
# ---------------------------------------------------------------------------
sphere('dock',(-60,0,122),(9,7,8),MANE)
for i in range(11):
    side=(i%3-1)*2.8
    x=-64-i*0.8;y=side*1.4;z=121-i*7.3
    curve('tail_%02d'%i,
          [((x,y,z),(0.5)),((x-12-i*.7,y+side,z-3),(1.5)),((x-20-i*1.1,y+side*1.4,z-12),(0.9)),((x-25-i*1.6,y+side*1.8,z-26),(0.25))],
          1.35,MANE if i%3 else MANE_L)

# ---------------------------------------------------------------------------
# Saddle, blanket, girth and stirrups
# ---------------------------------------------------------------------------
box('blanket',(-4,0,134),(31,27,1.7),BLANKET,1.8)
box('saddle_seat',(-4,0,140),(20,19,7.5),SADDLE,3.0)
box('saddle_pommel',(8,0,145),(4.5,12,8),SADDLE,1.4)
box('saddle_cantle',(-16,0,143),(3.5,14,7),SADDLE,1.2)
# girth around the barrel
curve('girth',[((-3,-27,124),(1.2)),((-3,-27,102),(1.5)),((-3,-18,91),(1.4))],2.4,SADDLE)
curve('girth2',[((-3,27,124),(1.2)),((-3,27,102),(1.5)),((-3,18,91),(1.4))],2.4,SADDLE)
# blanker trim
for side in (-1,1):
    curve('blanket_trim_%d'%side,[((-26,side*26,132),(0.5)),((-4,side*27,132),(0.5)),((20,side*26,132),(0.5))],1.0,TRIM)
# stirrup straps
curve('stirrup_l',[((-2,-25,135),(1.0)),((-2,-31,115),(1.0)),((-2,-29,94),(1.0))],1.0,SADDLE)
curve('stirrup_r',[((-2,25,135),(1.0)),((-2,31,115),(1.0)),((-2,29,94),(1.0))],1.0,SADDLE)
for side in (-1,1):
    box('stirrup_%d'%side,(-2,side*30,90),(5,8,2),TRIM,0.5)
# reins from the bit to the pommel
for side in (-1,1):
    curve('rein_%d'%side,[((111,side*4,163),(0.5)),((80,side*15,150),(0.7)),((15,side*12,147),(0.8)),((7,side*7,145),(0.4))],0.55,SADDLE)

# ---------------------------------------------------------------------------
# Ground and small contact shadows
# ---------------------------------------------------------------------------
box('ground',(0,0,-2),(160,110,2),GROUND,0)
for side in (-1,1):
    sphere('shadow_f%d'%side,(38,side*18,1.2),(10,7,1.4),GROUND,16,8)
    sphere('shadow_r%d'%side,(-35,side*18,1.2),(11,8,1.4),GROUND,16,8)

# ---------------------------------------------------------------------------
# Lighting/camera.  A three-quarter front-left portrait shows the head, chest,
# saddle, all four legs and the tail without cropping.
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
scene.render.resolution_x=1200
scene.render.resolution_y=800
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.view_settings.view_transform='Standard'

cam_data=bpy.data.cameras.new('HorseCam')
cam_data.type='ORTHO'
cam_data.ortho_scale=300.0
cam=bpy.data.objects.new('HorseCam',cam_data)
scene.collection.objects.link(cam)
target=Vector((0,0,105))
cam.location=Vector((300,-380,190))
cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
scene.camera=cam

# Workbench ignores actual lights, but keeping them makes the blend useful
# for a later Eevee/Cycles pass.
bpy.ops.object.light_add(type='AREA',location=(160,-220,300))
key=bpy.context.object;key.data.energy=1500;key.data.size=120
bpy.ops.object.light_add(type='AREA',location=(-220,-120,180))
fill=bpy.context.object;fill.data.energy=700;fill.data.size=150
bpy.ops.object.light_add(type='AREA',location=(20,240,220))
rim=bpy.context.object;rim.data.energy=1100;rim.data.size=100

scene.render.filepath=OUT_PNG
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
print('horse preview:',OUT_PNG)
