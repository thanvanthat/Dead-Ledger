"""Step 2 of the city dressing: brick, wet asphalt, glass and neon materials, and everything build_city.py made.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/dress_district.py <work folder>"
      -EnablePlugins=GeometryScripting -unattended -nullrhi
Delete Content/City first. Safe to run again: it replaces the map's Dressing folder and leaves the rest alone.
Run it after Tools/build_pier_district.py, which makes the map from scratch.
"""
import glob, json, os, sys
import unreal

WORK, ROOT, MAP = sys.argv[1], "/Game/City", "/Game/Maps/PierDistrict"
lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
P = unreal.MaterialProperty
assert not lib.does_directory_exist(ROOT) or not lib.list_assets(ROOT), "delete Content/City first, then run this"


def log(m):
    unreal.log("[city] " + m)


# ---------------------------------------------------------------- materials

NOISE = """
struct FN {
  static float h(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
  static float v(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); }
  static float fbm(float2 p) { return 0.5 * v(p) + 0.3 * v(p * 2.17 + 7) + 0.2 * v(p * 4.7 + 19); }
};
float3 A = abs(N); float2 uv; float3 U, V;
if (A.z > 0.7) { uv = WP.xy; U = float3(1, 0, 0); V = float3(0, 1, 0); }
else if (A.x > A.y) { uv = WP.yz; U = float3(0, 1, 0); V = float3(0, 0, 1); }
else { uv = WP.xz; U = float3(1, 0, 0); V = float3(0, 0, 1); }
float px = max(fwidth(uv.x), fwidth(uv.y));   // size of a pixel in cm: detail fades out before it can shimmer
"""

WALL = NOISE + """
float2 size = Brick > 0.5 ? float2(23, 7.6) : float2(240, 160); float gap = Brick > 0.5 ? 0.9 : 1.2;
float row = floor(uv.y / size.y); float x = uv.x + (Brick > 0.5 ? fmod(abs(row), 2) * size.x * 0.5 : 0);
float2 f = float2(frac(x / size.x), frac(uv.y / size.y)) * size; float id = FN::h(float2(floor(x / size.x), row) + 3.7);
float2 d = min(f, size - f); float fade = saturate(1.6 - px / (Brick > 0.5 ? 2.2 : 12));
float joint = (1 - smoothstep(gap * 0.4, gap, min(d.x, d.y))) * fade;
float dirt = FN::fbm(uv * 0.006); float fine = FN::v(uv * 0.45) * saturate(1.5 - px);
float3 c = C * lerp(1, 0.72 + 0.56 * id, (Brick > 0.5 ? 1 : 0.35) * fade) * (0.75 + 0.5 * dirt) * (0.9 + 0.2 * fine);
c = lerp(c, Brick > 0.5 ? C * 0.45 + 0.012 : C * 0.4, joint);
float low = exp(-max(WP.z, 0) / 120); float run = FN::v(float2(uv.x * 0.045, uv.y * 0.0015));
c *= 1 - 0.45 * low - 0.35 * smoothstep(0.55, 0.9, run);
float2 edge = (smoothstep(0, 1.6, f) - smoothstep(size - 1.6, size, f) - 1) * 0 + (f < size * 0.5 ? -1 : 1) * (1 - smoothstep(gap * 0.5, gap * 1.8, d));
OutN = normalize(N + (U * edge.x + V * edge.y) * 0.55 * fade + (U * (FN::v(uv * 0.3) - 0.5) + V * (FN::v(uv * 0.3 + 50) - 0.5)) * 0.10 * saturate(1.5 - px));
OutR = saturate(0.86 - 0.28 * low + 0.1 * (dirt - 0.5) - 0.12 * smoothstep(0.5, 0.9, run));
return c;
"""

ASPHALT = NOISE + """
float near = saturate(1.6 - px * 0.7); float grain = FN::v(uv * 0.9) * near;
float patch = FN::fbm(uv * 0.0022 + 4); float wet = smoothstep(0.50, 0.60, FN::fbm(uv * 0.0035 + 11));
float crack = (1 - smoothstep(0.0, 0.035, abs(FN::fbm(uv * 0.007 + 31) - 0.5))) * near;
float3 c = C * (0.65 + 0.7 * patch) * (0.75 + 0.5 * grain) * (1 - 0.5 * crack);
c *= lerp(1, 0.5, wet);
OutN = normalize(N + (U * (FN::v(uv * 0.7) - 0.5) + V * (FN::v(uv * 0.7 + 90) - 0.5)) * 0.35 * near * (1 - wet));
OutR = lerp(0.48 - 0.12 * patch, 0.05, wet);
return c;
"""

