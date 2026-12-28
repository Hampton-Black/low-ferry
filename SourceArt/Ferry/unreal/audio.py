"""Build WAVs in a staging project. Unreal only, with the local import pipeline."""

from pathlib import Path
import unreal as u, traceback, wave

if Path(u.Paths.get_project_file_path()).stem != "Wharf":
    raise RuntimeError("Run in a scratch Wharf project. This script creates new /Game/Ferry packages.")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
D = project / "SourceArt/Ferry"
report = open(project / "Saved" / "audio.txt", "w")


def note(*msg):
    print(*msg, file=report, flush=True)


lib = u.EditorAssetLibrary
try:
    dest = "/Game/Ferry"
    tools = u.AssetToolsHelpers.get_asset_tools()
    sources = sorted((D / "sound/render").glob("S_*.wav"))
    assert sources, "Render the waves before importing audio."
    for source in sources:
        with wave.open(str(source), "rb") as w:
            info = w.getparams()
        key = source.stem
        if lib.does_asset_exist(dest + "/" + key):
            o = u.load_asset(dest + "/" + key)
        else:
            task = u.AssetImportTask()
            task.filename = str(source)
            task.destination_path = dest
            task.automated = True
            task.save = False
            task.replace_existing = False
            tools.import_asset_tasks([task])
            o = next(asset for asset in task.get_objects() if isinstance(asset, u.SoundWave))
        loop = key in ("S_Air", "S_Pulse")
        o.set_editor_property("looping", loop)
        o.set_editor_property("compression_quality", 78)
        assert o.get_name() == key and o.get_editor_property("looping") == loop
        assert lib.save_loaded_asset(o, False), key
        note(key, info.nchannels, info.framerate, info.nframes / info.framerate, "loop", loop)
    note("SUCCESS")
except:
    note(traceback.format_exc())
    raise
