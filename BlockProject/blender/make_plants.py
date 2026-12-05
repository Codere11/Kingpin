"""Author the wild-plant voxel set in Blender and export it for the C++ app.

Run headless:
    blender -b --python blender/make_plants.py

The script builds actual voxel cube objects (one cube per visible voxel), saves
plants.blend for further editing, renders a contact sheet, and writes
plants_assets.hpp for the native renderer.
"""
import bpy
import math
import os
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H = os.path.join(ROOT, "plants_assets.hpp")
OUT_BLEND = os.path.join(ROOT, "blender", "plants.blend")
OUT_PNG = os.path.join(ROOT, "blender", "plant_contact_sheet.png")

GREEN_D = (42, 86, 42)
GREEN = (62, 122, 52)
GREEN_L = (92, 158, 66)
GOLD_D = (176, 128, 34)
GOLD = (218, 176, 58)
GOLD_L = (246, 214, 94)
BROWN = (98, 64, 34)
BROWN_L = (150, 104, 60)
CREAM = (226, 214, 178)
RED = (174, 42, 42)
RED_L = (236, 92, 74)
WHITE = (242, 238, 218)
PURPLE = (148, 82, 184)
PURPLE_L = (198, 132, 224)
PINK = (224, 108, 136)
PINK_L = (246, 164, 174)
BLUE = (82, 134, 142)
YELLOW = (244, 206, 58)
CACTUS = (58, 138, 70)
CACTUS_L = (92, 174, 92)

MODELS = {}

def reset():
    MODELS.clear()

def add(kind, x, y, z, col):
    MODELS.setdefault(kind, {})[(int(x), int(y), int(z))] = col

def column(kind, x, y, z0, z1, col):
    for z in range(z0, z1 + 1):
        add(kind, x, y, z, col)

def leaf(kind, x, y, z, dx, dy, col):
    add(kind, x, y, z, col)
    add(kind, x + dx, y, z, col)
    add(kind, x + dx * 2, y + dy, z, col)

