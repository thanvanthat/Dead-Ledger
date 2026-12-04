"""Brings Locke's car into /Game/Vehicles: the meshes build_vintage_car.py wrote, its texture and its materials.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/import_vintage_car.py <work folder>"
      -EnablePlugins=GeometryScripting -unattended -nullrhi
Safe to run again: it replaces what it made. Then Tools/City/park_vintage_cars.py puts it along the kerbs.

"1930s vintage car" by NimZeWarhog, from Fab, under Creative Commons Attribution (CC-BY). The credit is in the README.
"""
import json, os, sys
import unreal

WORK, DEST = sys.argv[1], "/Game/Vehicles"
lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
if lib.does_directory_exist(DEST):
    lib.delete_directory(DEST)

# The painted texture the whole car is drawn from.
task = unreal.AssetImportTask()
task.filename = os.path.join(PROJECT, "SourceArt", "VintageCar", "car_texture.png")
task.destination_path, task.destination_name, task.automated, task.replace_existing, task.save = DEST, "T_VintageCar", True, True, False
tools.import_asset_tasks([task])
atlas = unreal.load_asset(DEST + "/T_VintageCar")


def node(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


# One material for every part: the texture (or a plain colour) tinted, with its own shine, and a glow for the lamps.
m = tools.create_asset("M_VintageCar", DEST, unreal.Material, unreal.MaterialFactoryNew())
tex = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name="Atlas", texture=atlas)
col = node(m, unreal.MaterialExpressionVectorParameter, -900, 260, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
use = node(m, unreal.MaterialExpressionScalarParameter, -900, 380, parameter_name="UseAtlas", default_value=1.0)
# Repaint: the blue of the bodywork becomes another colour, keeping its shading; glass, chrome and lamps stay.
paint = node(m, unreal.MaterialExpressionVectorParameter, -1200, 560, parameter_name="Paint", default_value=unreal.LinearColor(0.16, 0.22, 0.6, 1))
paint_on = node(m, unreal.MaterialExpressionScalarParameter, -1200, 680, parameter_name="Repaint", default_value=0.0)
REPAINT = """
float k = saturate(((Tex.b - max(Tex.r, Tex.g)) / max(Tex.b, 0.001) - 0.25) * 12) * On;
float l = dot(Tex, float3(0.3, 0.59, 0.11));
return lerp(Tex, Paint * min(l / 0.067, 1.5), k);"""
# k: how blue a texel is for its brightness, so the dark and the light blues both go (glass and chrome stay).
# 0.067 is the luminance of the body's main blue (0.022, 0.041, 0.305): there the car is exactly Paint.
repaint = node(m, unreal.MaterialExpressionCustom, -800, 0, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Repaint", code=REPAINT)
cin = []
for n in ("Tex", "Paint", "On"):
    ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); cin.append(ci)
repaint.set_editor_property("inputs", cin)
mel.connect_material_expressions(tex, "RGB", repaint, "Tex"); mel.connect_material_expressions(paint, "", repaint, "Paint"); mel.connect_material_expressions(paint_on, "", repaint, "On")
tinted = node(m, unreal.MaterialExpressionMultiply, -600, 60)
mel.connect_material_expressions(repaint, "", tinted, "A"); mel.connect_material_expressions(col, "", tinted, "B")
base = node(m, unreal.MaterialExpressionLinearInterpolate, -400, 140)
mel.connect_material_expressions(col, "", base, "A"); mel.connect_material_expressions(tinted, "", base, "B"); mel.connect_material_expressions(use, "", base, "Alpha")
mel.connect_material_property(base, "", P.MP_BASE_COLOR)
glow = node(m, unreal.MaterialExpressionScalarParameter, -600, 480, parameter_name="Glow", default_value=0.0)
emit = node(m, unreal.MaterialExpressionMultiply, -400, 420)
mel.connect_material_expressions(base, "", emit, "A"); mel.connect_material_expressions(glow, "", emit, "B")
mel.connect_material_property(emit, "", P.MP_EMISSIVE_COLOR)
for i, (name, v, prop) in enumerate((("Metallic", 0.0, P.MP_METALLIC), ("Roughness", 0.5, P.MP_ROUGHNESS))):
    mel.connect_material_property(node(m, unreal.MaterialExpressionScalarParameter, -400, 600 + i * 100, parameter_name=name, default_value=v), "", prop)
mel.recompile_material(m)


def instance(name, color=(1, 1, 1), atlas_on=True, metallic=0.0, rough=0.5):
    mi = tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, m)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "UseAtlas", 1.0 if atlas_on else 0.0)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    return mi


# Same order as SLOT in build_vintage_car.py. Values from the model's own materials, the chrome made a true chrome.
SLOTS = [instance("MI_Vintage_Springs", (0.049, 0.048, 0.057), False, 0.0, 0.9),
         instance("MI_Vintage_Black", (0.01, 0.01, 0.012), False, 0.6, 0.4),
         instance("MI_Vintage_Paint", (1, 1, 1), True, 0.3, 0.32),
         instance("MI_Vintage_Canvas", (0.40, 0.37, 0.28), False, 0.0, 0.92),
         instance("MI_Vintage_Chrome", (0.80, 0.80, 0.82), False, 1.0, 0.12),
         instance("MI_Vintage_Tyre", (1, 1, 1), True, 0.0, 0.85),
         instance("MI_Vintage_Lamps", (1, 1, 1), True, 0.2, 0.2)]

# Paint for the parked cars and the cabs (slot 2 swapped per car). Black was most of what was on the road.
PAINTS = {"Black": (0.012, 0.012, 0.014), "Maroon": (0.085, 0.012, 0.012), "Green": (0.012, 0.042, 0.024),
          "Grey": (0.075, 0.08, 0.085), "Cream": (0.42, 0.37, 0.26), "Taxi": (0.9, 0.6, 0.02)}
for name, rgb in PAINTS.items():
    mi = instance("MI_Vintage_Paint" + name, (1, 1, 1), True, 0.3, 0.3)
    mel.set_material_instance_vector_parameter_value(mi, "Paint", unreal.LinearColor(*rgb, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "Repaint", 1.0)


def build(name, solid, nanite=False):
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
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    o.enable_recompute_normals, o.enable_recompute_tangents, o.enable_nanite, o.enable_collision = False, True, nanite, solid
    path = f"{DEST}/SM_{name}"
    unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
    sm = unreal.load_asset(path)
    sm.set_editor_property("static_materials", [unreal.StaticMaterial(SLOTS[i], f"Slot{i}") for i in d["slots"]])
    if solid:
        sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    return sm


build("VintageBody", True)
build("VintageWheel", False)
build("VintageParked", True, nanite=True)  # hundreds of them along the kerbs
lib.save_directory(DEST, only_if_is_dirty=False, recursive=True)
unreal.log("[car] imported to " + DEST)
