import unreal
mel = unreal.MaterialEditingLibrary
for n in ("StitchMouth", "HookCrawler", "BellBrute"):
    m = unreal.load_asset("/Game/Devils/%s/M_%s" % (n, n))
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("CHK compiled %s" % n)
