import bpy, sys
path = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
if path.endswith(".glb"): bpy.ops.import_scene.gltf(filepath=path)
else: bpy.ops.import_scene.fbx(filepath=path)
arms = [o for o in bpy.data.objects if o.type == 'ARMATURE']
for a in arms:
    print("ARM", a.name, len(a.pose.bones))
    print("BONES", [b.name for b in a.pose.bones][:70])
print("ACTIONS", [(a.name, int(a.frame_range[0]), int(a.frame_range[1])) for a in bpy.data.actions])
