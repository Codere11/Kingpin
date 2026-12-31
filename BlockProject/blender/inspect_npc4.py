import bpy
bpy.ops.wm.open_mainfile(filepath='/home/maksich/Documents/npc.blend')
dg=bpy.context.evaluated_depsgraph_get()
for name in ['Cube.007','Cube.008','Cube.010','Cube.002']:
    ob=bpy.data.objects[name];ev=ob.evaluated_get(dg);me=ev.to_mesh();mw=ob.matrix_world
    print('==',name,len(me.polygons))
    for p in me.polygons:
        pts=[mw@me.vertices[i].co for i in p.vertices]
        c=sum(pts,pts[0]*0)/len(pts)
        # bbox of polygon
        mn=[min(v[k] for v in pts) for k in range(3)];mx=[max(v[k] for v in pts) for k in range(3)]
        if p.area>0.5:
            print(' poly area %.2f cen(%.2f,%.2f,%.2f) bb x[%.2f,%.2f] y[%.2f,%.2f] z[%.2f,%.2f] normal(%.2f,%.2f,%.2f)'%(p.area,c.x,c.y,c.z,mn[0],mx[0],mn[1],mx[1],mn[2],mx[2],p.normal.x,p.normal.y,p.normal.z))
    ev.to_mesh_clear()
