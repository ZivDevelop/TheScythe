import bpy, sys
D = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/ThirdParty/quaternius_ultimate_monsters/dl/Big/FBX/"
for n in sys.argv[sys.argv.index("--") + 1:]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=D + n + ".fbx")
    for o in bpy.data.objects:
        if o.type == 'MESH':
            print("OBJ", n, o.name, "mods", [m.type for m in o.modifiers], "mats", [(m.name, tuple(round(x,2) for x in m.diffuse_color)) for m in o.data.materials], "uv", len(o.data.uv_layers))
            import collections
            c = collections.Counter(p.material_index for p in o.data.polygons)
            print("   poly per mat", dict(c))
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    for b in ("Hips","Torso","UpperArm.L","LowerArm.L","Head"):
        bb = arm.data.bones[b]; print("   bone", b, "len", round(bb.length,3), "head", tuple(round(x,2) for x in bb.head_local), "tail", tuple(round(x,2) for x in bb.tail_local))
    print("   arm scale", tuple(arm.scale), "rot", tuple(arm.rotation_euler), "loc", tuple(arm.location))
