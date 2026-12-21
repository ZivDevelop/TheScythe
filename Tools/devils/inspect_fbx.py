import bpy, sys
from mathutils import Vector
paths = sys.argv[sys.argv.index("--") + 1:]
for p in paths:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=p)
    arms = [o for o in bpy.data.objects if o.type == 'ARMATURE']
    ms = [o for o in bpy.data.objects if o.type == 'MESH']
    verts = sum(len(m.data.vertices) for m in ms)
    mn = Vector((1e9,)*3); mx = Vector((-1e9,)*3)
    for m in ms:
        for c in m.bound_box:
            w = m.matrix_world @ Vector(c)
            mn = Vector(map(min, mn, w)); mx = Vector(map(max, mx, w))
    print("MODEL", p.split("/")[-1], "meshes", len(ms), "verts", verts, "bones", sum(len(a.data.bones) for a in arms), "size", tuple(round(x,2) for x in (mx-mn)), "actions", [a.name.split('|')[-1] for a in bpy.data.actions])
