"""Exports ~/Documents/brown_horse.blend into horse_assets.hpp for the game.

Blender -> game axis swap: game X = forward (Blender +Y), game Y = lateral
(Blender +X), game Z = up (Blender +Z).  The Mirror modifiers are evaluated so
left and right legs become real separate geometry, split into L/R groups.

Group ids written into the header:
  0            body (torso + neck + head + eyes, one fused mesh)
  1, 2         ears (left, right)
  3, 4, 5      tail segments root -> tip
  10, 11, 12   front-left  leg: upper, lower, hoof
  13, 14, 15   front-right leg: upper, lower, hoof
  16, 17, 18   hind-left   leg: upper, lower, hoof
  19, 20, 21   hind-right  leg: upper, lower, hoof
"""
import bpy, os, math
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H = os.path.join(ROOT, 'horse_assets.hpp')
BLEND = os.path.expanduser('~/Documents/brown_horse.blend')

S = 10.7            # Blender unit -> asset unit (ear top ~139, back ~130)
BODY_CY = 2.825     # centre of the body along Blender Y (forward)
GZ = 0.17           # lift so the lowest hoof sits on z = 0

def game(v):
    return ((v.y - BODY_CY) * S, v.x * S, (v.z + GZ) * S)

def srgb(c):
    return 12.92 * c if c <= 0.0031308 else 1.055 * (c ** (1.0 / 2.4)) - 0.055

def mat_colour(mat):
    if mat and mat.use_nodes:
        for n in mat.node_tree.nodes:
            if n.type == 'BSDF_PRINCIPLED':
                c = n.inputs['Base Color'].default_value
                return tuple(int(round(max(0.0, min(1.0, srgb(v))) * 255)) for v in c[:3])
    return (128, 128, 128)

bpy.ops.wm.open_mainfile(filepath=BLEND)
dg = bpy.context.evaluated_depsgraph_get()

GROUPS = {
    'Cube':     (0, None),      # body (split neck/head off below)
    'Cube.001': (6, None),      # right eye -> head
    'Cube.002': (6, None),      # left eye -> head
    'Cube.003': (6, None),      # left ear -> head
    'Cube.004': (6, None),      # right ear -> head
    'Cube.005': (3, None),      # tail root
    'Cube.006': (4, None),      # tail mid
    'Cube.007': (5, None),      # tail tip
    'Cube.008': (16, 19),       # hind thigh
    'Cube.009': (17, 20),       # hind shank
    'Cube.010': (18, 21),       # hind hoof
    'Cube.011': (10, 13),       # front upper leg
    'Cube.013': (11, 14),       # front lower leg
    'Cube.012': (12, 15),       # front hoof
}

tris = []
geo = {}
for name in GROUPS:
    ob = bpy.data.objects.get(name)
    if ob is None:
        print('MISSING', name); continue
    ev = ob.evaluated_get(dg)
    me = ev.to_mesh()
    mw = ob.matrix_world
    verts = [mw @ v.co for v in me.vertices]
    me.calc_loop_triangles()
    faces = []
    for lt in me.loop_triangles:
        col = mat_colour(me.materials[lt.material_index]) if me.materials else (128, 128, 128)
        faces.append((tuple(lt.vertices), col))
    geo[name] = (verts, faces)
    ev.to_mesh_clear()

def point(v):
    return game(v)

for name, (gl, gr) in GROUPS.items():
    if name not in geo: continue
    verts, faces = geo[name]
    for idx, col in faces:
        p = [verts[i] for i in idx]
        n = (p[1] - p[0]).cross(p[2] - p[0])
        if n.length > 1e-9: n.normalize()
        gn = Vector((n.y, n.x, n.z))
        if gn.z > 0.7: shade = 1.00
        elif gn.z < -0.7: shade = 0.50
        elif gn.x > 0.7: shade = 0.86
        elif gn.x < -0.7: shade = 0.72
        elif gn.y > 0.7: shade = 0.80
        else: shade = 0.66
        rgb = tuple(max(0, min(255, int(col[c] * shade))) for c in range(3))
        if gr is None:
            groups = [gl]
        else:
            cx = sum(v.x for v in p) / 3.0
            groups = [gl if cx < 0 else gr]
        # body mesh: the fused torso+neck+head is split at the neck base so
        # the neck/head (group 6) can turn towards the player
        if name == 'Cube' and groups == [0]:
            cyb = sum(v.y for v in p) / 3.0
            groups = [6 if cyb > 5.5 else 0]
        for g in groups:
            pts = [point(v) for v in p]
            tris.append((pts, rgb, g))

