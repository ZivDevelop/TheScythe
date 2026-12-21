import bpy, sys, math
ROOT = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/ThirdParty/quaternius_ultimate_monsters/dl/"
OUT = sys.argv[sys.argv.index("--") + 1]
img = bpy.data.images.load(ROOT + "Atlas_Monsters.png")
print("ATLAS", img.size[:], img.colorspace_settings.name)
px = list(img.pixels)
cols = {}
for i in range(0, len(px), 4):
    c = tuple(round(v,2) for v in px[i:i+3]); cols[c] = cols.get(c, 0) + 1
print("UNIQUE", len(cols), sorted(cols.items(), key=lambda kv: -kv[1])[:24])
bpy.ops.import_scene.fbx(filepath=ROOT + "Big/FBX/Yeti.fbx")
m = [o for o in bpy.data.objects if o.type == 'MESH'][0]
mat = m.data.materials[0]
print("MATNODES", [n.type + ":" + (n.image.name if getattr(n, 'image', None) else '') for n in mat.node_tree.nodes] if mat.use_nodes else "nonodes")
