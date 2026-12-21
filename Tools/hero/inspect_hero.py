import bpy, sys, math
from mathutils import Vector
SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/"
OUT = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "idle.fbx")
arms = [o for o in bpy.data.objects if o.type == 'ARMATURE']
meshes = [o for o in bpy.data.objects if o.type == 'MESH']
print("ARMS", [a.name for a in arms])
for a in arms:
    print("BONES", len(a.data.bones))
    for b in a.data.bones:
        print("  B", b.name, "parent=", b.parent.name if b.parent else None, "head=", tuple(round(x,3) for x in (a.matrix_world @ b.head_local)))
for m in meshes:
    bb = [m.matrix_world @ Vector(c) for c in m.bound_box]
    print("MESH", m.name, "verts", len(m.data.vertices), "min", tuple(round(min(v[i] for v in bb),2) for i in range(3)), "max", tuple(round(max(v[i] for v in bb),2) for i in range(3)), "vgroups", len(m.vertex_groups))
act = bpy.data.actions
for a in act: print("ACTION", a.name, a.frame_range[:], )
print("SCENE fps", bpy.context.scene.render.fps, bpy.context.scene.frame_start, bpy.context.scene.frame_end)
print("UNITS", bpy.context.scene.unit_settings.scale_length)
