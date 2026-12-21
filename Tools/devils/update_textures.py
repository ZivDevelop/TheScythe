import unreal
at = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
for n in ("StitchMouth", "HookCrawler", "BellBrute"):
    d = "/Game/Devils/%s" % n
    t = unreal.AssetImportTask()
    t.filename = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Devils/T_%s.png" % n
    t.destination_path = d; t.destination_name = "T_" + n
    t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    tex = unreal.load_asset(d + "/T_" + n)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    m = unreal.load_asset(d + "/M_" + n)
    m.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("CHK retex %s" % n)
