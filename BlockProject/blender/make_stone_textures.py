"""Author and render the Ring 4 masonry stone textures in Blender.

Run:
    blender -b --python blender/make_stone_textures.py

Each stone is rendered as a 64x64 orthographic material swatch.  The shader
combines base colour, grain/cracks, and bump so placed stone blocks do not look
like flat painted cubes.  The same texture is used by the item icon and the
placed-block texture.
"""
import bpy
import math
import os
import subprocess
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON_DIR = os.path.join(ROOT, "item_icons")
PREVIEW = os.path.join(ROOT, "blender", "stone_contact_sheet.png")
BLEND = os.path.join(ROOT, "blender", "stones.blend")
os.makedirs(ICON_DIR, exist_ok=True)

# id, name, base, dark, light, pattern, scale
STONES = [
    (119, "sandstone",   (214,190,138), (154,124,76),  (242,224,178), "bands",  5.0),
    (120, "limestone",   (216,210,188), (158,150,124), (242,238,218), "grain",  7.0),
    (121, "travertine",  (220,192,148), (154,124,84),  (244,222,180), "bands",  8.0),
    (122, "dolomite",    (218,188,180), (158,124,120), (244,218,208), "grain",  6.0),
    (123, "quartzite",   (204,206,200), (142,146,142), (240,242,236), "speckle",5.5),
    (124, "laterite",    (174,86,48),   (108,44,26),   (214,126,72),  "grain",  7.0),
    (125, "granite",     (142,142,136), (82,82,78),    (194,192,180), "speckle",9.0),
    (126, "basalt",      (60,62,64),    (26,28,30),    (92,96,98),    "grain",  8.0),
    (127, "slate",       (92,104,116),  (46,54,66),    (132,146,158), "bands",  10.0),
    (128, "shale",       (92,82,68),    (44,38,30),    (126,114,94),  "bands",  9.0),
    (129, "flint",       (58,66,74),    (24,28,34),    (92,102,110),  "grain",  6.0),
    (130, "obsidian",    (28,26,32),    (8,7,10),      (58,54,66),    "glass",  4.0),
    (131, "soapstone",   (126,138,128), (72,84,76),    (166,176,164), "grain",  6.0),
    (132, "serpentine",  (72,126,96),   (30,70,50),    (116,174,132), "veins",  7.0),
    (133, "gneiss",      (186,158,152), (116,88,88),   (226,206,198), "bands",  8.0),
    (134, "tuff",        (138,130,118), (78,72,66),    (180,172,158), "porous", 8.0),
    (135, "pumice",      (188,186,178), (126,124,118), (220,218,210), "porous", 10.0),
    (136, "marble",      (228,228,220), (158,162,160), (250,250,244), "veins",  5.0),
    (137, "conglomerate",(146,126,108), (78,62,52),    (194,174,148), "pebbles",7.0),
    (138, "breccia",     (164,112,92),  (88,52,44),    (206,152,122), "pebbles",6.0),
]

