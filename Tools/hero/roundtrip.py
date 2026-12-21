import bpy, sys
SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero/"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "idle.fbx")
a = bpy.data.actions[0]; bpy.context.scene.frame_start = int(a.frame_range[0]); bpy.context.scene.frame_end = int(a.frame_range[1])
bpy.ops.export_scene.fbx(filepath=SRC + "rt_idle.fbx", object_types={'ARMATURE'}, add_leaf_bones=False,
                         bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                         bake_anim_simplify_factor=0.0, use_armature_deform_only=False)
print("RT done")
