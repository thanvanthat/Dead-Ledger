"""Writes build_people.py's outfits into the SK_ bodies already in /Game/People, keeping their materials and every
reference to them (the cast, the dressed sleepers). Use it after changing how the clothes are cut:

  py Tools/People/build_people.py <work folder>     (export_base.py first, into the same folder)
  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/People/refit_bodies.py <work folder>"
      -EnablePlugins=GeometryScripting -unattended -nullrhi
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unreal
import outfit

WORK = sys.argv[1].replace("\\", "/").rstrip("/")
for name, source in (("CoatBroad", "SKM_Manny_Simple"), ("CoatSlim", "SKM_Quinn_Simple"), ("Uniform", "SKM_Manny_Simple"), ("WorkJacket", "SKM_Manny_Simple")):
    sk = unreal.load_asset(f"/Game/People/SK_{name}")
    ok = outfit.fit(sk, WORK, name, source)
    unreal.log(f"[refit] SK_{name}: {'ok' if ok else 'FAILED'}")
    unreal.EditorAssetLibrary.save_loaded_asset(sk)