PAVING = NOISE + """
float2 size = float2(92, 92); float2 f = frac(uv / size) * size; float2 d = min(f, size - f);
float fade = saturate(1.6 - px / 6); float joint = (1 - smoothstep(0.6, 1.6, min(d.x, d.y))) * fade;
float id = FN::h(floor(uv / size)); float wet = smoothstep(0.55, 0.66, FN::fbm(uv * 0.005 + 23));
float3 c = C * (0.82 + 0.36 * id) * (0.75 + 0.5 * FN::fbm(uv * 0.02)) * (1 - 0.6 * joint) * lerp(1, 0.6, wet);
OutN = normalize(N + (U * (FN::v(uv * 0.5) - 0.5) + V * (FN::v(uv * 0.5 + 40) - 0.5)) * 0.2 * saturate(1.5 - px));
OutR = lerp(0.62, 0.10, wet);
return c;
"""

PLANKS = NOISE + """
float w = 26; float2 q = Across > 0.5 ? uv.yx : uv; float id = FN::h(float2(floor(q.y / w), 5.1)); float f = frac(q.y / w) * w; float d = min(f, w - f);
float near = saturate(1.6 - px / 3); float joint = (1 - smoothstep(0.5, 1.4, d)) * near;
float grain = FN::fbm(float2(q.x * 0.02 + id * 60, q.y * 0.5));
float3 c = C * (0.7 + 0.6 * id) * (0.6 + 0.8 * grain) * (1 - 0.8 * joint);
OutN = normalize(N + (Across > 0.5 ? U : V) * (f < w * 0.5 ? -1 : 1) * (1 - smoothstep(0.5, 2.5, d)) * 0.5 * near);
OutR = 0.55 + 0.25 * grain;
return c;
"""

CORRUGATED = NOISE + """
float near = saturate(1.6 - px / 5); float rust = smoothstep(0.52, 0.72, FN::fbm(uv * 0.012) + 0.18 * exp(-max(frac(WP.z / 260) * 260, 0) / 40));
float s = A.z > 0.7 ? 0 : cos(uv.x * 6.28318 / 22) * near;
float3 c = lerp(C * (0.8 + 0.3 * FN::fbm(uv * 0.03)), float3(0.07, 0.028, 0.012), rust) * (A.z > 0.7 ? 1 : 0.88 + 0.12 * sin(uv.x * 6.28318 / 22) * near);
OutN = normalize(N + U * s * 0.7);
OutR = lerp(0.42, 0.85, rust);
return c;
"""

# A building's plain walls. From close up they are brick or stone behind the real windows; past 75 m the
# window meshes are no longer drawn and painted ones take over.
BODY = WALL.replace("return c;", """
float away = smoothstep(7000, 8300, distance(WP, Cam)); float2 wsize = float2(270, 320); float2 wcell = floor(uv / wsize); float2 wf = frac(uv / wsize) * wsize;
float inside = step(76, wf.x) * step(wf.x, 194) * step(78, wf.y) * step(wf.y, 254) * step(A.z, 0.5) * step(380, WP.z) * away;
float lit = step(1 - Share, FN::h(wcell + floor(WP.xy / 2600) * 13 + 1.3));
OutE = (FN::h(wcell + 9) > 0.25 ? float3(1.0, 0.62, 0.28) : float3(0.45, 0.65, 1.0)) * (0.5 + 0.5 * FN::h(wcell + 4)) * inside * lit * 1.3;
OutR = lerp(OutR, 0.12, inside * (1 - lit));
return lerp(c, c * 0.15, inside);
""")

FAR_FACADE = NOISE + """
float2 size = float2(270, 320); float2 cell = floor(uv / size); float2 f = frac(uv / size) * size;
float inside = step(76, f.x) * step(f.x, 194) * step(78, f.y) * step(f.y, 254) * step(A.z, 0.5) * step(380, WP.z + Lift);
float r = FN::h(cell + floor(WP.xy / 2600) * 13 + 1.3); float lit = step(1 - Share, r);
float frame = inside * (1 - smoothstep(2, 4, abs(f.x - 135)) * smoothstep(2, 4, abs(f.y - 166)));
float3 glow = (FN::h(cell + 9) > 0.25 ? float3(1.0, 0.62, 0.28) : float3(0.45, 0.65, 1.0)) * (0.5 + 0.5 * FN::h(cell + 4)) * saturate(0.35 + (f.y - 78) / 176);
OutE = glow * inside * lit * (1 - frame) * Glow;
OutN = N; OutR = lerp(0.85, 0.12, inside * (1 - lit));
float3 c = C * (0.75 + 0.5 * FN::fbm(uv * 0.004)); float ledge = step(f.y, 14) * step(A.z, 0.5);
return lerp(c, C * 0.12, inside) * (1 + 0.4 * ledge);
"""


