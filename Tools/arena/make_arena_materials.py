"""Imports the free CC0 Poly Haven texture sets in SourceAssets/Textures and builds the world-aligned PBR material the arena uses.

One master material (triplanar, so any scaled cube or instanced box gets undistorted tiling) and one instance per surface.
Run:  Tools/hero/run_ue_gpu.ps1 -Script <this> -Log <abs log>
"""
import subprocess
import unreal

ROOT = "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/SourceAssets/Textures"
TEX_DIR = "/Game/Arena/Tex"
MAT_DIR = "/Game/Arena/Mat"
SURFACES = ["asphalt_02", "brick_wall_005", "concrete_floor_worn_001", "grey_plaster_02", "dirty_tiles",
            "concrete_floor_damaged_01", "rusty_metal_02", "brown_planks_03"]

at = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def avg_color(path):
    """mean colour of an image through ffmpeg (1x1 downscale), linear-ish 0..1 sRGB values"""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vf", "scale=1:1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True).stdout
    if len(raw) < 3:
        return (0.4, 0.4, 0.4)
    return tuple(b / 255.0 for b in raw[:3])


def import_tex(name, kind):
    src = "%s/%s/%s_%s_1k.jpg" % (ROOT, name, name, kind)
    dst_name = "T_%s_%s" % (name, kind)
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = TEX_DIR
    t.destination_name = dst_name
    t.automated = True
    t.replace_existing = True
    t.save = False
    at.import_asset_tasks([t])
    tex = unreal.load_asset("%s/%s" % (TEX_DIR, dst_name))
    if kind == "nor_gl":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif kind == "rough":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    eal.save_loaded_asset(tex)
    return tex


def node(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def custom(mat, code, inputs, out_type, x, y):
    c = node(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    lst = []
    for nm in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        lst.append(ci)
    c.set_editor_property("inputs", lst)
    return c


def build_master():
    path = MAT_DIR + "/M_ArenaTri"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset("M_ArenaTri", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", False)

    wp = node(m, unreal.MaterialExpressionWorldPosition, -1400, 0)
    wn = node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 120)
    tile = node(m, unreal.MaterialExpressionScalarParameter, -1400, 240)
    tile.set_editor_property("parameter_name", "Tile")
    tile.set_editor_property("default_value", 320.0)
    tint = node(m, unreal.MaterialExpressionVectorParameter, -1400, 340)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(0.2, 0.2, 0.2, 1.0))
    avg = node(m, unreal.MaterialExpressionVectorParameter, -1400, 440)
    avg.set_editor_property("parameter_name", "Avg")
    avg.set_editor_property("default_value", unreal.LinearColor(0.4, 0.4, 0.4, 1.0))
    td = node(m, unreal.MaterialExpressionTextureObjectParameter, -1400, 560)
    td.set_editor_property("parameter_name", "TexD")
    tn = node(m, unreal.MaterialExpressionTextureObjectParameter, -1400, 660)
    tn.set_editor_property("parameter_name", "TexN")
    tn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    tr = node(m, unreal.MaterialExpressionTextureObjectParameter, -1400, 760)
    tr.set_editor_property("parameter_name", "TexR")
    tr.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

    common = """float3 b = pow(abs(WN), 4.0); b /= (b.x + b.y + b.z + 1e-4);
float2 ux = WP.yz / Tile; float2 uy = WP.xz / Tile; float2 uz = WP.xy / Tile;
"""
    col_code = common + """float3 c = Texture2DSample(T, TSampler, ux).rgb * b.x + Texture2DSample(T, TSampler, uy).rgb * b.y + Texture2DSample(T, TSampler, uz).rgb * b.z;
return c;"""
    rough_code = common + """float r = Texture2DSample(T, TSampler, ux).r * b.x + Texture2DSample(T, TSampler, uy).r * b.y + Texture2DSample(T, TSampler, uz).r * b.z;
return r;"""
    nor_code = common + """float3 tx = Texture2DSample(T, TSampler, ux).xyz * 2.0 - 1.0;
float3 ty = Texture2DSample(T, TSampler, uy).xyz * 2.0 - 1.0;
float3 tz = Texture2DSample(T, TSampler, uz).xyz * 2.0 - 1.0;
float3 sg = sign(WN + 1e-4);
tx = float3(tx.xy + WN.zy, abs(tx.z) * WN.x);
ty = float3(ty.xy + WN.xz, abs(ty.z) * WN.y);
tz = float3(tz.xy + WN.xy, abs(tz.z) * WN.z);
return normalize(tx.zyx * b.x + ty.xzy * b.y + tz.xyz * b.z);"""

    cc = custom(m, col_code, ["T", "WP", "WN", "Tile"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -900, 0)
    cr = custom(m, rough_code, ["T", "WP", "WN", "Tile"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, -900, 300)
    cn = custom(m, nor_code, ["T", "WP", "WN", "Tile"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -900, 600)
    for c, tx in ((cc, td), (cr, tr), (cn, tn)):
        mel.connect_material_expressions(tx, "", c, "T")
        mel.connect_material_expressions(wp, "", c, "WP")
        mel.connect_material_expressions(wn, "", c, "WN")
        mel.connect_material_expressions(tile, "", c, "Tile")

    # albedo = texture / its average colour * the stage colour: keeps each stage's mood, adds the real surface detail
    div = node(m, unreal.MaterialExpressionDivide, -600, 0)
    mel.connect_material_expressions(cc, "", div, "A")
    mel.connect_material_expressions(avg, "", div, "B")
    mul = node(m, unreal.MaterialExpressionMultiply, -420, 0)
    mel.connect_material_expressions(div, "", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(cr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(cn, "", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def build_instance(master, name, avg):
    path = "%s/MI_Arena_%s" % (MAT_DIR, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = at.create_asset("MI_Arena_%s" % name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    mel.set_material_instance_texture_parameter_value(mi, "TexD", unreal.load_asset("%s/T_%s_diff" % (TEX_DIR, name)))
    mel.set_material_instance_texture_parameter_value(mi, "TexN", unreal.load_asset("%s/T_%s_nor_gl" % (TEX_DIR, name)))
    mel.set_material_instance_texture_parameter_value(mi, "TexR", unreal.load_asset("%s/T_%s_rough" % (TEX_DIR, name)))
    mel.set_material_instance_vector_parameter_value(mi, "Avg", unreal.LinearColor(max(avg[0], 0.05) ** 2.2, max(avg[1], 0.05) ** 2.2, max(avg[2], 0.05) ** 2.2, 1.0))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)


for s in SURFACES:
    for k in ("diff", "nor_gl", "rough"):
        import_tex(s, k)
unreal.log("CHK textures imported")
master = build_master()
for s in SURFACES:
    build_instance(master, s, avg_color("%s/%s/%s_diff_1k.jpg" % (ROOT, s, s)))
unreal.log("CHK arena materials done")
