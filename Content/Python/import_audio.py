"""Imports SourceAssets/Audio/*.wav into /Game/Audio as SoundWave assets.

Called from init_unreal.py on editor start. Idempotent: existing assets are skipped.
Loop flag is set on the music tracks and the rain bed. The C++ side (ScytheAudio.h) loads
/Game/Audio/<Name>.<Name> and silently skips anything missing.
"""
import os
import unreal

DEST = "/Game/Audio"
LOOPING = {"music_menu", "music_combat", "music_boss", "rain_loop"}


def _log(msg):
    unreal.log("[Scythe] " + msg)


def _source_dir():
    # <Project>/SourceAssets/Audio
    return os.path.join(unreal.SystemLibrary.get_project_directory(), "SourceAssets", "Audio")


def run():
    src = _source_dir()
    if not os.path.isdir(src):
        _log("audio source folder not found: %s" % src)
        return
    if not unreal.EditorAssetLibrary.does_directory_exist(DEST):
        unreal.EditorAssetLibrary.make_directory(DEST)

    tasks = []
    names = []
    for fn in sorted(os.listdir(src)):
        if not fn.lower().endswith(".wav"):
            continue
        name = os.path.splitext(fn)[0]
        if unreal.EditorAssetLibrary.does_asset_exist("%s/%s" % (DEST, name)):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(src, fn))
        t.set_editor_property("destination_path", DEST)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", False)
        t.set_editor_property("save", True)
        tasks.append(t)
        names.append(name)

    if not tasks:
        _log("audio already imported")
        return

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    for name in names:
        path = "%s/%s" % (DEST, name)
        asset = unreal.EditorAssetLibrary.load_asset(path)
        if not asset:
            _log("audio import failed: %s" % name)
            continue
        if name in LOOPING:
            try:
                asset.set_editor_property("looping", True)
                unreal.EditorAssetLibrary.save_asset(path)
            except Exception as exc:
                unreal.log_warning("[Scythe] could not set looping on %s: %s" % (name, exc))
        _log("imported audio %s" % name)
