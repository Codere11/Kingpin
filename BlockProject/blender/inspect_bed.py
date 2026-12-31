import bpy,mathutils
bpy.ops.wm.open_mainfile(filepath='/home/maksich/Documents/bed.blend')
dg=bpy.context.evaluated_depsgraph_get()
for ob in bpy.data.objects:
    if ob.type!='MESH':continue
    ev=ob.evaluated_get(dg);me=ev.to_mesh();mw=ob.matrix_world
    pts=[mw@v.co for v in me.vertices]
    mn=[min(p[i] for p in pts) for i in range(3)];mx=[max(p[i] for p in pts) for i in range(3)]
    mats=[];cols=[]
    for m in ob.data.materials:
      c=None
      if m and m.use_nodes:
        for n in m.node_tree.nodes:
          if n.type=='BSDF_PRINCIPLED':c=tuple(round(x,3) for x in n.inputs['Base Color'].default_value[:3])
      mats.append(m.name if m else None);cols.append(c)
    print(ob.name,'tris',sum(len(p.vertices)-2 for p in me.polygons),'bbox',[round(x,2) for x in mn],[round(x,2) for x in mx],'mats',list(zip(mats,cols)))
    ev.to_mesh_clear()
