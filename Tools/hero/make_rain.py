import unreal, importlib.util
path = "/Game/Materials/M_Rain"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
spec = importlib.util.spec_from_file_location("scythe_setup", "C:/Users/ziv27/Documents/Unreal Projects/TheScythe/Content/Python/scythe_setup.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
m.make_rain()
unreal.log("CHK rain material built")
