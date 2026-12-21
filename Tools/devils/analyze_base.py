import bpy, sys
from mathutils import Vector
import numpy as np
ROOT = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/ThirdParty/quaternius_ultimate_monsters/dl/"
for n in sys.argv[sys.argv.index("--") + 1:]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=ROOT + "Big/FBX/%s.fbx" % n)
    img = bpy.data.images.load(ROOT + "Atlas_Monsters.png")
    W = img.size[0]; px = np.array(img.pixels[:]).reshape(W, W, 4)
    body = [o for o in bpy.data.objects if o.type == 'MESH' and "Weapon" not in o.name][0]
    me = body.data; uv = me.uv_layers[0].data
    vg = {g.index: g.name for g in body.vertex_groups}
    # head bbox
    hv = []
    for v in me.vertices:
        w = sum(g.weight for g in v.groups if vg[g.group] == "Head")
        if w > 0.6: hv.append(v.co.copy())
    mn = Vector((min(v.x for v in hv), min(v.y for v in hv), min(v.z for v in hv)))
    mx = Vector((max(v.x for v in hv), max(v.y for v in hv), max(v.z for v in hv)))
    print("BASE", n, "HEAD bbox min", tuple(round(c,2) for c in mn), "max", tuple(round(c,2) for c in mx))
    # cells used and their colour, with centroid of faces
    cells = {}
    for p in me.polygons:
        u = sum(uv[l].uv.x for l in p.loop_indices) / p.loop_total
        v = sum(uv[l].uv.y for l in p.loop_indices) / p.loop_total
        cx, cy = int(u * 32), int(v * 32)
        col = tuple(round(float(c), 2) for c in px[min(cy*32+16,1023), min(cx*32+16,1023), :3])
        e = cells.setdefault((cx, cy), {"col": col, "n": 0, "c": Vector()})
        e["n"] += 1; e["c"] += sum((me.vertices[i].co for i in p.vertices), Vector()) / len(p.vertices)
    for k, e in sorted(cells.items(), key=lambda kv: -kv[1]["n"]):
        c = e["c"] / e["n"]
        print("  CELL", k, e["col"], "faces", e["n"], "centroid", tuple(round(x,2) for x in c))
    used = set(cells.keys()); free = [(x, y) for y in range(31, 20, -1) for x in range(32) if (x, y) not in used][:6]
    print("  FREE sample", free)