def new_material(name):
    return tools.create_asset(name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())


def node(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def coded(name, code, scalars=(), emissive=False):
    """A material whose surface is written in HLSL, in world space: no textures and no UVs to lay out."""
    m = new_material(name)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    ins = [("WP", node(m, unreal.MaterialExpressionWorldPosition, -900, 0)), ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -900, 120)),
           ("C", node(m, unreal.MaterialExpressionVectorParameter, -900, 240, parameter_name="Color", default_value=unreal.LinearColor(0.05, 0.05, 0.05, 1)))]
    if "Cam" in code:
        ins.append(("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -900, 320)))
    for i, (k, v) in enumerate(scalars):
        ins.append((k, node(m, unreal.MaterialExpressionScalarParameter, -900, 420 + i * 100, parameter_name=k, default_value=v)))
    c = node(m, unreal.MaterialExpressionCustom, -400, 0, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description=name)
    cin = []
    for k, _ in ins:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", k); cin.append(ci)
    c.set_editor_property("inputs", cin)
    outs = []
    for k, t in [("OutN", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("OutR", unreal.CustomMaterialOutputType.CMOT_FLOAT1)] + ([("OutE", unreal.CustomMaterialOutputType.CMOT_FLOAT3)] if emissive else []):
        co = unreal.CustomOutput(); co.set_editor_property("output_name", k); co.set_editor_property("output_type", t); outs.append(co)
    c.set_editor_property("additional_outputs", outs)
    for k, e in ins:
        assert mel.connect_material_expressions(e, "", c, k), (name, k)
    mel.connect_material_property(c, "return", P.MP_BASE_COLOR) or mel.connect_material_property(c, "", P.MP_BASE_COLOR)
    assert mel.connect_material_property(c, "OutN", P.MP_NORMAL) and mel.connect_material_property(c, "OutR", P.MP_ROUGHNESS), name
    if emissive:
        assert mel.connect_material_property(c, "OutE", P.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


def plain(name, rough, metallic=0.0, emissive=0.0, two_sided=False, blinds=False):
    m = new_material(name)
    m.set_editor_property("two_sided", two_sided)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    c = node(m, unreal.MaterialExpressionVectorParameter, -700, 0, parameter_name="Color", default_value=unreal.LinearColor(0.1, 0.1, 0.1, 1))
    src = c
    if blinds:  # a lit room: brighter at the top, slatted blind half down, each window its own brightness
        uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1300, 200)
        wp = node(m, unreal.MaterialExpressionWorldPosition, -1300, 320)
        k = node(m, unreal.MaterialExpressionCustom, -1000, 200, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="Blinds", code="""
float3 q = floor(WP / float3(45, 45, 160)); float r = frac(sin(dot(q, float3(12.9, 78.2, 37.7))) * 43758.5);
float drop = 0.25 + 0.6 * r; float slat = UV.y < drop ? 0.45 + 0.4 * step(0.35, frac(UV.y * 22)) : 1;
return slat * (0.35 + 0.65 * smoothstep(1.1, 0.1, UV.y)) * (0.45 + 0.75 * r) * smoothstep(0, 0.06, min(UV.x, 1 - UV.x));""")
        cin = []
        for n in ("UV", "WP"):
            ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); cin.append(ci)
        k.set_editor_property("inputs", cin)
        mel.connect_material_expressions(uv, "", k, "UV"); mel.connect_material_expressions(wp, "", k, "WP")
        src = node(m, unreal.MaterialExpressionMultiply, -500, 60)
        mel.connect_material_expressions(c, "", src, "A"); mel.connect_material_expressions(k, "", src, "B")
    if emissive:
        e = node(m, unreal.MaterialExpressionMultiply, -300, 100)
        s = node(m, unreal.MaterialExpressionScalarParameter, -500, 200, parameter_name="Glow", default_value=emissive)
        mel.connect_material_expressions(src, "", e, "A"); mel.connect_material_expressions(s, "", e, "B")
        mel.connect_material_property(e, "", P.MP_EMISSIVE_COLOR)
        mel.connect_material_property(node(m, unreal.MaterialExpressionConstant, -300, 300, r=0.02), "", P.MP_BASE_COLOR)
    else:
        mel.connect_material_property(src, "", P.MP_BASE_COLOR)
    mel.connect_material_property(node(m, unreal.MaterialExpressionConstant, -300, 400, r=rough), "", P.MP_ROUGHNESS)
    if metallic:
        mel.connect_material_property(node(m, unreal.MaterialExpressionConstant, -300, 480, r=metallic), "", P.MP_METALLIC)
    mel.recompile_material(m)
    return m


def water():
    m = new_material("M_Water")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    n = lib.duplicate_loaded_asset(unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n"), ROOT + "/Materials/T_Water_N")
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1500, 0)
    xy = node(m, unreal.MaterialExpressionComponentMask, -1300, 0, r=True, g=True, b=False, a=False)
    mel.connect_material_expressions(wp, "", xy, "")
    layers = []
    for i, (scale, sx, sy) in enumerate(((0.0011, 0.012, 0.006), (0.0031, -0.016, 0.011))):
        mul = node(m, unreal.MaterialExpressionMultiply, -1100, i * 260, const_b=scale)
        mel.connect_material_expressions(xy, "", mul, "A")
        pan = node(m, unreal.MaterialExpressionPanner, -900, i * 260, speed_x=sx, speed_y=sy)
        mel.connect_material_expressions(mul, "", pan, "Coordinate")
        t = node(m, unreal.MaterialExpressionTextureSample, -700, i * 260, texture=n, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_expressions(pan, "", t, "UVs")
        layers.append(t)
    add = node(m, unreal.MaterialExpressionAdd, -400, 100)
    mel.connect_material_expressions(layers[0], "RGB", add, "A"); mel.connect_material_expressions(layers[1], "RGB", add, "B")
    flat = node(m, unreal.MaterialExpressionMultiply, -250, 100)
    mel.connect_material_expressions(add, "", flat, "A")
    mel.connect_material_expressions(node(m, unreal.MaterialExpressionConstant3Vector, -400, 260, constant=unreal.LinearColor(0.35, 0.35, 1, 1)), "", flat, "B")
    mel.connect_material_property(flat, "", P.MP_NORMAL)
    mel.connect_material_property(node(m, unreal.MaterialExpressionVectorParameter, -400, 380, parameter_name="Color", default_value=unreal.LinearColor(0.004, 0.009, 0.016, 1)), "", P.MP_BASE_COLOR)
    mel.connect_material_property(node(m, unreal.MaterialExpressionConstant, -300, 500, r=0.06), "", P.MP_ROUGHNESS)
    mel.recompile_material(m)
    return m


def instance(name, parent, color=None, **scalars):
    mi = tools.create_asset(name, ROOT + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    if color:
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color, 1))
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    return mi


M_WALL, M_ASPHALT, M_PAVE = coded("M_Wall", WALL, [("Brick", 1.0)]), coded("M_Asphalt", ASPHALT), coded("M_Paving", PAVING)
M_PLANK, M_CORR = coded("M_Planks", PLANKS, [("Across", 0.0)]), coded("M_Corrugated", CORRUGATED)
M_BODY = coded("M_Body", BODY, [("Brick", 1.0), ("Share", 0.14)], emissive=True)
M_FAR = coded("M_FarFacade", FAR_FACADE, [("Share", 0.12), ("Glow", 1.2), ("Lift", 0.0)], emissive=True)
M_PLAIN, M_GLOSS, M_METAL = plain("M_Plain", 0.8), plain("M_Gloss", 0.12), plain("M_MetalTrim", 0.35, 1.0)
M_GLOW, M_ROOM, M_CLOTH = plain("M_Glow", 0.5, emissive=6.0), plain("M_LitRoom", 0.15, emissive=0.9, blinds=True), plain("M_Canvas", 0.9, two_sided=True)
M_WATER = water()

# The blockout's own instances keep their names and colours and get real surfaces.
def reparent(name, parent, color=None, **scalars):
    mi = unreal.load_asset("/Game/Materials/" + name)
    mel.set_material_instance_parent(mi, parent)
    if color:
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color, 1))
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    lib.save_loaded_asset(mi)

