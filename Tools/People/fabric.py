"""The clothes' material graph, shared by import_people.py (new assets) and refit_fabric.py (assets in place).

Wool and cotton, not plastic: Unreal's Cloth shading model gives the soft sheen fabric has at a grazing angle (the
fuzz), a twill weave catches the light up close, and soft wrinkles break up the big smooth panels. The colour grain
follows the body (pre-skinned position), so it doesn't swim when the character moves.
"""
import unreal

mel, P = unreal.MaterialEditingLibrary, unreal.MaterialProperty
BLEND = "/Engine/Functions/Engine_MaterialFunctions02/Utility/BlendAngleCorrectedNormals"


def _link(a, out, b, pin):
    assert mel.connect_material_expressions(a, out, b, pin), f"no pin {pin!r} on {b.get_class().get_name()}"


def _node(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def _normal(m, tex, tiling, strength, y):
    uv = _node(m, unreal.MaterialExpressionTextureCoordinate, -1500, y, u_tiling=tiling, v_tiling=tiling)
    t = _node(m, unreal.MaterialExpressionTextureSample, -1250, y, texture=tex, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    _link(uv, "", t, "UVs")
    flat = _node(m, unreal.MaterialExpressionConstant3Vector, -1250, y + 180, constant=unreal.LinearColor(0, 0, 1, 1))
    k = _node(m, unreal.MaterialExpressionLinearInterpolate, -1000, y, const_alpha=strength)
    _link(flat, "", k, "A")
    _link(t, "RGB", k, "B")
    return k


def build(name, folder, param, color, rough, weave, folds, grain=0.28, scale=1.4):
    """A new material folder/name with the fabric graph. param: the tint's parameter name.
    (New, not refilled: in UE 5.8 emptying a saved material from a commandlet trips an engine assert.)"""
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    m.set_editor_property("use_material_attributes", True)  # the only way Python reaches the Cloth input
    out = _node(m, unreal.MaterialExpressionMakeMaterialAttributes, -100, 200)
    mel.connect_material_property(out, "", P.MP_MATERIAL_ATTRIBUTES)
    for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
        mel.set_base_material_usage(m, use)
    c = _node(m, unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name=param, default_value=unreal.LinearColor(*color, 1))
    pos = _node(m, unreal.MaterialExpressionPreSkinnedPosition, -1300, 200)
    nz = _node(m, unreal.MaterialExpressionNoise, -900, 220, scale=scale, levels=3, quality=1, output_min=1.0 - grain, output_max=1.0 + grain)
    _link(pos, "", nz, "World Position")
    base = _node(m, unreal.MaterialExpressionMultiply, -500, 60)
    _link(c, "", base, "A")
    _link(nz, "", base, "B")
    _link(base, "", out, "BaseColor")
    # The fuzz: a lighter, slightly warmer veil of the same colour, seen where the cloth turns away from you.
    fuzz = _node(m, unreal.MaterialExpressionMultiply, -500, 160, const_b=2.6)
    _link(c, "", fuzz, "A")
    lift = _node(m, unreal.MaterialExpressionAdd, -300, 160, const_b=0.025)
    _link(fuzz, "", lift, "A")
    _link(lift, "", out, "SubsurfaceColor")
    _link(_node(m, unreal.MaterialExpressionConstant, -300, 260, r=0.75), "", out, "ClearCoat")  # how much cloth (Cloth shares the ClearCoat pin)
    _link(_node(m, unreal.MaterialExpressionConstant, -300, 340, r=rough), "", out, "Roughness")
    _link(_node(m, unreal.MaterialExpressionConstant, -300, 400, r=0.3), "", out, "Specular")
    # Normals: wrinkles (one every 30 cm or so) under the weave (a thread every 3 mm).
    wr = _normal(m, folds, 1.6, 0.7, 500)
    wv = _normal(m, weave, 14.0, 0.45, 800)
    blend = _node(m, unreal.MaterialExpressionMaterialFunctionCall, -700, 600)
    blend.set_editor_property("material_function", unreal.load_asset(BLEND))
    _link(wr, "", blend, "BaseNormal")
    _link(wv, "", blend, "AdditionalNormal")
    _link(blend, "", out, "Normal")
    mel.recompile_material(m)
    return m


def import_maps(folder, dest):
    """Imports T_Weave_N.png and T_Folds_N.png from folder as normal maps; returns (weave, folds)."""
    names, tasks, out = ("T_Weave_N", "T_Folds_N"), [], []
    for name in names:
        t = unreal.AssetImportTask()
        t.filename, t.destination_path, t.automated, t.replace_existing, t.save = f"{folder}/{name}.png", dest, True, True, True  # saved at once: an unsaved import is still rooted
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in names:
        tex = unreal.load_asset(f"{dest}/{name}")
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("never_stream", True)  # headless builds have no texel density, so streaming would pick a blurry mip
        out.append(tex)
    return out
