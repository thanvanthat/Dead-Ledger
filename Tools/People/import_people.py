"""Step 3 of the people pipeline: turns build_people.py's output into /Game/People assets.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/People/import_people.py <work folder> [Name]"
      -EnablePlugins=MetaHumanCharacter,GeometryScripting -unattended -nullrhi
Delete Content/People first; this makes it from scratch. The plugins are only needed here, not by the game.
With a Name: adds that one head to the /Game/People that's there, on its materials.
"""
import glob, json, os, sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fabric, outfit

WORK, ROOT = sys.argv[1], "/Game/People"
ONLY = sys.argv[2] if len(sys.argv) > 2 else None
lib, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty
GS = unreal

# The game's classes hold on to these assets, so they can't be replaced while the project is running.
assert ONLY or not lib.does_directory_exist(ROOT) or not lib.list_assets(ROOT), "delete Content/People first, then run this"


def log(m):
    unreal.log("[people] " + m)


# ---------------------------------------------------------------- materials

def new_material(name, two_sided=False, skinned=False):
    m = tools.create_asset(name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", two_sided)
    if skinned:
        mel.set_base_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    return m


def node(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def constant(m, value, prop, x=-300, y=300):
    mel.connect_material_property(node(m, unreal.MaterialExpressionConstant, x, y, r=value), "", prop)


def textured(name, param, default, roughness=None, skin=False, micro=None, dim=1.0):
    m = new_material(name)
    t = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0, parameter_name=param, texture=default)
    darker = node(m, unreal.MaterialExpressionMultiply, -300, -100, const_b=dim)
    mel.connect_material_expressions(t, "RGB", darker, "A")
    mel.connect_material_property(darker, "", P.MP_BASE_COLOR)
    if roughness is None:
        mel.connect_material_property(t, "A", P.MP_ROUGHNESS)
    else:
        constant(m, roughness, P.MP_ROUGHNESS)
    if skin:
        constant(m, 0.42, P.MP_SPECULAR, -300, 650)
    if micro:
        uv = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 300, u_tiling=22.0, v_tiling=22.0)
        n = node(m, unreal.MaterialExpressionTextureSample, -600, 300, texture=micro, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_expressions(uv, "", n, "UVs")
        flat = node(m, unreal.MaterialExpressionLinearInterpolate, -300, 300, const_alpha=0.45)
        up = node(m, unreal.MaterialExpressionConstant3Vector, -600, 500, constant=unreal.LinearColor(0, 0, 1, 1))
        mel.connect_material_expressions(up, "", flat, "A")
        mel.connect_material_expressions(n, "RGB", flat, "B")
        mel.connect_material_property(flat, "", P.MP_NORMAL)
    mel.recompile_material(m)
    return m


def flat_master(name, param, color, rough, metallic=0.0, grain=0.0, scale=1.0, skinned=True, stretch=(1, 1, 1)):
    """One tint with a little woven / brushed variation, so nothing reads as plastic."""
    m = new_material(name, two_sided=True, skinned=skinned)
    c = node(m, unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name=param, default_value=unreal.LinearColor(*color, 1))
    pos = node(m, unreal.MaterialExpressionPreSkinnedPosition, -1300, 200)
    s = node(m, unreal.MaterialExpressionConstant3Vector, -1300, 320, constant=unreal.LinearColor(*stretch, 1))
    sc = node(m, unreal.MaterialExpressionMultiply, -1100, 220)
    mel.connect_material_expressions(pos, "", sc, "A")
    mel.connect_material_expressions(s, "", sc, "B")
    nz = node(m, unreal.MaterialExpressionNoise, -900, 220, scale=scale, levels=3, quality=1, output_min=1.0 - grain, output_max=1.0 + grain)
    mel.connect_material_expressions(sc, "", nz, "World Position")
    mul = node(m, unreal.MaterialExpressionMultiply, -500, 60)
    mel.connect_material_expressions(c, "", mul, "A")
    mel.connect_material_expressions(nz, "", mul, "B")
    mel.connect_material_property(mul, "", P.MP_BASE_COLOR)
    constant(m, rough, P.MP_ROUGHNESS)
    if metallic:
        constant(m, metallic, P.MP_METALLIC, -300, 400)
    mel.recompile_material(m)
    return m


def instance(name, parent, color=None, param="Color", textures=None):
    mi = tools.create_asset(name, ROOT + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    if color:
        mel.set_material_instance_vector_parameter_value(mi, param, unreal.LinearColor(*color, 1))
    for k, t in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, t)
    return mi


# Painted skins and eyes.
tasks = []
pngs = [f"{WORK}/T_Skin_{ONLY}.png", f"{WORK}/T_Eye_{ONLY}.png"] if ONLY else [f for f in glob.glob(WORK + "/T_*.png") if not f.endswith("_N.png")]  # the fabric normal maps come in below
for f in pngs:
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.automated, t.replace_existing, t.save = f, ROOT + "/Textures", True, True, False
    tasks.append(t)
tools.import_asset_tasks(tasks)
tex = {os.path.basename(t.filename)[:-4]: unreal.load_asset(f"{ROOT}/Textures/{os.path.basename(t.filename)[:-4]}") for t in tasks}
for t in tex.values():
    t.set_editor_property("never_stream", True)  # headless builds have no texel density, so streaming would pick a blurry mip
if ONLY:  # one more head, on the materials already there
    M_SKIN, M_EYE, M_HAIR, M_FELT, M_LEATHER, M_METAL, M_TEETH = (unreal.load_asset(f"{ROOT}/Materials/{n}") for n in ("M_Skin", "M_Eye", "M_Hair", "M_Felt", "M_Leather", "M_Metal", "M_Teeth"))
else:
    micro = lib.duplicate_loaded_asset(unreal.load_asset("/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_SkinMicroNormal"), ROOT + "/Textures/T_SkinMicroNormal")
    log(f"{len(tex)} textures, micro normal {micro is not None}")

    M_SKIN = textured("M_Skin", "Skin", tex["T_Skin_Detective"], skin=True, micro=micro)
    M_EYE = textured("M_Eye", "Eye", tex["T_Eye_Detective"], roughness=0.07)
    M_HAIR = flat_master("M_Hair", "Color", (0.03, 0.02, 0.015), 0.68, grain=0.55, scale=3.0, skinned=False, stretch=(0.25, 1, 2.2))
    M_FELT = flat_master("M_Felt", "Color", (0.03, 0.03, 0.03), 0.9, grain=0.25, scale=1.2, skinned=False)
    # Clothes: wool and cotton on a twill weave and soft wrinkles (make_fabric.py writes the maps into the work folder).
    weave, folds = fabric.import_maps(WORK, ROOT + "/Textures")
    M_COAT = fabric.build("M_Wool", ROOT + "/Materials", "Paint Tint", (0.06, 0.05, 0.04), 0.82, weave, folds)
    M_CLOTH = fabric.build("M_Cotton", ROOT + "/Materials", "Color", (0.02, 0.02, 0.024), 0.88, weave, folds)
    M_LEATHER = flat_master("M_Leather", "Color", (0.012, 0.009, 0.007), 0.36, grain=0.3, scale=0.7)
    teeth = lib.duplicate_loaded_asset(unreal.load_asset("/MetaHumanCharacter/Lookdev_UHM/Teeth/Textures/T_Teeth_BaseColor"), ROOT + "/Textures/T_Teeth")
    teeth.set_editor_property("max_texture_size", 512)
    teeth.set_editor_property("never_stream", True)
    M_TEETH = textured("M_Teeth", "Teeth", teeth, roughness=0.4, dim=0.45)  # the mouth shades them
    M_METAL = flat_master("M_Metal", "Color", (0.65, 0.52, 0.22), 0.3, metallic=1.0, grain=0.1)
HAIR = {"Detective": (.022, .014, .010), "Marla": (.085, .020, .010), "Cole": (.17, .16, .15), "Eddie": (.012, .010, .009), "Docker": (.15, .14, .13), "CopA": (.045, .028, .018), "CopB": (.014, .011, .009), "Ashby": (.055, .032, .018), "Inez": (.014, .009, .007), "Pell": (.20, .19, .18)}
HAT = {"Detective": (.030, .026, .022), "Marla": (.02, .02, .02), "Cole": (.02, .02, .02), "Eddie": (.045, .050, .060), "Docker": (.060, .030, .022), "CopA": (.010, .014, .040), "CopB": (.010, .014, .040), "Ashby": (.02, .02, .02), "Inez": (.02, .02, .02), "Pell": (.02, .02, .02)}


# ---------------------------------------------------------------- geometry

def mesh_of(name, move=None):
    return outfit.mesh_of(WORK, name, move)


def head_materials(who):
    return [instance(f"MI_Skin_{who}", M_SKIN, textures={"Skin": tex[f"T_Skin_{who}"]}), instance(f"MI_Eye_{who}", M_EYE, textures={"Eye": tex[f"T_Eye_{who}"]}),
            instance(f"MI_Hair_{who}", M_HAIR, HAIR[who]), instance(f"MI_Hat_{who}", M_FELT, HAT[who]), M_LEATHER, M_METAL, M_TEETH]


def moving_head(who):
    """A skeletal mesh around the head bone, held by one bone, with the face motions as morph targets."""
    src, path, mats = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple", f"{ROOT}/SK_Head_{who}", head_materials(who)
    sk = lib.duplicate_asset(src, path)
    ed = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    ed.remove_lods(sk, list(range(1, ed.get_lod_count(sk))))
    sk.set_editor_property("physics_asset", None)
    old = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(unreal.load_asset(src), old, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    BW = next(getattr(unreal, c) for c in dir(unreal) if c.startswith("GeometryScript_") and hasattr(getattr(unreal, c), "copy_bones_from_mesh"))
    moves = json.load(open(f"{WORK}/morph_Head_{who}.json"))

    def rigged(move=None):
        dm = mesh_of("Head_" + who, move)
        BW.copy_bones_from_mesh(old, dm)
        BW.mesh_create_bone_weights(dm, True)
        one = unreal.GeometryScriptBoneWeight()
        one.bone_index, one.weight = 0, 1.0
        BW.set_all_vertex_bone_weights(dm, [one])
        return dm
    o = unreal.GeometryScriptCopyMeshToAssetOptions()
    o.enable_recompute_normals, o.enable_recompute_tangents = False, True
    o.replace_materials, o.new_materials, o.new_material_slot_names = True, mats, [f"Slot{i}" for i in range(len(mats))]
    out = unreal.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(rigged(), sk, o, unreal.GeometryScriptMeshWriteLOD())
    assert unreal.GeometryScriptOutcomePins.SUCCESS in (out if isinstance(out, tuple) else (out,)), who
    for name, move in moves.items():
        mo = unreal.GeometryScriptCopyMorphTargetToAssetOptions()
        mo.overwrite_existing_target = True
        mo.copy_normals = False
        out = unreal.GeometryScript_AssetUtils.copy_morph_target_to_skeletal_mesh(rigged(move), sk, name, mo, unreal.GeometryScriptMeshWriteLOD())
        assert unreal.GeometryScriptOutcomePins.SUCCESS in (out if isinstance(out, tuple) else (out,)), (who, name)
    ed.regenerate_lod(sk, 3, True, False)
    log(f"moving head {who}: LODs {ed.get_lod_count(sk)} verts {ed.get_num_verts(sk, 0)} morphs {[str(m) for m in sk.get_all_morph_target_names()] if hasattr(sk, 'get_all_morph_target_names') else len(sk.get_editor_property('morph_targets'))}")


def head(who):
    """The same head as a plain mesh with its eyes shut, for the sleeping dockers the level places."""
    shut = json.load(open(f"{WORK}/morph_Head_{who}.json"))["Blink"]
    dm = mesh_of("Head_" + who, shut)
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    o.enable_recompute_normals, o.enable_recompute_tangents, o.enable_nanite, o.enable_collision = False, True, False, False
    path = f"{ROOT}/SM_Head_{who}"
    lods = [dm]
    for tris in (9000, 2500):
        small = mesh_of("Head_" + who, shut)
        unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(small, tris, unreal.GeometryScriptSimplifyMeshOptions())
        lods.append(small)
    unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh_lods(lods, path, o)
    sm = unreal.load_asset(path)
    mats = head_materials(who)
    sm.set_editor_property("static_materials", [unreal.StaticMaterial(m, f"Slot{i}") for i, m in enumerate(mats)])
    log(f"head {who}: LODs {sm.get_num_lods()}, sections {sm.get_num_sections(0)}, triangles {sm.get_num_triangles(0)}")


def body(name, source, mats):
    sk = lib.duplicate_asset(f"/Game/Characters/Mannequins/Meshes/{source}", f"{ROOT}/SK_{name}")  # keeps the skeleton, sockets and hit shapes
    ok = outfit.fit(sk, WORK, name, source, mats)
    log(f"body {name}: ok={ok} physics {sk.get_editor_property('physics_asset')} grip {sk.find_socket('HandGrip_R')}")


if ONLY:
    moving_head(ONLY)
    lib.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    log("added " + ONLY)
else:
    shirt = instance("MI_Shirt", M_CLOTH, (.42, .40, .37))
    tie_red, tie_black = instance("MI_TieRed", M_CLOTH, (.10, .012, .012)), instance("MI_TieBlack", M_CLOTH, (.010, .010, .012))
    knit = instance("MI_Knit", M_CLOTH, (.035, .035, .04))
    slacks, navy, denim, stock = instance("MI_Slacks", M_CLOTH, (.020, .019, .019)), instance("MI_Navy", M_CLOTH, (.010, .014, .035)), instance("MI_Denim", M_CLOTH, (.020, .028, .045)), instance("MI_Stockings", M_CLOTH, (.018, .014, .014))
    blouse = instance("MI_Blouse", M_CLOTH, (.015, .012, .014))
    body("CoatBroad", "SKM_Manny_Simple", [M_COAT, slacks, M_LEATHER, shirt, tie_red, M_METAL])
    body("CoatSlim", "SKM_Quinn_Simple", [M_COAT, stock, M_LEATHER, blouse, tie_black, M_METAL])
    body("Uniform", "SKM_Manny_Simple", [M_COAT, navy, M_LEATHER, shirt, tie_black, M_METAL])
    body("WorkJacket", "SKM_Manny_Simple", [M_COAT, denim, M_LEATHER, knit, tie_black, M_METAL])
    for m in (M_SKIN, M_EYE, M_HAIR, M_FELT, M_LEATHER, M_METAL, M_TEETH):
        for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
            mel.set_base_material_usage(m, use)
        mel.recompile_material(m)
    for who in HAIR:
        if who == "Docker":
            head(who)
        else:
            moving_head(who)
    lib.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
    log("saved")