reparent("MI_Asphalt", M_ASPHALT, (0.028, 0.029, 0.032))
reparent("MI_Concrete", M_WALL, (0.10, 0.098, 0.095), Brick=0.0)
reparent("MI_Brick", M_WALL, (0.13, 0.052, 0.036), Brick=1.0)
reparent("MI_DarkFacade", M_WALL, (0.062, 0.052, 0.050), Brick=1.0)
reparent("MI_VelvetRoom", M_WALL, (0.075, 0.018, 0.050), Brick=0.0)
reparent("MI_Precinct", M_WALL, (0.085, 0.092, 0.105), Brick=0.0)
reparent("MI_PierWood", M_PLANK, (0.085, 0.060, 0.042), Across=1.0)
reparent("MI_Crate", M_PLANK, (0.17, 0.115, 0.065), Across=0.0)
reparent("MI_Metal", M_PLAIN, (0.022, 0.022, 0.024))
reparent("MI_Water", M_WATER, (0.004, 0.009, 0.016))
for n in ("Red", "Blue", "Green"):
    reparent("MI_Container" + n, M_CORR)
for n in ("Pink", "Blue", "Green"):
    reparent("MI_Sign" + n, M_GLOW, Glow=1.6)

# Same order as the slot constants in build_city.py.
SLOTS = [
    instance("MI_Stone", M_WALL, (0.115, 0.110, 0.102), Brick=0.0), instance("MI_Iron", M_PLAIN, (0.014, 0.014, 0.016)), instance("MI_Glass", M_GLOSS, (0.006, 0.008, 0.011)),
    instance("MI_RoomWarm", M_ROOM, (1.0, 0.58, 0.24)), instance("MI_RoomCool", M_ROOM, (0.50, 0.68, 1.0)), instance("MI_Door", M_PLANK, (0.070, 0.034, 0.018), Across=1.0),
    instance("MI_CanvasRed", M_CLOTH, (0.16, 0.014, 0.018)), instance("MI_CanvasGreen", M_CLOTH, (0.014, 0.055, 0.035)), instance("MI_Paint", M_PLAIN, (0.32, 0.31, 0.27)),
    instance("MI_Paving", M_PAVE, (0.085, 0.084, 0.082)), instance("MI_Brass", M_METAL, (0.55, 0.40, 0.14)), instance("MI_Tar", M_PLAIN, (0.012, 0.012, 0.012)),
    instance("MI_CarBlack", M_GLOSS, (0.010, 0.010, 0.012)), instance("MI_CarBlue", M_GLOSS, (0.012, 0.022, 0.045)), instance("MI_Rubber", M_PLAIN, (0.008, 0.008, 0.008)),
    instance("MI_Chrome", M_METAL, (0.62, 0.62, 0.64)), instance("MI_LampGlow", M_GLOW, (1.0, 0.55, 0.22), Glow=9.0), instance("MI_Paper", M_CLOTH, (0.24, 0.21, 0.15)),
    instance("MI_Tarp", M_CLOTH, (0.075, 0.072, 0.066)), instance("MI_RedPaint", M_PLAIN, (0.20, 0.016, 0.012)),
    instance("MI_Leaf", M_CLOTH, (0.018, 0.032, 0.014)), instance("MI_White", M_WALL, (0.22, 0.21, 0.19), Brick=0.0), instance("MI_Moss", M_PLAIN, (0.02, 0.028, 0.016))]
