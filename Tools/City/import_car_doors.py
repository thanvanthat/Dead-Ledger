"""Locke's car, the parts he gets in by: SM_VintageShell (the body you see, doors cut out, a cabin behind) and
SM_VintageDoorL / SM_VintageDoorR (pivoted on their hinges). After build_vintage_car.py and import_vintage_car.py:

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/import_car_doors.py <work folder>"
      -EnablePlugins=GeometryScripting -unattended -nullrhi
Safe to run again. No collision on these: SM_VintageBody, whole, stays the car's collision.
"""
import json, sys
import unreal

WORK, DEST = sys.argv[1], "/Game/Vehicles"
lib = unreal.EditorAssetLibrary
# Same order as SLOT in build_vintage_car.py; import_vintage_car.py made them.
SLOTS = [unreal.load_asset(f"{DEST}/MI_Vintage_{n}") for n in ("Springs", "Black", "Paint", "Canvas", "Chrome", "Tyre", "Lamps")]
assert all(SLOTS), "run import_vintage_car.py first"


def build(name):
    d = json.load(open(f"{WORK}/city_{name}.json"))
    b = unreal.GeometryScriptSimpleMeshBuffers()
    b.vertices = [unreal.Vector(*x) for x in d["v"]]
    b.normals = [unreal.Vector(*x) for x in d["n"]]
    b.uv0 = [unreal.Vector2D(*x) for x in d["uv"]]
    b.triangles = [unreal.IntVector(*x) for x in d["t"]]
    dm = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, 0)
    unreal.GeometryScript_Materials.enable_material_i_ds(dm)
    ids = unreal.GeometryScript_List.convert_array_to_index_list(d["m"], unreal.GeometryScriptIndexType.MATERIAL_ID)
    unreal.GeometryScript_Materials.set_all_triangle_material_i_ds(dm, ids[0] if isinstance(ids, tuple) else ids)
    path = f"{DEST}/SM_{name}"
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    o.enable_recompute_normals, o.enable_recompute_tangents, o.enable_nanite, o.enable_collision = False, True, False, False
    unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
    sm = unreal.load_asset(path)
    sm.set_editor_property("static_materials", [unreal.StaticMaterial(SLOTS[i], f"Slot{i}") for i in d["slots"]])
    lib.save_loaded_asset(sm, False)
    unreal.log(f"[car] {path}: {len(d['t'])} triangles")


for name in ("VintageShell", "VintageDoorL", "VintageDoorR"):
    build(name)
car = json.load(open(f"{WORK}/vintage_car.json"))
unreal.log(f"[car] door hinges {car['door_hinges']} (DLVintage::Hinge in DLCar.h)")
