"""Imports the free CC0 Poly Haven props in SourceAssets/Props into /Game/Arena/Props with a simple PBR master (diffuse, normal, roughness).
Run:  Tools/hero/run_ue_gpu.ps1 -Script <this> -Log <abs log>
"""
import glob
import os
import unreal

ROOT = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Props"
DST = "/Game/Arena/Props"
at = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def node(m, cls, x, y):
    return mel.create_material_expression(m, cls, x, y)


def master():
    path = "/Game/Arena/Mat/M_PropPBR"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset("M_PropPBR", "/Game/Arena/Mat", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    d = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    d.set_editor_property("parameter_name", "TexD")
    d.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    d.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultDiffuse"))
    n = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 260)
    n.set_editor_property("parameter_name", "TexN")
    n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    n.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
    r = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 520)
    r.set_editor_property("parameter_name", "TexR")
    # roughness is imported as an sRGB colour texture (keeps the sampler type valid); undo the gamma with a power node
    r.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    r.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultDiffuse"))
    for t in (d, n, r):
        mel.connect_material_expressions(uv, "", t, "UVs")
    tint = node(m, unreal.MaterialExpressionVectorParameter, -600, -160)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    mul = node(m, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(d, "RGB", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    pw = node(m, unreal.MaterialExpressionPower, -300, 520)
    pw.set_editor_property("const_exponent", 1.0 / 2.2)
    mel.connect_material_expressions(r, "R", pw, "Base")
    mel.connect_material_property(pw, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def import_tex(path, name, kind):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = DST + "/" + name
    t.destination_name = "T_%s_%s" % (name, kind)
    t.automated = True
    t.replace_existing = True
    t.save = False
    at.import_asset_tasks([t])
    tex = unreal.load_asset("%s/%s/T_%s_%s" % (DST, name, name, kind))
    if kind == "N":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    eal.save_loaded_asset(tex)
    return tex


def import_prop(name, mm):
    folder = "%s/%s" % (ROOT, name)
    fbx = glob.glob(folder + "/*.fbx")
    if not fbx:
        unreal.log("CHK missing fbx " + name)
        return
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("generate_lightmap_u_vs", False)
    t = unreal.AssetImportTask()
    t.filename = fbx[0]
    t.destination_path = "%s/%s" % (DST, name)
    t.destination_name = "SM_" + name
    t.automated = True
    t.replace_existing = True
    t.save = False
    t.options = ui
    at.import_asset_tasks([t])
    mesh = unreal.load_asset("%s/%s/SM_%s" % (DST, name, name))
    if not mesh:
        unreal.log("CHK import failed " + name)
        return
    tx = folder + "/textures/"
    diff = (glob.glob(tx + "*diff*.jpg") + glob.glob(tx + "*diff*.png"))[0]
    nor = (glob.glob(tx + "*nor_gl*.png"))[0]
    rough = (glob.glob(tx + "*rough*.jpg") + glob.glob(tx + "*rough*.png"))[0]
    mi_path = "%s/%s/MI_%s" % (DST, name, name)
    if eal.does_asset_exist(mi_path):
        eal.delete_asset(mi_path)
    mi = at.create_asset("MI_" + name, "%s/%s" % (DST, name), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", mm)
    mel.set_material_instance_texture_parameter_value(mi, "TexD", import_tex(diff, name, "D"))
    mel.set_material_instance_texture_parameter_value(mi, "TexN", import_tex(nor, name, "N"))
    mel.set_material_instance_texture_parameter_value(mi, "TexR", import_tex(rough, name, "R"))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    for i in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(i, mi)
    eal.save_loaded_asset(mesh)
    b = mesh.get_bounds()
    unreal.log("CHK prop %s extent %.1f %.1f %.1f origin %.1f %.1f %.1f" % (name, b.box_extent.x, b.box_extent.y, b.box_extent.z, b.origin.x, b.origin.y, b.origin.z))


mm = master()
for d in sorted(os.listdir(ROOT)):
    if os.path.isdir(ROOT + "/" + d):
        import_prop(d, mm)
unreal.log("CHK props done")
