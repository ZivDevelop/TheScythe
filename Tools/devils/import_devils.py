# UE editor script (UnrealEditor-Cmd -ExecutePythonScript): imports the devil meshes, animations and palette textures
# built by build_devil.py, and creates one lit material per devil.
import unreal, os
SRC = r"C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Devils"
DEVILS = {"stitchmouth": "StitchMouth", "hookcrawler": "HookCrawler", "bellbrute": "BellBrute", "leechqueen": "LeechQueen", "gallows": "Gallows"}
ONLY = os.environ.get("DEVIL_ONLY")
CLIPS = ["Walk", "Run", "Punch", "HitReact", "Death", "Jump", "Duck"]
at = unreal.AssetToolsHelpers.get_asset_tools()

def task(fname, dest, name, ui):
    t = unreal.AssetImportTask()
    t.filename = fname; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True; t.options = ui
    at.import_asset_tasks([t])
    return t

for key, nice in DEVILS.items():
    if ONLY and key != ONLY: continue
    if not os.path.exists("%s/%s_Idle.fbx" % (SRC, key)): continue
    dest = "/Game/Devils/" + nice
    # 1. mesh + skeleton + idle
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_animations = True
    ui.import_materials = False; ui.import_textures = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
    ui.skeletal_mesh_import_data.set_editor_property("update_skeleton_reference_pose", False)
    task("%s/%s_Idle.fbx" % (SRC, key), dest, "SK_" + nice, ui)
    mesh = unreal.load_asset(dest + "/SK_" + nice)
    skel = mesh.skeleton if mesh else None
    unreal.log("DEVIL %s mesh=%s skel=%s" % (nice, mesh, skel))
    # 2. clips onto that skeleton
    for clip in CLIPS:
        if not os.path.exists("%s/%s_%s.fbx" % (SRC, key, clip)): continue
        cui = unreal.FbxImportUI()
        cui.import_mesh = False; cui.import_as_skeletal = False; cui.import_animations = True
        cui.import_materials = False; cui.import_textures = False
        cui.skeleton = skel
        cui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
        task("%s/%s_%s.fbx" % (SRC, key, clip), dest, "A_%s_%s" % (nice, clip), cui)
    # 3. texture + material
    tui = None
    t = unreal.AssetImportTask()
    t.filename = "%s/T_%s.png" % (SRC, nice); t.destination_path = dest; t.destination_name = "T_" + nice
    t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    tex = unreal.load_asset(dest + "/T_" + nice)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    matname = "M_" + nice
    mat = unreal.load_asset(dest + "/" + matname)
    if not mat:
        mat = at.create_asset(matname, dest, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -500, 0)
    ts.set_editor_property("texture", tex)
    ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    mel.connect_material_property(ts, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 200)
    rough.set_editor_property("r", 0.95)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    try:
        mel.recompile_material(mat)
    except Exception as e:
        unreal.log_warning("DEVIL material compile skipped (no renderer): %s" % str(e)[:80])
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    if mesh:
        mats = mesh.get_editor_property("materials")
        for m in mats:
            m.set_editor_property("material_interface", mat)
        mesh.set_editor_property("materials", mats)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("DEVIL done %s" % nice)
unreal.log("DEVIL all done")
