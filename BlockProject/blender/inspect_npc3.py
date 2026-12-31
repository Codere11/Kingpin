import bpy, mathutils
bpy.ops.wm.open_mainfile(filepath='/home/maksich/Documents/npc.blend')
dg=bpy.context.evaluated_depsgraph_get()
for name in ['Arm','Shoulder','Trunk','Cube','Cube.001','Cube.002','Cube.007','Cube.010']:
    ob=bpy.data.objects[name];ev=ob.evaluated_get(dg);me=ev.to_mesh();mw=ob.matrix_world
    pts=sorted([(round((mw@v.co).x,2),round((mw@v.co).y,2),round((mw@v.co).z,2)) for v in me.vertices])
    print(name,len(pts))
    # print unique extremes: all vertices
    for p in pts[:40]: print(' ',p)
    ev.to_mesh_clear()