GRASS = instance("MI_Grass", M_PLAIN, (0.014, 0.022, 0.011))
# Plain blocks and what they are made of, for the instances in layout.json.
BLOCKS = {"Slab": SLOTS[9], "Asphalt": unreal.load_asset("/Game/Materials/MI_Asphalt"), "Grass": GRASS, "Path": instance("MI_Gravel", M_PLAIN, (0.07, 0.062, 0.05)), "RoofCap": SLOTS[11], "Dash": SLOTS[8],
          "Deck": unreal.load_asset("/Game/Materials/MI_PierWood"), "Rail": SLOTS[0], "Blocker": None, "Solid": None,
          "BodyRed": instance("MI_BodyRed", M_BODY, (0.13, 0.052, 0.036)), "BodyBrown": instance("MI_BodyBrown", M_BODY, (0.105, 0.068, 0.048)), "BodySoot": instance("MI_BodySoot", M_BODY, (0.058, 0.050, 0.048)),
          "BodyStone": instance("MI_BodyStone", M_BODY, (0.115, 0.108, 0.098), Brick=0.0), "BodyGrey": instance("MI_BodyGrey", M_BODY, (0.085, 0.088, 0.095), Brick=0.0, Share=0.2),
          "ContainerR": unreal.load_asset("/Game/Materials/MI_ContainerRed"), "ContainerG": unreal.load_asset("/Game/Materials/MI_ContainerGreen"), "ContainerB": unreal.load_asset("/Game/Materials/MI_ContainerBlue")}


# ---------------------------------------------------------------- meshes

def build_mesh(name, solid):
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
    o.enable_recompute_normals, o.enable_recompute_tangents, o.enable_nanite, o.enable_collision = False, False, False, solid
    path = f"{ROOT}/SM_{name}"
    unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
    sm = unreal.load_asset(path)
    sm.set_editor_property("static_materials", [unreal.StaticMaterial(SLOTS[i], f"Slot{i}") for i in d["slots"]])
    if solid:
        sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    return sm


SOLID = {"Pavement", "CarA", "CarB", "Hydrant", "Bin", "LetterBox", "PhoneBooth", "Bench", "Barrels", "Courthouse", "Headstone", "Chimney", "Tree", "Lamp"}
meshes = {os.path.basename(f)[5:-5]: None for f in glob.glob(WORK + "/city_*.json")}
for name in meshes:
    meshes[name] = build_mesh(name, name in SOLID)
log(f"{len(meshes)} meshes")

