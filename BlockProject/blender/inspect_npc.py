import bpy, mathutils
bpy.ops.wm.open_mainfile(filepath='/home/maksich/Documents/npc.blend')
sc=bpy.context.scene
print("fps",sc.render.fps,"frame",sc.frame_start,sc.frame_end)
for ob in bpy.data.objects:
    print("OBJ",ob.name,"type",ob.type,"loc",tuple(round(v,3) for v in ob.location),"scale",tuple(round(v,3) for v in ob.scale),"rot",tuple(round(v,3) for v in ob.rotation_euler),"parent",ob.parent.name if ob.parent else None)
    if ob.type=='MESH':
        me=ob.data;print("  verts",len(me.vertices),"polys",len(me.polygons),"tris",sum(len(p.vertices)-2 for p in me.polygons),"mats",[m.name if m else None for m in me.materials])
        bb=[ob.matrix_world@mathutils.Vector(c) for c in ob.bound_box]
        mn=[min(v[i] for v in bb) for i in range(3)];mx=[max(v[i] for v in bb) for i in range(3)]
        print("  bbox",[round(x,3) for x in mn],[round(x,3) for x in mx])
        print("  vgroups",[g.name for g in ob.vertex_groups][:20],"mods",[(m.type,getattr(m,'object',None).name if getattr(m,'object',None) else '') for m in ob.modifiers])
    if ob.type=='ARMATURE':
        print("  bones",[(b.name,b.parent.name if b.parent else None) for b in ob.data.bones])
    if ob.animation_data:
        print("  action",ob.animation_data.action.name if ob.animation_data.action else None)
for a in bpy.data.actions:
    print("ACTION",a.name,"frames",a.frame_range[:])
for m in bpy.data.materials:
    col=None
    if m.use_nodes:
        for n in m.node_tree.nodes:
            if n.type=='BSDF_PRINCIPLED':
                col=tuple(round(x,3) for x in n.inputs['Base Color'].default_value[:4])
    print("MAT",m.name,"diffuse",tuple(round(x,3) for x in m.diffuse_color),"base",col)
