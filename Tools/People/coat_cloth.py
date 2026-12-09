"""Coat tails that swing: the skirts of the two coats become Chaos Cloth (UDLClothTool::MakeCoatCloth).

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/People/coat_cloth.py" -unattended -nullrhi
Run after import_people.py or refit_bodies.py, which rebuild the coats without it. Safe to run again.
Walkers turn the simulation off (ADLWalker): a street full of them would cost too much for what it shows.
"""
import unreal

legs = unreal.load_asset("/Game/Characters/Mannequins/Rigs/PA_Mannequin")  # the hips and legs push the cloth
for name, hem in (("CoatBroad", 56.0), ("CoatSlim", 54.0)):  # the hems from build_people.py
    sk = unreal.load_asset(f"/Game/People/SK_{name}")
    n = unreal.DLClothTool.make_coat_cloth(sk, legs, 104.0, hem, 22.0, 34.0)
    assert n > 0, name
    unreal.EditorAssetLibrary.save_loaded_asset(sk, False)
    unreal.log(f"[cloth] {name}: {n} points swing")
