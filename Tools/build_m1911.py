"""A 1911 pistol made to the same grip and barrel line as Epic's SM_Pistol, in the steel and walnut of the M1911
texture pack (SourceArt/M1911Textures). The pack has no model, so the textures go on by position, not by UVs.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/build_m1911.py
      -EnablePlugins=GeometryScripting -unattended -nullrhi
Delete Content/Weapons/M1911 first.
"""
import math, os
import unreal

ROOT = "/Game/Weapons/M1911"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "M1911Textures")
tools, lib, mel = unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
P, Prim = unreal.MaterialProperty, unreal.GeometryScript_Primitives
assert not lib.does_directory_exist(ROOT) or not lib.list_assets(ROOT), "delete Content/Weapons/M1911 first"

# ------------------------------------------------ textures and materials
tasks = []
for f in sorted(os.listdir(SOURCE)):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.automated, t.replace_existing, t.save = os.path.join(SOURCE, f), ROOT, True, True, False
    tasks.append(t)
tools.import_asset_tasks(tasks)
def texture(part, kind):
    t = unreal.load_asset(f"{ROOT}/M1911_low_{part}_{kind}")
    t.set_editor_property("max_texture_size", 1024)
    t.set_editor_property("srgb", kind == "BaseColor")
    if kind != "BaseColor":
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    return t

def material(name, part, lo, hi, rough_mul, tint):
    """Mirrors one clean patch (lo..hi) of the texture along the gun's side."""
    m = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    pos = mel.create_material_expression(m, unreal.MaterialExpressionLocalPosition, -900, 0)
    uv = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -700, 0)
    uv.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    uv.set_editor_property("code", f"float2 q = P.yz / float2(10, 14) + P.x * 0.05; q = abs(frac(q * 0.5) * 2 - 1); return lerp(float2({lo[0]}, {lo[1]}), float2({hi[0]}, {hi[1]}), q);")
    ci = unreal.CustomInput(); ci.set_editor_property("input_name", "P"); uv.set_editor_property("inputs", [ci])
    assert mel.connect_material_expressions(pos, "", uv, "P")
    def sample(kind, y):
        s = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -450, y)
        s.set_editor_property("texture", texture(part, kind))
        s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if kind == "BaseColor" else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        assert mel.connect_material_expressions(uv, "", s, "UVs")
        return s
    def times(a, pin, k, y):
        x = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, y)
        x.set_editor_property("const_b", k)
        mel.connect_material_expressions(a, pin, x, "A")
        return x
    base, orm = sample("BaseColor", 0), sample("OcclusionRoughnessMetallic", 300)
    mel.connect_material_property(times(base, "RGB", tint, 0), "", P.MP_BASE_COLOR)
    mel.connect_material_property(times(orm, "G", rough_mul, 300), "", P.MP_ROUGHNESS)
    mel.connect_material_property(orm, "B", P.MP_METALLIC)
    mel.recompile_material(m)
    return m

# Slide: the plain patch top right. Grip: the walnut side (right half of the sheet).
MATS = [material("M_Steel", "Slide", (0.62, 0.04), (0.95, 0.26), 1.0, 0.55), material("M_Walnut", "Grip", (0.52, 0.45), (0.88, 0.93), 1.0, 1.3)]

# ------------------------------------------------ shape: barrel along +Y, up +Z, cm
dm = unreal.DynamicMesh()
opt = unreal.GeometryScriptPrimitiveOptions()
opt.set_editor_property("polygroup_mode", unreal.GeometryScriptPrimitivePolygroupMode.PER_FACE)
V = unreal.Vector
SIDE = unreal.MathLibrary.make_rot_from_xy(V(0, 1, 0), V(0, 0, 1))    # profile in (y, z), pulled along x
ALONG = unreal.MathLibrary.make_rot_from_xy(V(0, 0, 1), V(1, 0, 0))   # profile in (z, x), pulled along y
CENTER, BASE = unreal.GeometryScriptPrimitiveOriginMode.CENTER, unreal.GeometryScriptPrimitiveOriginMode.BASE

def pull(points, length, rot, at, mat, origin):
    part = unreal.DynamicMesh()
    Prim.append_simple_extrude_polygon(part, opt, unreal.Transform(location=at, rotation=rot), [unreal.Vector2D(*p) for p in points], length, 0, True, origin)
    unreal.GeometryScript_Materials.enable_material_i_ds(part)
    unreal.GeometryScript_Materials.remap_material_i_ds(part, 0, mat)
    unreal.GeometryScript_MeshEdits.append_mesh(dm, part, unreal.Transform())