# ---------------------------------------------------------------- the map

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
for a in eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith("Dressing"):
        eas.destroy_actor(a)
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}


def put(mesh, x=0, y=0, z=0, yaw=0, folder="Street", label=None, solid=False, shadow=False):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label(label or mesh.get_name()[3:])
    a.set_folder_path("Dressing/" + folder)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_editor_property("cast_shadow", shadow)
    c.set_editor_property("affect_distance_field_lighting", False)
    if not solid:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_editor_property("can_ever_affect_navigation", False)
    return a


for name in ("Tenement_NW", "Hotel_A", "Hotel_B", "VelvetRoom", "Apartments_N", "Office_NE", "HarborDiner", "Precinct9", "Warehouse", "RoofTanks"):
    put(meshes[name], folder="Facades")
put(meshes["Pavement"], solid=True)
put(meshes["RoadPaint"])
put(meshes["LampHeads"])

# Parked cars: at the kerb, at least 4 m from every clue, suspect, receiver and cop post.
CARS = [(-5600, 215, 0), (-2950, 215, 180), (-900, 215, 0), (1150, 215, 0), (3050, 215, 180), (5500, 215, 0), (-3200, -215, 180), (-900, -215, 0), (1500, -215, 180), (2950, -215, 0),
        (-5500, -3010, 0), (2900, -3010, 180), (5300, -3010, 0), (-4200, 3300, 90), (4200, 3000, 270), (-200, 1300, 90), (200, 3000, 270), (4200, -2450, 90)]
KEEP_CLEAR = [(1500, -1500), (2600, -1900), (-2000, 2500), (2800, 3050), (0, -7600), (-5000, -3500), (5800, -2000), (-2000, -2950), (-5250, -350), (2000, 300), (-2000, -300), (5200, -2100),
              (-4000, 1500), (4000, 1500), (0, -3200), (-4000, -3200), (4000, -3200), (-3000, 0), (-4300, 300), (4200, -1000), (300, 3800), (-4600, -3000), (0, -2000)]
for i, (x, y, yaw) in enumerate(CARS):
    near = min(((x - a) ** 2 + (y - b) ** 2) ** 0.5 for a, b in KEEP_CLEAR)
    if near < 400:
        log(f"car {i} skipped: {near:.0f} cm from the case")
        continue
    put(meshes["CarA" if i % 3 else "CarB"], x, y, 0, yaw, "Cars", f"Car{i}", solid=True, shadow=True)

KERB = 12
for kind, spots in {
    "Hydrant": [(-4650, 360, 0), (-400, 380, 0), (3700, 380, 0), (-380, -380, 0), (3640, -3000, 0)],
    "Bin": [(-2350, 470, 0), (700, 470, 0), (4700, 470, 0), (-3300, -470, 0), (700, -470, 0), (-4650, -470, 0), (-1700, 470, 0)],
    "LetterBox": [(-3650, 440, 0), (3640, -440, 0)],
    "PhoneBooth": [(-620, 440, 0), (4700, 440, 0), (-4650, -800, 90)],
    "Bench": [(-3700, -3800, 180), (-1500, -3800, 180), (2800, -3800, 180), (-3000, 470, 0), (1400, 470, 180)],
    "Barrels": [(-420, -4700, 20), (430, -5950, 70), (-430, -7050, 130), (4300, -3700, 10), (3250, -2600, 0)],
}.items():
    for i, (x, y, yaw) in enumerate(spots):
        on_kerb = kind not in ("Barrels",) and y > -3500
        put(meshes[kind], x, y, KERB if on_kerb else 0, yaw, "Props", f"{kind}{i}", solid=True, shadow=True)

# People who never move: posed bodies from Tools/import_poses.py wearing Tools/People clothes.
def person(label, x, y, yaw, pose, outfit, tint, head=None):
    a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, 0), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label(label)
    a.set_folder_path("Dressing/People")
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(unreal.load_asset("/Game/People/SK_" + outfit))
    c.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    c.override_animation_data(unreal.load_asset("/Game/Characters/Poses/AS_DeadBody_Pose_" + pose), False, False, 0.0, 1.0)
    c.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ONLY_TICK_POSE_WHEN_RENDERED)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    coat = tools.create_asset("MI_" + label, ROOT + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(coat, unreal.load_asset("/Game/People/Materials/M_Wool"))
    mel.set_material_instance_vector_parameter_value(coat, "Paint Tint", unreal.LinearColor(*tint, 1))
    c.set_material(0, coat)
    if head:
        h = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, 0), unreal.Rotator())
        h.set_actor_label(label + "_Head")
        h.set_folder_path("Dressing/People")
        h.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        h.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/People/SM_Head_" + head))
        h.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        R_ = unreal.AttachmentRule.SNAP_TO_TARGET
        h.attach_to_component(c, "head", R_, R_, R_, False)
        block = put(unreal.load_asset("/Engine/BasicShapes/Cube"), x, y, 35, yaw, "People", label + "_Blocker", solid=True)
        block.set_actor_scale3d(unreal.Vector(0.7, 0.6, 0.7))
        block.set_actor_hidden_in_game(True)

