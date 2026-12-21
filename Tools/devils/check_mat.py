import unreal
mel=unreal.MaterialEditingLibrary
for n in ("StitchMouth","HookCrawler","BellBrute"):
    m=unreal.load_asset("/Game/Devils/%s/M_%s"%(n,n))
    bc=mel.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)
    rn=mel.get_material_property_input_node(m, unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.log("CHK %s base=%s rough=%s nexpr=%d tex=%s" % (n, bc, rn, mel.get_num_material_expressions(m), [t.get_name() for t in mel.get_used_textures(m)]))
