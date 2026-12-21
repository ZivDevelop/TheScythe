# Run inside the editor (UnrealEditor-Cmd -ExecutePythonScript=...). Dumps the hero skeleton and exports the hero
# mesh + reference clips as FBX so Blender can author new clips on the SAME skeleton.
import unreal, os
OUT = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Hero"
os.makedirs(OUT, exist_ok=True)

mesh = unreal.load_asset("/Game/Characters/scythehybrid/Standing_Idle")
skel = mesh.skeleton
unreal.log("HERO mesh=%s skeleton=%s" % (mesh.get_name(), skel.get_name()))
names = []
for i in range(skel.get_reference_pose().get_editor_property('bone_names').__len__()) if False else []:
    pass
ref = skel.get_editor_property('bone_tree') if False else None
try:
    bones = unreal.AnimationLibrary.get_skeleton_bone_names(skel) if hasattr(unreal.AnimationLibrary, 'get_skeleton_bone_names') else None
except Exception as e:
    bones = None
unreal.log("HERO bones=%s" % (bones,))

def export(asset_path, fname, anim=False):
    a = unreal.load_asset(asset_path)
    if not a:
        unreal.log_warning("HERO missing %s" % asset_path); return
    t = unreal.AssetExportTask()
    t.object = a
    t.filename = os.path.join(OUT, fname)
    t.automated = True
    t.replace_identical = True
    t.prompt = False
    opt = unreal.FbxExportOption()
    opt.ascii = False
    opt.export_morph_targets = False
    opt.level_of_detail = False
    t.options = opt
    ok = unreal.Exporter.run_asset_export_task(t)
    unreal.log("HERO export %s -> %s ok=%s" % (asset_path, t.filename, ok))

export("/Game/Characters/scythehybrid/Standing_Idle", "hero_mesh.fbx")
export("/Game/Characters/scythehybrid/Standing_Idle_Anim", "idle.fbx")
export("/Game/animations/attack1/Standing_Melee_Attack_Horizontal", "attack1.fbx")
export("/Game/Characters/scythehybrid/charge/Male_Crouch_Pose", "crouch.fbx")
unreal.log("HERO done")
