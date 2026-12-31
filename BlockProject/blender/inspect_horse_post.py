import bpy, os, math
from mathutils import Vector
bpy.ops.wm.open_mainfile(filepath=os.path.expanduser('~/Documents/horse_post.blend'))
print('=== OBJECTS ===')
for ob in bpy.data.objects:
    if ob.type not in ('MESH','CURVE','EMPTY'): continue
    print('OBJ', ob.name, ob.type, 'loc', tuple(round(x,3) for x in ob.location), 'rot', tuple(round(x,3) for x in ob.rotation_euler), 'scale', tuple(round(x,3) for x in ob.scale))
    if ob.type=='MESH':
        me=ob.data
        vs=[ob.matrix_world @ v.co for v in me.vertices]
        mn=Vector((min(v.x for v in vs),min(v.y for v in vs),min(v.z for v in vs)))
        mx=Vector((max(v.x for v in vs),max(v.y for v in vs),max(v.z for v in vs)))
        print('   verts',len(me.vertices),'polys',len(me.polygons),'tris',sum(len(p.vertices)-2 for p in me.polygons),'bounds',tuple(round(x,3) for x in mn),tuple(round(x,3) for x in mx))
        for i,m in enumerate(me.materials):
            col=None
            if m and m.use_nodes:
                for n in m.node_tree.nodes:
                    if n.type=='BSDF_PRINCIPLED':
                        c=n.inputs['Base Color'].default_value; col=tuple(round(x,3) for x in c[:4])
            cols={}
            for p in me.polygons:
                if p.material_index==i:
                    cols[tuple(round(x,3) for x in p.center)]=1
            print('   mat',i,m.name if m else None,'col',col,'polys',len(cols))
print('=== MATERIALS ===')
for m in bpy.data.materials:
    if not m.use_nodes: continue
    for n in m.node_tree.nodes:
        if n.type=='BSDF_PRINCIPLED':
            c=n.inputs['Base Color'].default_value
            print(m.name, tuple(round(x,3) for x in c[:4]))
            break