def top_centre(sel, zmax, zmin):
    h = zmax - zmin
    vs = [v for v in sel if v.z > zmax - 0.15 * h]
    return (sum(v.y for v in vs) / len(vs), zmax)

def bot_centre(sel, zmax, zmin):
    h = zmax - zmin
    vs = [v for v in sel if v.z < zmin + 0.25 * h]
    return (sum(v.y for v in vs) / len(vs), zmin)

def pivot_game(y, z):
    return ((y - BODY_CY) * S, 0.0, (z + GZ) * S)

legs = {}
for side, sign in (('L', -1), ('R', 1)):
    for which, up, lo, ho in (('F', 'Cube.011', 'Cube.013', 'Cube.012'),
                              ('H', 'Cube.008', 'Cube.009', 'Cube.010')):
        vu = [v for v in geo[up][0] if (v.x < 0) == (sign < 0)]
        vl = [v for v in geo[lo][0] if (v.x < 0) == (sign < 0)]
        vh = [v for v in geo[ho][0] if (v.x < 0) == (sign < 0)]
        if not vu or not vl or not vh: continue
        uy0, uy1, uz0, uz1 = min(v.y for v in vu), max(v.y for v in vu), min(v.z for v in vu), max(v.z for v in vu)
        ly0, ly1, lz0, lz1 = min(v.y for v in vl), max(v.y for v in vl), min(v.z for v in vl), max(v.z for v in vl)
        hy0, hy1, hz0, hz1 = min(v.y for v in vh), max(v.y for v in vh), min(v.z for v in vh), max(v.z for v in vh)
        hip = top_centre(vu, uz1, uz0)
        buc = bot_centre(vu, uz1, uz0); tcl = top_centre(vl, lz1, lz0)
        knee = ((buc[0] + tcl[0]) * 0.5, (buc[1] + tcl[1]) * 0.5)
        bcl = bot_centre(vl, lz1, lz0); tch = top_centre(vh, hz1, hz0)
        fet = ((bcl[0] + tch[0]) * 0.5, (bcl[1] + tch[1]) * 0.5)
        legs[which + side] = (pivot_game(*hip), pivot_game(*knee), pivot_game(*fet))

order = ['FL', 'FR', 'HL', 'HR']

with open(OUT_H, 'w') as f:
    f.write('// Generated by blender/export_brown_horse.py from ~/Documents/brown_horse.blend\n')
    f.write('// Groups: 0 body, 3-5 tail segments, 6 neck+head+ears (turns to look),\n')
    f.write('// 10-12 front-left leg, 13-15 front-right, 16-18 hind-left, 19-21 hind-right.\n')
    f.write('#pragma once\n#include <cstdint>\n')
    f.write('struct HorseTriangle { float ax,ay,az,bx,by,bz,cx,cy,cz; uint8_t r,g,b,group; };\n')
    f.write('static const HorseTriangle HORSE_TRIANGLES[] = {\n')
    for pts, rgb, g in tris:
        (a, b, c) = pts
        f.write('  {%.2ff,%.2ff,%.2ff,%.2ff,%.2ff,%.2ff,%.2ff,%.2ff,%.2ff,%d,%d,%d,%d},\n'
                % (a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2], rgb[0], rgb[1], rgb[2], g))
    f.write('};\n')
    f.write('static const int HORSE_TRIANGLE_COUNT = (int)(sizeof(HORSE_TRIANGLES)/sizeof(HORSE_TRIANGLES[0]));\n')
    f.write('// per leg (FL,FR,HL,HR): hip/shoulder, knee, fetlock pivots in asset units\n')
    f.write('static const float HORSE_LEG_PIVOT[4][3][3] = {\n')
    for k in order:
        hip, knee, fet = legs[k]
        f.write('  {{%.2ff,%.2ff,%.2ff},{%.2ff,%.2ff,%.2ff},{%.2ff,%.2ff,%.2ff}},\n' %
                (hip[0], hip[1], hip[2], knee[0], knee[1], knee[2], fet[0], fet[1], fet[2]))
    f.write('};\n')
    # legacy-compatible arrays so old-style transforms still compile
    f.write('static const float HORSE_LEG_PIVOTS[5][3] = {\n')
    f.write('  {0.00f,0.00f,0.00f},\n')
    for k in order:
        hip = legs[k][0]
        f.write('  {%.2ff,%.2ff,%.2ff},\n' % hip)
    f.write('};\n')
    f.write('static const float HORSE_HEAD_PIVOT[3]={%.2ff,%.2ff,%.2ff};\n' % pivot_game(5.4, 6.6))

print('wrote', OUT_H, 'tris', len(tris))
for k in order:
    print(' leg', k, [tuple(round(v, 1) for v in p) for p in legs[k]])
