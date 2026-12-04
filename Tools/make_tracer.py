"""Creates /Game/Materials/M_Tracer: the unlit glow on bullets and muzzle flashes.

Close the editor, then:
  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/make_tracer.py -unattended -nullrhi
"""
import unreal

PATH = "/Game/Materials/M_Tracer"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
if lib.does_asset_exist(PATH):
    lib.delete_asset(PATH)
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Tracer", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
c = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0)
c.set_editor_property("constant", unreal.LinearColor(30.0, 18.0, 6.0))  # far above white, so it blooms
assert mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
lib.save_loaded_asset(m)
unreal.log("[make_tracer] ok")
