import bpy, sys
from mathutils import Vector
SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "hero_mesh.fbx")
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
mesh = [o for o in bpy.data.objects if o.type == 'MESH'][0]
print("ARM matrix_world", [tuple(round(x,3) for x in r) for r in arm.matrix_world])
vg = {g.index: g.name for g in mesh.vertex_groups}
for side in ("Left", "Right"):
    hand = arm.data.bones[side + "Hand"]
    hh = arm.matrix_world @ hand.head_local
    pts = []
    for v in mesh.data.vertices:
        w = {vg[g.group]: g.weight for g in v.groups}
        if w.get(side + "Hand", 0) > 0.6:
            pts.append(mesh.matrix_world @ v.co)
    far = max(pts, key=lambda p: (p - hh).length)
    cen = sum(pts, Vector()) / len(pts)
    print(side, "hand head", tuple(round(x,3) for x in hh), "n", len(pts), "farthest", tuple(round(x,3) for x in far), "len", round((far-hh).length,3), "centroid", tuple(round(x,3) for x in cen))
    zs = [p.z for p in pts]
    print("  z range", round(min(zs),3), round(max(zs),3), "  y range", round(min(p.y for p in pts),3), round(max(p.y for p in pts),3), " x range", round(min(p.x for p in pts),3), round(max(p.x for p in pts),3))
    # hand bone axes in world
    bm = arm.matrix_world @ hand.matrix_local
    print("  bone axes X,Y,Z", [tuple(round(x,2) for x in bm.to_3x3().col[i]) for i in range(3)], "tail", tuple(round(x,3) for x in (arm.matrix_world @ hand.tail_local)))