# Victor Hale under his sheet: a hand and his shoes, nothing graphic.
person("VictorHale", 2000, -1600, 0, "Lie_16", "CoatBroad", (0.03, 0.03, 0.035))
put(meshes["Sheet"], 2000, -1600, 0, 0, "People", "VictorHale_Sheet", shadow=True)
# Dockers sleeping rough.
person("Sleeper_Pier", -552, -5360, 180, "Sit_02", "WorkJacket", (0.05, 0.045, 0.035), "Docker")
person("Sleeper_Alley", -2172, 2250, 180, "Sit_03", "WorkJacket", (0.03, 0.04, 0.05), "Docker")
person("Sleeper_Quay", 2420, -2728, 90, "Sit_02", "WorkJacket", (0.04, 0.035, 0.03), "Docker")
body = actors.get("VictorHale_Body")
if body:
    body.set_actor_hidden_in_game(True)
    body.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

# The walls that box the district in, and a skyline across the water, get windows from the shader.
far_brick = instance("MI_FarBrick", M_FAR, (0.085, 0.045, 0.035), Share=0.10)
far_dark = instance("MI_FarDark", M_FAR, (0.050, 0.046, 0.048), Share=0.09)
skyline = instance("MI_Skyline", M_FAR, (0.012, 0.013, 0.017), Share=0.22, Glow=2.2, Lift=900.0)
for label in ("Edge_North", "Edge_West", "Edge_East", "Water"):   # the district is no longer walled in
    if label in actors:
        eas.destroy_actor(actors[label])
cube = unreal.load_asset("/Engine/BasicShapes/Cube")
def far_box(label, x, y, z0, w, d, h, mi):
    a = put(cube, x, y, z0 + h / 2, 0, "Skyline", label)
    a.set_actor_scale3d(unreal.Vector(w / 100, d / 100, h / 100))
    a.static_mesh_component.set_material(0, mi)
far_box("Sea", 0, 23000, -400, 400000, 400000, 250, unreal.load_asset("/Game/Materials/MI_Water"))
heights = [2200, 3600, 2800, 4800, 3200, 5600, 2600, 4200, 6400, 3000, 5000, 2400, 3800, 2900, 4400]
for i, h in enumerate(heights):
    far_box(f"Tower{i}", -33000 + i * 4600, -52000 - (i * 37 % 5) * 1200, -160, 3400 + (i * 53 % 4) * 400, 3400, h * 2.2, skyline)

