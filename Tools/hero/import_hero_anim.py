# Usage (editor, via -ExecutePythonScript with env SCYTHE_ANIM="<fbx path>|<asset name>[;<fbx>|<name>...]")
import unreal, os
skel = unreal.load_asset("/Game/Characters/scythehybrid/Standing_Idle_Skeleton")
DEST = "/Game/Characters/scythehybrid/Moves"
for item in os.environ.get("SCYTHE_ANIM", "").split(";"):
    if not item: continue
    path, name = item.split("|")
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    ui = unreal.FbxImportUI()
    ui.import_mesh = False
    ui.import_as_skeletal = False
    ui.import_animations = True
    ui.import_materials = False
    ui.import_textures = False
    ui.skeleton = skel
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    ui.anim_sequence_import_data.set_editor_property("import_uniform_scale", 1.0)
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    unreal.log("HERO imported %s as %s/%s" % (path, DEST, name))
