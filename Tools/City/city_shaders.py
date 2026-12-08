"""The city's surfaces, written in HLSL in world space. Shared by dress_district.py (which builds the city) and
street_textures.py (which adds the Material Maker textures to the finished city)."""
import unreal

ROOT = "/Game/City"
lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty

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


def coded(name, code, scalars=(), emissive=False, textures=()):
    """A material whose surface is written in HLSL, in world space: no UVs to lay out. textures: (input name,
    Texture2D) pairs; the code samples them as Name.Sample(NameSampler, uv). Rebuilt in place if it exists."""
    have = lib.does_asset_exist(ROOT + "/Materials/" + name)
    m = unreal.load_asset(ROOT + "/Materials/" + name) if have else new_material(name)
    if have:
        mel.delete_all_material_expressions(m)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    ins = [("WP", node(m, unreal.MaterialExpressionWorldPosition, -900, 0)), ("N", node(m, unreal.MaterialExpressionVertexNormalWS, -900, 120)),
           ("C", node(m, unreal.MaterialExpressionVectorParameter, -900, 240, parameter_name="Color", default_value=unreal.LinearColor(0.05, 0.05, 0.05, 1)))]
    if "Cam" in code:
        ins.append(("Cam", node(m, unreal.MaterialExpressionCameraPositionWS, -900, 320)))
    for i, (k, v) in enumerate(scalars):
        ins.append((k, node(m, unreal.MaterialExpressionScalarParameter, -900, 420 + i * 100, parameter_name=k, default_value=v)))
    for i, (k, t) in enumerate(textures):
        ins.append((k, node(m, unreal.MaterialExpressionTextureObject, -1200, i * 160, texture=t)))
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
