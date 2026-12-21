import unreal, importlib.util
for path in ("/Game/Materials/M_BloodFluid", "/Game/Materials/M_BloodDecal", "/Game/Materials/M_Shock"):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
spec = importlib.util.spec_from_file_location("scythe_setup", "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/Content/Python/scythe_setup.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
m.make_blood_fluid()
m.make_shock()
m.make_blood_decal()
unreal.log("CHK blood materials rebuilt")