side = lambda pts, width, mat=0, x=0.0: pull(pts, width, SIDE, V(x, 0, 0), mat, CENTER)
def along(y0, y1, z, hz, hx, chamfer, mat=0):
    c = chamfer
    pts = [(-hz, -hx), (hz - c, -hx), (hz, -hx + c), (hz, hx - c), (hz - c, hx), (-hz, hx)]
    pull(pts, y1 - y0, ALONG, V(0, y0, z), mat, BASE)
def rod(y0, y1, z, r, mat=0):
    pull([(r * math.cos(a * math.pi / 8), r * math.sin(a * math.pi / 8)) for a in range(16)], y1 - y0, ALONG, V(0, y0, z), mat, BASE)

along(-3.6, 19.4, 9.9, 1.75, 1.25, 0.75)                      # slide
for i in range(7):
    along(-3.2 + i * 0.42, -3.0 + i * 0.42, 9.6, 1.1, 1.36, 0.1)  # cocking grooves
rod(19.2, 19.75, 9.9, 1.05); rod(19.3, 20.4, 9.9, 0.72)       # bushing and barrel
rod(13.0, 19.5, 8.2, 0.55)                                    # recoil spring plug
along(-2.9, -1.9, 11.9, 0.35, 0.8, 0.1); along(17.8, 18.5, 11.85, 0.3, 0.18, 0.05)  # sights
side([(-4.4, 6.9), (-3.2, 6.1), (3.4, 5.6), (3.9, 6.2), (12.6, 6.2), (13.2, 6.8), (13.2, 8.3), (-3.8, 8.3)], 2.1)  # frame
side([(-6.0, 8.6), (-5.6, 7.8), (-3.6, 7.2), (-3.4, 8.2)], 1.3)   # beavertail
side([(-4.9, 10.6), (-4.6, 8.6), (-3.5, 8.4), (-3.5, 9.8)], 0.8)  # hammer
side([(-3.6, 7.4), (3.6, 6.4), (1.2, -5.6), (-4.9, -5.9), (-4.6, -3.0)], 1.9)       # grip frame
side([(-4.7, -5.8), (1.1, -5.5), (1.5, -6.1), (-4.9, -6.4)], 1.7)                  # magazine foot
for x in (-1.12, 1.12):                                                             # walnut
    side([(-2.6, 5.2), (2.2, 5.0), (2.5, 4.4), (0.5, -4.9), (-0.1, -5.4), (-4.0, -5.4), (-4.1, -3.2)], 0.5, 1, x)
    side([(-2.2, 4.4), (1.8, 4.2), (0.0, -4.6), (-3.4, -4.6), (-3.5, -3.0)], 0.8, 1, x)
side([(3.5, 6.3), (4.0, 6.3), (4.4, 3.6), (4.0, 3.3), (3.6, 4.8)], 0.7)             # trigger
guard = [(3.2, 5.0), (3.4, 3.2), (4.6, 2.5), (6.4, 2.6), (7.6, 3.6), (8.3, 6.3)]     # trigger guard, as a strip
for (a, b), (c, d) in zip(guard[:-1], guard[1:]):
    l = math.hypot(c - a, d - b); nx, nz = (d - b) / l * 0.25, -(c - a) / l * 0.25
    side([(a - nx, b - nz), (c - nx, d - nz), (c + nx, d + nz), (a + nx, b + nz)], 0.9)
for x in (-1.15, 1.15):
    side([(-3.0, 7.8), (-1.2, 7.9), (-1.0, 8.5), (-2.8, 8.6)], 0.25, 0, x)          # safety, slide stop
    side([(2.2, 7.4), (5.4, 7.5), (5.4, 8.1), (2.2, 8.1)], 0.25, 0, x)

split = unreal.GeometryScriptSplitNormalsOptions()
split.set_editor_property("opening_angle_deg", 25.0)
unreal.GeometryScript_Normals.compute_split_normals(dm, split, unreal.GeometryScriptCalculateNormalsOptions())
o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
o.enable_recompute_normals, o.enable_recompute_tangents, o.enable_nanite, o.enable_collision = False, False, False, False
unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, ROOT + "/SM_M1911", o)
sm = unreal.load_asset(ROOT + "/SM_M1911")
sm.set_editor_property("static_materials", [unreal.StaticMaterial(m, n) for m, n in zip(MATS, ("Steel", "Walnut"))])
lib.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
b = sm.get_bounding_box()
unreal.log(f"[m1911] {dm.get_triangle_count()} triangles, {b.min} to {b.max}")
assert 19 < b.max.y < 22
