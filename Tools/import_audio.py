"""Imports the WAVs from Tools/Score/compose.ps1, Tools/mix_ambience.py and Tools/make_engine.py (Audio/*.wav) into /Game/Audio,
and the voices from Tools/Voice/make_voices.py (Audio/Voice/*.wav) into /Game/Audio/Voice.

Close the editor, then:
  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/import_audio.py -unattended -nullrhi
Re-running replaces the assets in place.
"""
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Audio")
DEST = "/Game/Audio"
LOOPS = {"MUS_Explore", "MUS_Tension", "MUS_Chase", "MUS_Menu", "AMB_Harbour", "AMB_Water", "AMB_Club", "AMB_Warehouse", "AMB_Radio", "SFX_Heartbeat", "SFX_EngineIdle", "SFX_EngineDrive"}

tasks = []
for sub in ("", "Voice"):
    folder = os.path.join(SOURCE, sub)
    for name in sorted(os.listdir(folder) if os.path.isdir(folder) else []):
        if not name.lower().endswith(".wav"):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(folder, name)
        task.destination_path = DEST + ("/" + sub if sub else "")
        task.automated = True
        task.replace_existing = True
        task.save = False
        tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

count = 0
for task in tasks:
    for path in task.imported_object_paths:
        wave = unreal.load_asset(path)
        name = wave.get_name()
        wave.set_editor_property("looping", name in LOOPS)
        if name.startswith("MUS_"):
            # A stem at zero volume must keep playing in sync, not restart when it comes back.
            wave.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        count += 1
unreal.EditorAssetLibrary.save_directory(DEST, only_if_is_dirty=False, recursive=True)
unreal.log(f"[import_audio] imported {count} sounds into {DEST}")
