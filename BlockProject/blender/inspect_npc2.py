import bpy, mathutils
bpy.ops.wm.open_mainfile(filepath='/home/maksich/Documents/npc.blend')
dg=bpy.context.evaluated_depsgraph_get()
for ob in sorted(bpy.data.objects,key=lambda o:o.name):
    if ob.type!='MESH':continue
    ev=ob.evaluated_get(dg); me=ev.to_mesh(); mw=ob.matrix_world
    pts=[mw@v.co for v in me.vertices]
    mn=[min(p[i] for p in pts) for i in range(3)];mx=[max(p[i] for p in pts) for i in range(3)]
    cen=[(a+b)/2 for a,b in zip(mn,mx)];sz=[b-a for a,b in zip(mn,mx)]
    mats=[]
    for m in ob.data.materials:
        col=None
        if m and m.use_nodes:
            for n in m.node_tree.nodes:
                if n.type=='BSDF_PRINCIPLED':col=tuple(round(x,3) for x in n.inputs['Base Color'].default_value[:3])
        mats.append((m.name if m else None,col))
    mods=[]
    for m in ob.modifiers:
        if m.type=='MIRROR':mods.append(('MIRROR',m.use_axis[:],m.use_bisect_axis[:]))
        else:mods.append((m.type,))
    ev.to_mesh_clear()
    print(f"{ob.name:10s} normals={not ob.display_type} origin=({ob.location.x:.2f},{ob.location.y:.2f},{ob.location.z:.2f}) cen=({cen[0]:.2f},{cen[1]:.2f},{cen[2]:.2f}) size=({sz[0]:.2f},{sz[1]:.2f},{sz[2]:.2f}) mods={mods} mats={mats}")