def build():
    reset()

    # 0 wheat: exactly three separate yellow stalks with tiny top awns.
    WY_D=(154,104,22); WY=(206,150,38); WY_M=(234,184,58)
    WY_L=(252,212,88); WY_X=(255,238,150)
    for sx, height in ((-2, 10), (0, 13), (2, 8)):
        # One voxel-wide separate stem.  Nothing joins the three stems.
        for z in range(0, height + 1):
            add(0, sx, 0, z, WY if z % 4 else WY_D)
        # Tiny sticks/branches sticking out of the top.
        add(0, sx - 1, 0, height + 1, WY_L)
        add(0, sx + 1, 0, height + 1, WY_L)
        add(0, sx, 0, height + 1, WY_X)
        add(0, sx, 1, height + 1, WY_M)
        add(0, sx, -1, height + 1, WY_M)
        add(0, sx, 0, height + 2, WY_X)
        add(0, sx - 1, 0, height + 2, WY_M)
        add(0, sx + 1, 0, height + 2, WY_M)

    # 1 tobacco: one strong stalk and unmistakable wide, veined leaves.
    TB_D=(26,82,38); TB=(46,128,52); TB_L=(86,178,70); TB_X=(126,214,96)
    TB_V=(176,238,132); TP_D=(156,44,98); TP=(220,88,138); TP_L=(255,154,190)
    for z in range(0, 12):
        add(1, 0, 0, z, TB_D if z % 4 == 0 else TB)
        if z % 3 == 0:
            add(1, 0, 1, z, TB_L)
    # broad paired leaves; each row is a solid leaf slab, not floating dots
    for z, side in ((2, -1), (5, 1), (8, -1), (10, 1)):
        for d in (1, 2, 3, 4):
            for y in (-1, 0, 1):
                if d == 4 and y != 0:
                    continue
                add(1, side * d, y, z, TB_L if y else TB)
            add(1, side * d, 0, z, TB_V)
            add(1, side * d, 0, z + 1, TB_X)
            if d <= 3:
                add(1, side * d, 0, z - 1, TB_D)
        # leaf tip curls up and outward, still attached
        add(1, side * 4, 0, z + 1, TB_X)
        add(1, side * 5, 0, z + 1, TB_L)
        add(1, side * 5, 0, z, TB)
    # second axis creates the full broad tobacco silhouette
    for z, side in ((4, -1), (7, 1)):
        for d in (1, 2, 3):
            for x in (-1, 0, 1):
                add(1, x, side * d, z, TB_L if x else TB)
            add(1, 0, side * d, z, TB_V)
            add(1, 0, side * d, z + 1, TB_X)
    # crown of tobacco flowers
    for x, y in ((-1, 0), (1, 0), (0, -1), (0, 1), (0, 0)):
        add(1, x, y, 12, TP)
    for x, y in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
        add(1, x, y, 12, TP_D)
    add(1, 0, 0, 13, TP_L)
    add(1, 0, 0, 14, TP)

    # 2 red berry bush: dense low green mass with hanging red fruit.
    for x in range(-2, 3):
        for y in range(-2, 3):
            if abs(x) + abs(y) <= 3:
                add(2, x, y, 1, GREEN)
                add(2, x, y, 2, GREEN_D if (x + y) % 2 else GREEN_L)
    for x, y, z in ((-2, 0, 2), (2, 0, 2), (0, -2, 2), (0, 2, 2),
                    (-1, -1, 3), (1, 1, 3), (1, -1, 1), (-1, 1, 1)):
        add(2, x, y, z, RED)
        add(2, x, y, z + 1, RED_L)

    # 3 mushroom: cream stalk, broad red cap, cream spots.
    column(3, 0, 0, 0, 4, CREAM)
    for x in range(-3, 4):
        for y in range(-3, 4):
            d = abs(x) + abs(y)
            if d <= 3:
                add(3, x, y, 4, RED if d < 3 else RED_L)
            if d <= 2:
                add(3, x, y, 5, RED)
    for x, y in ((-2, 0), (2, 0), (0, -2), (0, 2), (-1, -1), (1, 1)):
        add(3, x, y, 5, CREAM)
    add(3, 0, 0, 6, RED_L)

    # 4 cactus: ribbed column, two arms, golden spines.
    for z in range(0, 10):
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            add(4, x, y, z, CACTUS if (x + y) % 2 else CACTUS_L)
    for z in range(4, 8):
        add(4, -1, 0, z, CACTUS)
        add(4, -2, 0, z, CACTUS_L)
    for z in range(5, 9):
        add(4, 2, 1, z, CACTUS)
        add(4, 3, 1, z, CACTUS_L)
    for z in (3, 6, 9):
        add(4, -2, 0, z, (224, 204, 116))
        add(4, 3, 1, z, (224, 204, 116))

    # 5 agave: a low radial rosette with stiff blue-green leaves.
    for x, y in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
        add(5, x, y, 1, GREEN_D)
        add(5, x, y, 2, GREEN)
    for d in range(1, 6):
        for x, y in ((d, 0), (-d, 0), (0, d), (0, -d),
                     (d // 2, d // 2), (-d // 2, d // 2),
                     (d // 2, -d // 2), (-d // 2, -d // 2)):
            add(5, x, y, max(1, 3 - d // 2), GREEN_L if d < 4 else GREEN)
    add(5, 0, 0, 3, GREEN_L)
    add(5, 0, 0, 4, (112, 164, 104))

    # 6 cotton: green bush with five fluffy bolls.
    for x in range(-2, 3):
        for y in range(-2, 3):
            if abs(x) + abs(y) <= 3:
                add(6, x, y, 1, GREEN)
                add(6, x, y, 2, GREEN_D if (x + y) % 2 else GREEN_L)
    for x, y, z in ((-2, 0, 3), (2, 0, 3), (0, -2, 3), (0, 2, 3), (0, 0, 4)):
        add(6, x, y, z, WHITE)
        add(6, x, y, z + 1, (252, 250, 238))
        add(6, x, y, z, CREAM)

    # 7 chili: bush and hanging red peppers.
    column(7, 0, 0, 0, 3, BROWN)
    for x in range(-2, 3):
        for y in range(-2, 3):
            if abs(x) + abs(y) <= 3:
                add(7, x, y, 3, GREEN)
                add(7, x, y, 4, GREEN_L if (x + y) % 2 else GREEN)
    for x, y in ((-2, 0), (2, 0), (-1, -1), (1, 1)):
        add(7, x, y, 2, RED)
        add(7, x, y, 1, RED_L)

    # 8 hardberry: dark metal bush and small hard red berries.
    for x in range(-2, 3):
        for y in range(-2, 3):
            if abs(x) + abs(y) <= 3:
                add(8, x, y, 1, (42, 72, 50))
                add(8, x, y, 2, (54, 88, 58) if (x + y) % 2 else (34, 62, 48))
    for x, y, z in ((-2, 1, 2), (2, -1, 2), (-1, -2, 2), (1, 2, 2), (0, 0, 3)):
        add(8, x, y, z, (174, 42, 68))
        add(8, x, y, z + 1, (214, 76, 92))

    # 9 pipeleaf: broad leaves and a purple smoking flower.
    column(9, 0, 0, 0, 8, GREEN_D)
    for z, side in ((3, -1), (5, 1), (7, -1)):
        for d in (1, 2, 3):
            add(9, side * d, 0, z, GREEN if d < 3 else GREEN_L)
            add(9, side * d, 1, z, GREEN_D)
    for x, y in ((-1, 0), (1, 0), (0, -1), (0, 1), (0, 0)):
        add(9, x, y, 9, PURPLE)
    add(9, 0, 0, 10, PURPLE_L)
    add(9, 0, 0, 11, PURPLE)

    # 10 wild banana: broad leaves, stem and a yellow bunch.
    column(10, 0, 0, 0, 7, GREEN_D)
    for z in (5, 7):
        for d in (1, 2, 3, 4):
            add(10, d, 0, z + d // 2, GREEN_L)
            add(10, -d, 0, z + d // 2, GREEN)
            add(10, 0, d, z + d // 2, GREEN_L)
            add(10, 0, -d, z + d // 2, GREEN)
    for x, y, z in ((-1, 0, 4), (1, 0, 4), (0, -1, 4), (0, 1, 4), (0, 0, 3)):
        add(10, x, y, z - 1, YELLOW)
    add(10, 0, 0, 7, GOLD)

    # 11 wild cocoa: leaves and a hanging brown pod.
    column(11, 0, 0, 0, 7, GREEN_D)
    for z in (4, 6):
        for d in (1, 2, 3):
            add(11, d, 0, z + d // 2, GREEN_L)
            add(11, -d, 0, z + d // 2, GREEN)
            add(11, 0, d, z + d // 2, GREEN_L)
            add(11, 0, -d, z + d // 2, GREEN)
    for z in range(1, 5):
        add(11, 0, 0, z, BROWN if z % 2 else (178, 110, 56))
    add(11, -1, 0, 2, (142, 82, 44))
    add(11, 1, 0, 3, (174, 108, 58))

    # 12..17 flowers: each has a distinct petal colour and a handful of leaves.
    flower_data = {
        12: ("rose", (204, 42, 62), (244, 92, 108)),
        13: ("violet", (122, 62, 184), (184, 116, 220)),
        14: ("daisy", (246, 238, 206), (254, 250, 232)),
        15: ("poppy", (218, 38, 38), (250, 82, 62)),
        16: ("tulip", (226, 78, 112), (250, 132, 158)),
        17: ("honeyflower", (238, 176, 38), (255, 220, 100)),
    }
    for kind, (_, col, hi) in flower_data.items():
        column(kind, 0, 0, 0, 6, GREEN)
        for z in (2, 4):
            add(kind, -1, 0, z, GREEN_L)
            add(kind, 1, 0, z, GREEN_L)
        for x, y in ((-1, 0), (1, 0), (0, -1), (0, 1), (0, 0)):
            add(kind, x, y, 7, col)
        for x, y in ((-1, -1), (1, 1), (-1, 1), (1, -1)):
            add(kind, x, y, 7, hi if kind != 14 else col)
        add(kind, 0, 0, 8, hi)
        add(kind, 0, 0, 9, col)
        if kind == 17:
            add(kind, 0, 0, 10, (255, 238, 130))

    # 18 blackberry: low bramble, green leaves and clusters of dark fruit.
    BB_D=(38,76,42); BB=(58,116,54); BB_L=(91,154,66); BB_B=(64,26,76); BB_BL=(118,52,132)
    for x in range(-2,3):
        for y in range(-2,3):
            if abs(x)+abs(y)<=3:
                add(18,x,y,1,BB)
                add(18,x,y,2,BB_D if (x+y)%2 else BB_L)
    for x,y,z in ((-2,1,2),(2,-1,2),(-1,-2,2),(1,2,3),(0,0,3),(2,1,1),(-2,-1,3)):
        add(18,x,y,z,BB_B); add(18,x,y,z+1,BB_BL)
    # 19 black resin: dark sapling with bright orange cuts.
    BR_D=(24,21,23); BR=(42,35,37); BR_L=(70,56,48); RES=(246,112,20); RES_L=(255,184,70)
    column(19,0,0,0,8,BR_D)
    for z in (3,5,7):
        add(19,1,0,z,BR_L);add(19,-1,0,z,BR);add(19,0,1,z,BR);add(19,0,-1,z,BR_L)
    for x,y,z in ((1,0,2),(-1,0,4),(0,1,5),(0,-1,3),(0,0,6)):
        add(19,x,y,z,RES);add(19,x,y,z+1,RES_L)
    for x,y,z in ((-2,0,6),(2,0,7),(0,2,7),(0,-2,6)):
        add(19,x,y,z,BR_L)

    # 20 boom berry: hot orange-red berry bush.
    BO_D=(122,42,24); BO=(190,68,28); BO_L=(246,104,34); BO_B=(220,42,26); BO_X=(255,158,62)
    for x in range(-2,3):
        for y in range(-2,3):
            if abs(x)+abs(y)<=3:
                add(20,x,y,1,BO);add(20,x,y,2,BO_D if (x+y)%2 else BO_L)
    for x,y,z in ((-2,1,2),(2,-1,2),(-1,-2,2),(1,2,3),(0,0,3),(2,1,1),(-2,-1,3),(1,1,2)):
        add(20,x,y,z,BO_B);add(20,x,y,z+1,BO_X)
    # 21 pomegranate sapling with red fruit and green crown.
    PO_D=(74,34,26); PO=(118,46,32); PO_G=(56,116,48); PO_R=(190,38,40); PO_X=(248,112,76)
    column(21,0,0,0,7,PO_D)
    for x,y,z in ((-1,0,2),(1,0,3),(0,1,4),(0,-1,5),(-1,-1,6),(1,1,6)):
        add(21,x,y,z,PO);add(21,x,y,z+1,PO_G)
    for x,y,z in ((1,0,3),(-1,1,4),(0,-1,5),(1,-1,2),(-1,-1,2)):
        add(21,x,y,z,PO_R);add(21,x,y,z+1,PO_X)
    for x,y in ((-1,0),(1,0),(0,-1),(0,1)):
        add(21,x,y,7,PO_G)
    add(21,0,0,8,(92,168,62))

build()

# ----------------------------- Blender scene -----------------------------
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob, do_unlink=True)

scene = bpy.context.scene
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light = 'STUDIO'
scene.display.shading.color_type = 'MATERIAL'
scene.display.shading.show_shadows = True
scene.display.shading.show_cavity = True
scene.render.resolution_x = 1600
scene.render.resolution_y = 720
scene.render.resolution_percentage = 100
scene.render.film_transparent = False
scene.world.color = (0.035, 0.045, 0.03)

materials = {}
def material(rgb):
    key = tuple(rgb)
    if key in materials:
        return materials[key]
    m = bpy.data.materials.get("plant_%02x%02x%02x" % key)
    if m is None:
        m = bpy.data.materials.new("plant_%02x%02x%02x" % key)
        m.diffuse_color = (rgb[0] / 255.0, rgb[1] / 255.0, rgb[2] / 255.0, 1.0)
    materials[key] = m
    return m

# Arrange models in a row with breathing room.  The preview is authored with
# one voxel = one Blender unit; the C++ app scales the exported grid.
xs = sorted(MODELS)
total = len(xs)
spacing = 16
start = -(total - 1) * spacing * 0.5
for i, kind in enumerate(xs):
    ox = start + i * spacing
    for (x, y, z), rgb in MODELS[kind].items():
        bpy.ops.mesh.primitive_cube_add(size=0.94, location=(ox + x, y, z + 0.5))
        ob = bpy.context.object
        ob.data.materials.append(material(rgb))

# ground plane
bpy.ops.mesh.primitive_plane_add(size=260, location=(0, 0, 0))
ground = bpy.context.object
ground.data.materials.append(material((48, 68, 38)))

# camera, looking at the row
target = Vector((0, 0, 5))
cam_data = bpy.data.cameras.new("PlantCamera")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = max(70, total * spacing + 8)
cam = bpy.data.objects.new("PlantCamera", cam_data)
scene.collection.objects.link(cam)
cam.location = Vector((0, -70, 16))
cam.rotation_euler = (target - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam

bpy.ops.object.light_add(type='AREA', location=(-25, -30, 45))
key = bpy.context.object
key.data.energy = 900
key.data.shape = 'DISK'
key.data.size = 30

# labels are deliberately skipped: the preview is for silhouettes and palette.

scene.render.filepath = OUT_PNG
bpy.ops.render.render(write_still=True)

# Focused close-up: the two hero plants the art pass is prioritising.
focus_target = Vector((start + 0 * spacing, 0, 7))
cam.location = Vector((focus_target.x, -70, 20))
cam.rotation_euler = (focus_target - cam.location).to_track_quat('-Z', 'Y').to_euler()
cam_data.ortho_scale = 44
scene.render.resolution_x = 1000
scene.render.resolution_y = 800
scene.render.filepath = os.path.join(ROOT, "blender", "wheat_tobacco_focus.png")
bpy.ops.render.render(write_still=True)

bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

# ----------------------------- export header -----------------------------
with open(OUT_H, "w") as f:
    f.write("// Generated by blender/make_plants.py.  One voxel per plant cube.\n")
    f.write("#pragma once\n#include <cstdint>\n")
    f.write("struct PlantVoxelAsset { uint8_t kind; float x,y,z; uint8_t r,g,b; };\n")
    f.write("static const PlantVoxelAsset PLANT_VOXELS[] = {\n")
    for kind in sorted(MODELS):
        for (x, y, z), rgb in sorted(MODELS[kind].items()):
            f.write("  {%d, %.1ff, %.1ff, %.1ff, %d, %d, %d},\n" %
                    (kind, float(x), float(y), float(z), rgb[0], rgb[1], rgb[2]))
    f.write("};\n")
    f.write("static const int PLANT_VOXEL_COUNT = sizeof(PLANT_VOXELS)/sizeof(PLANT_VOXELS[0]);\n")

print("wrote", OUT_H)
print("rendered", OUT_PNG)
print("saved", OUT_BLEND)
