"""Step 3 of the city dressing: Material Maker textures on the walls, the corrugated iron and painted doors.

The textures come from Material Maker 1.8 (MIT, Rodolphe Suescun and contributors), from the graphs in
Tools/City/MaterialMaker (taken from its examples). Export them first, one graph per run:

  material_maker.exe --export-material -o <work folder> Tools/City/MaterialMaker/dl_brick.ptex
  material_maker.exe --export-material -o <work folder> Tools/City/MaterialMaker/dl_rust.ptex

(the 1.8 command line drops some exports without a word: run it again until <name>_albedo.png appears). Then:

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/street_textures.py <work folder>"
      -unattended -nullrhi

The textures only shape the surfaces (wear, joints, rust patches); each material's Color still picks the colour.
Safe to run again: the materials are rebuilt in place, so everything that uses them keeps working.
"""
import os, sys
import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_shaders import NOISE, WALL, BODY, CORRUGATED, ROOT, coded, lib, mel, tools

WORK = sys.argv[1]
TEX = ROOT + "/Textures"
TC = unreal.TextureCompressionSettings


def texture(name, file, srgb, compression):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=os.path.join(WORK, file), destination_path=TEX, destination_name=name, automated=True, replace_existing=True, save=False).items():
        t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    a = unreal.load_asset(TEX + "/" + name)
    assert a, file
    a.set_editor_property("srgb", srgb)
    a.set_editor_property("compression_settings", compression)
    a.set_editor_property("max_texture_size", 1024)  # 2048 exports; a 1024 copy is plenty at street distance
    return a


BRICK_A = texture("T_MM_Brick_A", "dl_brick_albedo.png", True, TC.TC_DEFAULT)
BRICK_N = texture("T_MM_Brick_N", "dl_brick_normal.png", False, TC.TC_DEFAULT)  # unpacked by hand in the shader
BRICK_ORM = texture("T_MM_Brick_ORM", "dl_brick_orm.png", False, TC.TC_MASKS)
RUST = texture("T_MM_Rust_A", "dl_rust_albedo.png", True, TC.TC_DEFAULT)

# Brick walls: the texture's bricks (6 across, 20 up, sized to the real 23 x 7.6 cm), its joints as the bump, and
# its pale, dark and red bricks as the variation. The wall's grime from the street and the rain runs stays.
# Material Maker writes OpenGL normals (green up); the texture is laid with image-down as world-down.
BRICK = """
if (Brick > 0.5) {
  float2 tuv = float2(uv.x / 138, -uv.y / 152);
  float l = dot(BrickA.Sample(BrickASampler, tuv).rgb, float3(0.3, 0.59, 0.11));
  float3 tn = BrickN.Sample(BrickNSampler, tuv).rgb * 2 - 1;
  c = C * min(0.5 + 4 * l, 1.4) * (0.75 + 0.5 * dirt) * (0.9 + 0.2 * fine);
  c *= 1 - 0.45 * low - 0.35 * smoothstep(0.55, 0.9, run);
  OutN = normalize(N + (U * tn.x + V * tn.y) * 0.8);
  OutR = saturate(lerp(OutR, BrickORM.Sample(BrickORMSampler, tuv).g, 0.5));
}
"""
BRICKS = [("BrickA", BRICK_A), ("BrickN", BRICK_N), ("BrickORM", BRICK_ORM)]
assert WALL.count("return c;") == 1 and BODY.count("\nfloat away") == 1
coded("M_Wall", WALL.replace("return c;", BRICK + "return c;"), [("Brick", 1.0)], textures=BRICKS)
coded("M_Body", BODY.replace("\nfloat away", BRICK + "\nfloat away"), [("Brick", 1.0), ("Share", 0.14)], emissive=True, textures=BRICKS)

# Corrugated iron: the texture's rust patches (red over bare grey) join the noise rust along the bottom edge.
RUST_PATCH = """
float3 ra = Rust.Sample(RustSampler, uv / 220).rgb; rust = saturate(rust * 0.5 + saturate((ra.r - ra.g - 0.1) * 3) * 0.8 * (0.4 + rust));
"""
assert CORRUGATED.count("float s = A.z") == 1
coded("M_Corrugated", CORRUGATED.replace("float s = A.z", RUST_PATCH + "float s = A.z"), textures=[("Rust", RUST)])

# Painted wood and iron: the paint wears through to dark wood where the rust texture is red, more near the ground.
WORN = NOISE + """
float3 ra = Rust.Sample(RustSampler, uv / 160).rgb;
float worn = saturate((ra.r - ra.g - 0.1) * 3) * 0.75 * (0.6 + 0.6 * exp(-max(WP.z, 0) / 150));
float3 c = lerp(C * (0.85 + 0.3 * FN::fbm(uv * 0.01)), float3(0.045, 0.028, 0.018), worn);
OutN = normalize(N + (U * (FN::v(uv * 0.8) - 0.5) + V * (FN::v(uv * 0.8 + 40) - 0.5)) * 0.25 * worn);
OutR = lerp(0.55, 0.85, worn);
return c;
"""
worn = coded("M_WornPaint", WORN, textures=[("Rust", RUST)])
for name in ("MI_Paint", "MI_RedPaint"):
    mi = unreal.load_asset(ROOT + "/Materials/" + name)
    unreal.log("[city] %s: %s -> M_WornPaint" % (name, mi.get_editor_property("parent").get_name()))
    mel.set_material_instance_parent(mi, worn)
    lib.save_loaded_asset(mi, False)  # a new parent doesn't mark it dirty

lib.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
unreal.log("[city] street textures done")
