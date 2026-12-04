"""Moves the people already in /Game/People onto the fabric materials, without remaking them.

  py Tools/People/make_fabric.py <work folder>
  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/People/refit_fabric.py <work folder>" -unattended -nullrhi

Builds M_Wool (the coats, tinted per person by "Paint Tint") and M_Cotton (shirts, slacks, the uniform's navy...), then
hands everything that used the old flat M_Coat / M_Cloth over to them and deletes the old two. Run it once.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unreal
import fabric

WORK, ROOT = sys.argv[1].replace("\\", "/").rstrip("/"), "/Game/People"
lib = unreal.EditorAssetLibrary
weave, folds = fabric.import_maps(WORK, ROOT + "/Textures")
for old, new, param, color, rough in (("M_Coat", "M_Wool", "Paint Tint", (0.06, 0.05, 0.04), 0.82),
                                      ("M_Cloth", "M_Cotton", "Color", (0.02, 0.02, 0.024), 0.88)):
    m = fabric.build(new, ROOT + "/Materials", param, color, rough, weave, folds)
    was = f"{ROOT}/Materials/{old}"
    if lib.does_asset_exist(was):
        users = lib.find_package_referencers_for_asset(was)
        ok = lib.consolidate_assets(m, [unreal.load_asset(was)])
        unreal.log(f"[fabric] {old} -> {new}: {len(users)} users moved over, {ok}")
lib.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