# Neon lettering.
def sign(text, x, y, z, yaw, size, rgb):
    a = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label("Sign_" + text.replace(" ", "_"))
    a.set_folder_path("Dressing/Signs")
    c = a.text_render
    c.set_text(text)
    c.set_world_size(size)
    c.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    c.set_vertical_alignment(unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    c.set_text_render_color(unreal.Color(r=rgb[0], g=rgb[1], b=rgb[2], a=255))
    c.set_editor_property("cast_shadow", False)
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

sign("VELVET ROOM", 1300, 466, 650, -90, 84, (30, 4, 18))
sign("PRECINCT 9", -2000, -466, 595, 90, 82, (6, 10, 30))
sign("HARBOR DINER", -5250, -466, 485, 90, 58, (6, 26, 8))
sign("HOTEL", -2850, 476, 340, -90, 70, (235, 190, 120))
sign("PIER 9", 2000, -2730, 620, -90, 110, (200, 195, 180))

# ---------------------------------------------------------------- the rest of Saltreach (layout.py)

plan = json.load(open(f"{WORK}/layout.json"))
for i, (v, n, t) in enumerate(plan["ground"]):
    json.dump({"v": v, "n": n, "uv": [[0, 0]] * len(v), "t": t, "m": [0] * len(t), "slots": [22]}, open(f"{WORK}/ground.tmp", "w"))
    os.replace(f"{WORK}/ground.tmp", f"{WORK}/city_Ground{i}.json")
    g = put(build_mesh(f"Ground{i}", True), folder="Saltreach", solid=True)
    g.static_mesh_component.set_material(0, GRASS)
    os.remove(f"{WORK}/city_Ground{i}.json")

INST = unreal.load_class(None, "/Script/DeadLedger.DLInstances")
cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")
SOLID_BLOCK = {"Slab", "Asphalt", "Grass", "Deck", "Blocker", "Solid", "SolidRound", "Rail", "ContainerR", "ContainerG", "ContainerB"}
NEAR = {"Tenement": 8300, "Walkup": 8300, "GrandHotel": 8300, "OfficeBlock": 8300, "Tower": 8300, "ShopRow": 8300, "Shed": 8300, "House": 12000, "Dash": 9000, "CarA": 9000, "CarB": 9000, "Headstone": 6000,
        "Hydrant": 4000, "Bin": 4000, "LetterBox": 4500, "Bench": 4500, "PhoneBooth": 6000, "Barrels": 4500, "Tree": 14000, "Lamp": 16000, "Rail": 9000, "RoofCap": 30000}
total = 0
for kind, rows in plan["inst"].items():
    a = eas.spawn_actor_from_class(INST, unreal.Vector(0, 0, 0))
    a.set_actor_label("City_" + kind)
    a.set_folder_path("Dressing/Saltreach")
    a.set_editor_property("tags", [kind])
    c = a.get_component_by_class(unreal.HierarchicalInstancedStaticMeshComponent)
    round_ = kind in ("Lake", "SolidRound")
    c.set_static_mesh(meshes.get(kind) or (cyl if round_ else cube))
    if kind in BLOCKS and BLOCKS[kind]:
        c.set_material(0, BLOCKS[kind])
    if kind == "Lake":
        c.set_material(0, unreal.load_asset("/Game/Materials/MI_Water"))
    body = kind.startswith("Body")
    solid = kind in SOLID or kind in SOLID_BLOCK or body
    c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    if kind in ("Blocker",):                          # people stop, bullets and the camera don't
        for ch in (unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionChannel.ECC_CAMERA):
            c.set_collision_response_to_channel(ch, unreal.CollisionResponseType.ECR_IGNORE)
    c.set_editor_property("can_ever_affect_navigation", solid)
    if kind in ("Tree", "Lamp"):
        c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)
    c.set_editor_property("cast_shadow", body or kind in ("Tree", "CarA", "CarB", "Courthouse", "Church", "Lighthouse"))
    c.set_editor_property("affect_distance_field_lighting", False)
    if kind in ("Blocker", "Solid", "SolidRound"):
        a.set_actor_hidden_in_game(True)
    if kind in NEAR:
        c.set_cull_distances(int(NEAR[kind] * 0.93), NEAR[kind])
    c.add_instances([unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw), unreal.Vector(sx, sy, sz)) for x, y, z, yaw, sx, sy, sz in rows], False, True)
    total += len(rows)
log(f"{total} instances of {len(plan['inst'])} kinds")

sign("CRANE HOUSE", 10000, 5950, 420, -90, 90, (230, 190, 130)); sign("FINCH & CO.  PAWN", -10000, 5950, 420, -90, 84, (30, 22, 4)); sign("INFIRMARY", 10000, 23950, 440, -90, 110, (6, 22, 30))
sign("THE SALTREACH COURIER", -3500, 23950, 470, -90, 90, (235, 200, 140)); sign("VANCE IRONWORKS", -28000, 29960, 620, -90, 130, (34, 12, 3)); sign("LANTERN ROW", 16000, 11950, 400, -90, 70, (235, 190, 120))
sign("SALTREACH COURTHOUSE", 3500, 25060, 1475, -90, 120, (90, 85, 74)); sign("NORTHGATE", -16000, 53950, 440, -90, 100, (235, 200, 140)); sign("GASLIGHT ROW", -13000, 6030, 560, -90, 80, (30, 4, 24))
beam = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DeadLedger.DLBeam"), unreal.Vector(24000, -18400, 2370))
beam.set_folder_path("Dressing/Saltreach")
eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DeadLedger.DLStreetLights"), unreal.Vector(0, 0, 0)).set_folder_path("Dressing/Saltreach")

# The case is placed by the game (DLStory.cpp); the old pieces in the map go.
for a in eas.get_all_level_actors():
    if a.get_class().get_name() in ("Clue", "Suspect", "Cop", "RadioReceiver"):
        eas.destroy_actor(a)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.NavMeshBoundsVolume):
        a.set_actor_location(unreal.Vector(0, 23000, 0), False, False)
        a.set_actor_scale3d(unreal.Vector(470, 470, 10))

# The game builds its own walking paths (RuntimeGeneration=Dynamic). An empty path map saved here would stop that.
navs = [x for x in eas.get_all_level_actors() if isinstance(x, unreal.NavigationData)]
for x in navs:
    eas.destroy_actor(x)
log(f"removed {len(navs)} saved path maps, bounds {[x.get_actor_label() for x in eas.get_all_level_actors() if isinstance(x, unreal.NavMeshBoundsVolume)]}")
ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
lib.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
log(f"saved={ok} actors={len(eas.get_all_level_actors())}")
