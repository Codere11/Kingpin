"""Renders the new ~/Documents/pickaxe.blend into the 64x64 item icon
(item_icons/139.bmp) and a 512x512 preview (blender/pickaxe_preview.png).

The pickaxe stands upright (handle along Z, broad double-pointed head plate
in XY), so the camera sits slightly above and to the side to show the broad
pick face, rolled so the tool reads as a held pickaxe (handle diagonal,
head across the top).
"""
import bpy, os, subprocess, math
from mathutils import Vector, Matrix

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.expanduser('~/Documents/pickaxe.blend')
bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene

# Workbench renderer with the blend's material colours.
for mat in bpy.data.materials:
    if mat.use_nodes:
        for n in mat.node_tree.nodes:
            if n.type == 'BSDF_PRINCIPLED':
                c = n.inputs['Base Color'].default_value
                mat.diffuse_color = (c[0], c[1], c[2], 1.0)

scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light = 'STUDIO'
scene.display.shading.color_type = 'MATERIAL'
scene.display.shading.show_shadows = True
scene.display.shading.show_cavity = True
scene.render.film_transparent = True

# Remove cameras/lights from the blend and place our own icon camera.
for ob in list(bpy.data.objects):
    if ob.type in ('CAMERA', 'LIGHT'):
        bpy.data.objects.remove(ob, do_unlink=True)
bpy.ops.object.light_add(type='AREA', location=(-5, -8, 7))
key = bpy.context.object
key.data.energy = 800
key.data.size = 7

cam_data = bpy.data.cameras.new('IconCam')
cam_data.type = 'ORTHO'
cam_data.ortho_scale = 5.5
cam = bpy.data.objects.new('IconCam', cam_data)
scene.collection.objects.link(cam)
target = Vector((0.0, 0.0, 1.85))
loc = Vector((6.2, -2.2, 6.2))
q = (target - loc).to_track_quat('-Z', 'Y')
# Roll the camera so the handle is diagonal like a held tool icon.
cam.matrix_world = Matrix.Translation(loc) @ q.to_matrix().to_4x4() @ Matrix.Rotation(math.radians(-32.0), 4, 'Z')
scene.camera = cam

scene.render.resolution_x = 512
scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = os.path.join(ROOT, 'blender', 'pickaxe_preview.png')
bpy.ops.render.render(write_still=True)

scene.render.resolution_x = 64
scene.render.resolution_y = 64
scene.render.filepath = os.path.join(ROOT, 'item_icons', '139.png')
bpy.ops.render.render(write_still=True)
subprocess.run(['convert', os.path.join(ROOT, 'item_icons', '139.png'),
                '-background', 'none', '-gravity', 'center', '-extent', '64x64',
                os.path.join(ROOT, 'item_icons', '139.bmp')], check=False)
print('wrote pickaxe icon 139.bmp')
