"""Author and render the Ring 4 clay biome textures in Blender.

Run:
    blender -b --python blender/make_clay_textures.py

Clay is deliberately matte and soft: fine grain, broad mottling, a little
surface irregularity, and only very subtle cracking.  The palette matches the
C++ ClayDef table and the item/block palette.
"""
import bpy
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON_DIR = os.path.join(ROOT, "item_icons")
PREVIEW = os.path.join(ROOT, "blender", "clay_contact_sheet.png")
BLEND = os.path.join(ROOT, "blender", "clays.blend")
os.makedirs(ICON_DIR, exist_ok=True)

CLAYS = [
    (140, "terracotta",   (190,92,54),  (132,56,32),  (222,136,86), "grain", 6.0),
    (141, "red",          (166,60,44),  (108,34,28),  (204,96,70),  "grain", 6.5),
    (142, "rust",         (164,84,50),  (108,48,30),  (210,126,76), "grain", 6.0),
    (143, "ochre",        (196,154,58), (138,102,30), (230,192,94), "speckle",7.0),
    (144, "peach",        (224,154,118),(166,100,72), (244,190,154),"smooth",6.0),
    (145, "chocolate",    (112,72,50),  (66,40,28),   (154,106,72), "grain", 6.0),
    (146, "umber",        (92,62,44),   (52,34,24),   (130,92,64),  "grain", 6.5),
    (147, "buff",         (216,194,142),(154,132,88), (242,226,180),"grain", 7.0),
    (148, "cream",        (230,216,186),(168,154,124),(250,242,220),"smooth",7.0),
    (149, "kaolin",       (236,234,224),(174,170,158),(252,252,246),"smooth",7.5),
    (150, "sand",         (208,186,142),(146,126,88), (236,218,178),"grain", 7.0),
    (151, "grey",         (154,152,144),(96,94,88),   (194,192,182),"grain", 6.0),
    (152, "slate",        (104,112,126),(60,66,78),   (146,154,166),"grain", 6.0),
    (153, "blue",         (102,126,152),(58,76,100),  (146,172,196),"smooth",6.0),
    (154, "sage",         (144,158,132),(88,104,80),  (184,198,168),"grain", 6.5),
    (155, "olive",        (126,132,84), (76,82,48),   (166,174,116),"grain", 6.5),
    (156, "lavender",     (176,158,194),(120,102,142),(210,194,224),"smooth",6.0),
    (157, "rose",         (198,150,154),(138,96,102), (230,188,190),"smooth",6.0),
    (158, "graphite",     (86,84,84),   (44,42,42),   (126,122,122),"grain", 6.5),
    (159, "black",        (48,44,42),   (20,18,18),   (82,76,72),   "grain", 6.0),
]

def clear():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for mat in list(bpy.data.materials):
        bpy.data.materials.remove(mat)

def make_material(name, base, dark, light, pattern, scale):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    coord = nt.nodes.new("ShaderNodeTexCoord")
    mapping = nt.nodes.new("ShaderNodeMapping")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")
    noise.inputs['Scale'].default_value = scale
    noise.inputs['Detail'].default_value = 5.0
    noise.inputs['Roughness'].default_value = 0.55
    nt.links.new(coord.outputs['Generated'], mapping.inputs['Vector'])
    nt.links.new(mapping.outputs['Vector'], noise.inputs['Vector'])
    cr = ramp.color_ramp
    cr.elements[0].position = 0.22
    cr.elements[0].color = (*[v/255 for v in dark], 1)
    cr.elements[1].position = 0.78
    cr.elements[1].color = (*[v/255 for v in light], 1)
    mid = cr.elements.new(0.50)
    mid.color = (*[v/255 for v in base], 1)
    nt.links.new(noise.outputs['Fac'], ramp.inputs['Fac'])
    color_out = ramp.outputs['Color']
    height = noise.outputs['Fac']
    if pattern == 'speckle':
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = 'F1'
        vor.inputs['Scale'].default_value = scale * 1.6
        nt.links.new(mapping.outputs['Vector'], vor.inputs['Vector'])
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.blend_type = 'MULTIPLY'
        mix.inputs['Fac'].default_value = 0.18
        nt.links.new(color_out, mix.inputs['Color1'])
        nt.links.new(vor.outputs['Color'], mix.inputs['Color2'])
        color_out = mix.outputs['Color']
        height = vor.outputs['Distance']
    if pattern == 'grain':
        # Very restrained surface cracks: clay should look soft, not rocky.
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = 'DISTANCE_TO_EDGE'
        vor.inputs['Scale'].default_value = scale * 0.28
        nt.links.new(mapping.outputs['Vector'], vor.inputs['Vector'])
        crack = nt.nodes.new("ShaderNodeValToRGB")
        crack.color_ramp.elements[0].position = 0.0
        crack.color_ramp.elements[0].color = (0.40, 0.34, 0.30, 1)
        crack.color_ramp.elements[1].position = 0.04
        crack.color_ramp.elements[1].color = (1, 1, 1, 1)
        nt.links.new(vor.outputs['Distance'], crack.inputs['Fac'])
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.blend_type = 'MULTIPLY'
        mix.inputs['Fac'].default_value = 0.12
        nt.links.new(color_out, mix.inputs['Color1'])
        nt.links.new(crack.outputs['Color'], mix.inputs['Color2'])
        color_out = mix.outputs['Color']
    nt.links.new(color_out, bsdf.inputs['Base Color'])
    bsdf.inputs['Roughness'].default_value = 0.93
    nt.links.new(height, bump.inputs['Height'])
    bump.inputs['Strength'].default_value = 0.09
    nt.links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat

clear()
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.device = 'CPU'
scene.cycles.samples = 16
scene.cycles.use_denoising = False
scene.render.resolution_x = 64
scene.render.resolution_y = 64
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.film_transparent = False
scene.view_settings.view_transform = 'Standard'
scene.view_settings.look = 'None'
scene.world.color = (0.025, 0.025, 0.03)
bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, 0, 0))
plane = bpy.context.object
plane.name = 'ClayTexturePlane'
cam_data = bpy.data.cameras.new('ClayCam')
cam_data.type = 'ORTHO'
cam_data.ortho_scale = 2.0
cam = bpy.data.objects.new('ClayCam', cam_data)
scene.collection.objects.link(cam)
cam.location = (0, 0, 4)
cam.rotation_euler = (0, 0, 0)
scene.camera = cam
bpy.ops.object.light_add(type='AREA', location=(-2.5, -3.0, 4.0))
light = bpy.context.object
light.data.energy = 390
light.data.size = 4.0

mats = []
for cid, name, base, dark, light, pattern, scale in CLAYS:
    mat = make_material(f"clay_{cid}_{name}", base, dark, light, pattern, scale)
    mats.append((cid, name, mat))
    plane.data.materials.clear()
    plane.data.materials.append(mat)
    scene.render.filepath = os.path.join(ICON_DIR, f"{cid}.png")
    bpy.ops.render.render(write_still=True)
    subprocess.run(["convert", scene.render.filepath, "-background", "none",
                    "-gravity", "center", "-extent", "64x64",
                    os.path.join(ICON_DIR, f"{cid}.bmp")], check=False)
    print("clay", cid, name)

subprocess.run(["montage"] + [os.path.join(ICON_DIR, f"{cid}.png") for cid, _, _ in mats]
               + ["-tile", "5x4", "-geometry", "128x128+4+4", PREVIEW], check=False)
bpy.ops.wm.save_as_mainfile(filepath=BLEND)
print("wrote", len(mats), "clay textures", PREVIEW, BLEND)
