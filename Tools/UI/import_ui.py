"""Imports the drawn map (Tools/City/layout.py) and the icons (make_icons.py) into /Game/UI.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript "-script=<project>/Tools/UI/import_ui.py" -unattended -nullrhi
"""
import os
import unreal

DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "Map")
for name in ("T_CityMap", "T_Icons"):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(DIR, name + ".png")
    task.destination_path, task.automated, task.replace_existing, task.save = "/Game/UI", True, True, False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.load_asset("/Game/UI/" + name)
    for k, v in dict(srgb=True, never_stream=True, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, compression_settings=unreal.TextureCompressionSettings.TC_BC7,
                     mip_gen_settings=unreal.TextureMipGenSettings.TMGS_SHARPEN0 if name == "T_CityMap" else unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                     filter=unreal.TextureFilter.TF_TRILINEAR, address_x=unreal.TextureAddress.TA_CLAMP, address_y=unreal.TextureAddress.TA_CLAMP).items():
        tex.set_editor_property(k, v)
    assert unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
if unreal.EditorAssetLibrary.does_asset_exist("/Game/UI/T_DistrictMap"):
    unreal.EditorAssetLibrary.delete_asset("/Game/UI/T_DistrictMap")
unreal.log("[ui] imported")
