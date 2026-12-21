import unreal
at = unreal.AssetToolsHelpers.get_asset_tools()
d = "/Game/Devils/LeechQueen"
t = unreal.AssetImportTask()
t.filename = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Devils/T_LeechQueenRage.png"
t.destination_path = d; t.destination_name = "T_LeechQueenRage"
t.automated = True; t.replace_existing = True; t.save = True
at.import_asset_tasks([t])
tex = unreal.load_asset(d + "/T_LeechQueenRage")
tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
unreal.EditorAssetLibrary.save_loaded_asset(tex)
mel = unreal.MaterialEditingLibrary
m = unreal.load_asset(d + "/M_LeechQueenRage")
if not m:
    m = at.create_asset("M_LeechQueenRage", d, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
ts = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, 0)
ts.set_editor_property("texture", tex)
ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
mel.connect_material_property(ts, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 200)
rough.set_editor_property("r", 0.95)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
m.set_editor_property("used_with_skeletal_mesh", True)
mel.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
unreal.log("CHK rage material done")