def clear_objects():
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
    tex = nt.nodes.new("ShaderNodeTexCoord")
    mapping = nt.nodes.new("ShaderNodeMapping")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")
    # base grain
    noise.noise_dimensions = '3D'
    noise.inputs['Scale'].default_value = scale
    noise.inputs['Detail'].default_value = 8.0
    noise.inputs['Roughness'].default_value = 0.65
    nt.links.new(tex.outputs['Generated'], mapping.inputs['Vector'])
    nt.links.new(mapping.outputs['Vector'], noise.inputs['Vector'])
    cr = ramp.color_ramp
    cr.elements[0].position = 0.20
    cr.elements[0].color = (*[v/255 for v in dark], 1)
    cr.elements[1].position = 0.80
    cr.elements[1].color = (*[v/255 for v in light], 1)
    mid = cr.elements.new(0.50)
    mid.color = (*[v/255 for v in base], 1)
    nt.links.new(noise.outputs['Fac'], ramp.inputs['Fac'])

    color_out = ramp.outputs['Color']
    height = noise.outputs['Fac']
    if pattern in ('bands', 'veins'):
        wave = nt.nodes.new("ShaderNodeTexWave")
        wave.wave_type = 'BANDS'
        wave.bands_direction = 'X'
        wave.inputs['Scale'].default_value = scale * 0.32
        wave.inputs['Distortion'].default_value = 8.0 if pattern == 'veins' else 3.0
        wave.inputs['Detail'].default_value = 6.0
        nt.links.new(mapping.outputs['Vector'], wave.inputs['Vector'])
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.blend_type = 'MULTIPLY'
        mix.inputs['Fac'].default_value = 0.48 if pattern == 'bands' else 0.62
        nt.links.new(color_out, mix.inputs['Color1'])
        nt.links.new(wave.outputs['Color'], mix.inputs['Color2'])
        color_out = mix.outputs['Color']
        height = wave.outputs['Fac']
    if pattern in ('veins', 'pebbles'):
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = 'DISTANCE_TO_EDGE'
        vor.distance = 'EUCLIDEAN'
        vor.inputs['Scale'].default_value = scale * 0.55
        nt.links.new(mapping.outputs['Vector'], vor.inputs['Vector'])
        crack = nt.nodes.new("ShaderNodeValToRGB")
        crack.color_ramp.elements[0].position = 0.0
        crack.color_ramp.elements[0].color = (0.08, 0.06, 0.05, 1)
        crack.color_ramp.elements[1].position = 0.10
        crack.color_ramp.elements[1].color = (1, 1, 1, 1)
        nt.links.new(vor.outputs['Distance'], crack.inputs['Fac'])
        mix2 = nt.nodes.new("ShaderNodeMixRGB")
        mix2.blend_type = 'MULTIPLY'
        mix2.inputs['Fac'].default_value = 0.45 if pattern == 'pebbles' else 0.28
        nt.links.new(color_out, mix2.inputs['Color1'])
        nt.links.new(crack.outputs['Color'], mix2.inputs['Color2'])
        color_out = mix2.outputs['Color']
    if pattern == 'porous':
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = 'F1'
        vor.distance = 'EUCLIDEAN'
        vor.inputs['Scale'].default_value = scale * 1.35
        nt.links.new(mapping.outputs['Vector'], vor.inputs['Vector'])
        hole = nt.nodes.new("ShaderNodeValToRGB")
        hole.color_ramp.elements[0].position = 0.0
        hole.color_ramp.elements[0].color = (0.12, 0.10, 0.08, 1)
        hole.color_ramp.elements[1].position = 0.18
        hole.color_ramp.elements[1].color = (1, 1, 1, 1)
        nt.links.new(vor.outputs['Distance'], hole.inputs['Fac'])
        mix3 = nt.nodes.new("ShaderNodeMixRGB")
        mix3.blend_type = 'MULTIPLY'
        mix3.inputs['Fac'].default_value = 0.36
        nt.links.new(color_out, mix3.inputs['Color1'])
        nt.links.new(hole.outputs['Color'], mix3.inputs['Color2'])
        color_out = mix3.outputs['Color']
        height = vor.outputs['Distance']
    nt.links.new(color_out, bsdf.inputs['Base Color'])
    bsdf.inputs['Roughness'].default_value = 0.12 if pattern == 'glass' else 0.82
    if pattern == 'glass':
        bsdf.inputs['Metallic'].default_value = 0.05
        if 'Coat Weight' in bsdf.inputs: bsdf.inputs['Coat Weight'].default_value = 0.5
        elif 'Clearcoat' in bsdf.inputs: bsdf.inputs['Clearcoat'].default_value = 0.5
    nt.links.new(height, bump.inputs['Height'])
    bump.inputs['Strength'].default_value = 0.28 if pattern != 'glass' else 0.08
    nt.links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat

def setup_scene():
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
    # plane fills the frame
    bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, 0, 0))
    plane = bpy.context.object
    plane.name = 'StoneTexturePlane'
    cam_data = bpy.data.cameras.new('StoneCam')
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = 2.0
    cam = bpy.data.objects.new('StoneCam', cam_data)
    scene.collection.objects.link(cam)
    cam.location = (0, 0, 4)
    cam.rotation_euler = (0, 0, 0)
    scene.camera = cam
    bpy.ops.object.light_add(type='AREA', location=(-2.5, -3.0, 4.0))
    light = bpy.context.object
    light.data.energy = 450
    light.data.size = 4.0
    return scene, plane

clear_objects()
scene, plane = setup_scene()
mats = []
for sid, name, base, dark, light, pattern, scale in STONES:
    mat = make_material(f"stone_{sid}_{name}", base, dark, light, pattern, scale)
    mats.append((sid, name, mat))

for i, (sid, name, mat) in enumerate(mats):
    plane.data.materials.clear()
    plane.data.materials.append(mat)
    scene.render.filepath = os.path.join(ICON_DIR, f"{sid}.png")
    bpy.ops.render.render(write_still=True)
    # Convert the opaque render to the 64x64 BMP used by the native app.
    subprocess.run(["convert", scene.render.filepath, "-background", "none",
                    "-gravity", "center", "-extent", "64x64",
                    os.path.join(ICON_DIR, f"{sid}.bmp")], check=False)
    print("stone", sid, name)

# contact sheet for quick review
subprocess.run(["montage"] + [os.path.join(ICON_DIR, f"{sid}.png") for sid, _, _ in mats]
               + ["-tile", "5x4", "-geometry", "128x128+4+4", PREVIEW], check=False)
bpy.ops.wm.save_as_mainfile(filepath=BLEND)
print("wrote", len(mats), "stone textures", PREVIEW, BLEND)
