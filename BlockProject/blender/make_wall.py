"""Builds ~/Documents/wall.blend: a low-poly wooden palisade wall segment,
roughly 1 block wide (2 Blender units) x 2 blocks tall (4 units), thin depth.
Run: blender -b --python blender/make_wall.py
"""
import bpy, os, math, random
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(17)

def mat(name, rgb):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get('Principled BSDF')
    if bsdf:
        bsdf.inputs['Base Color'].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
        bsdf.inputs['Roughness'].default_value = 0.9
    m.diffuse_color = (rgb[0], rgb[1], rgb[2], 1.0)
    return m

wood = [mat('WallWood1', (0.32,0.19,0.09)),
        mat('WallWood2', (0.39,0.24,0.12)),
        mat('WallWood3', (0.27,0.16,0.08)),
        mat('WallBeam',   (0.23,0.13,0.06))]

def cube(name, loc, scale, material, rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
    ob = bpy.context.object
    ob.name = name
    ob.scale = scale
    ob.rotation_euler = rot
    ob.data.materials.append(material)
    return ob

# Vertical palisade stakes across X (width 2.0), depth ~0.36, heights ~3.0-3.35
xs = [-0.85, -0.51, -0.17, 0.17, 0.51, 0.85]
hs = [3.05, 3.30, 3.12, 3.36, 3.08, 3.26]
parts = []
for i, (x, h) in enumerate(zip(xs, hs)):
    y = (i % 2 - 0.5) * 0.05
    st = cube(f'Stake{i}', (x, y, h*0.5), (0.32, 0.36, h), wood[i % 3],
              rot=(0, 0, (i % 3 - 1) * 0.045))
    parts.append(st)
    # pyramidal sharpened top
    bpy.ops.mesh.primitive_cone_add(vertices=4, radius1=0.235, depth=0.46,
                                    location=(x, y, h + 0.21),
                                    rotation=(0, 0, math.pi/4 + (i % 3 - 1) * 0.045))
    tip = bpy.context.object
    tip.name = f'Tip{i}'
    tip.scale = (1.0, 1.12, 1.0)
    tip.data.materials.append(wood[i % 3])
    parts.append(tip)

# Horizontal binding beams behind the stakes (towards -Y = inside/back)
parts.append(cube('BeamLow', (0.0, -0.24, 0.62), (1.98, 0.16, 0.22), wood[3]))
parts.append(cube('BeamHigh', (0.0, -0.24, 2.55), (1.98, 0.16, 0.22), wood[3]))
# Short vertical braces on the back
parts.append(cube('BraceL', (-0.72, -0.30, 1.55), (0.18, 0.14, 2.2), wood[3], rot=(0, 0.08, 0)))
parts.append(cube('BraceR', ( 0.72, -0.30, 1.55), (0.18, 0.14, 2.2), wood[3], rot=(0, -0.08, 0)))

# Join everything into one object for clean export
for ob in bpy.context.selected_objects:
    ob.select_set(False)
for ob in parts:
    ob.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
wall = bpy.context.object
wall.name = 'Wall'
# apply transforms so mesh sits in world coordinates
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.expanduser('~/Documents/wall.blend'))
print('saved wall.blend', len(wall.data.vertices), 'verts')
