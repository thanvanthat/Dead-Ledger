"""Builds the cast's MetaHumans with MetaHuman Creator's Python API (UE 5.8).

Needs the MetaHuman Creator plugin enabled and the MetaHuman Optional Content installed;
without it Creator asserts on BodyTexture (see README). Auto-rigging and texture download are Epic cloud services: sign in to your Epic account when the
editor asks. Run inside the editor (Tools > Execute Python Script) or headless:

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=Tools/make_metahumans.py -AllowCommandletRendering

Pass names to build only some of them, e.g. -script="Tools/make_metahumans.py Detective".
Output: /Game/MetaHumans/<Name>/ (meshes the game picks up by name), shared files in /Game/MetaHumans/Common.
"""
import sys
import shutil
import unreal

# name: (masculine_feminine 0..1, fat, muscularity, height_cm, skin (lightness, redness), eyes (temperature, brightness))
# Fictional people. Looks are archetypes for the story, not anyone real.
CAST = {
    "Detective": (0.15, 0.30, 0.55, 180, (0.45, 0.40), (0.85, 0.20)),  # tired, dark-eyed
    "Marla":     (0.90, 0.30, 0.35, 170, (0.18, 0.75), (0.30, 0.60)),  # club owner
    "Cole":      (0.10, 0.55, 0.50, 183, (0.30, 0.55), (0.20, 0.30)),  # heavy-set lieutenant
    "Eddie":     (0.20, 0.25, 0.75, 178, (0.70, 0.45), (0.90, 0.15)),  # dock worker
}

MH = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
SOURCE = "/Game/MetaHumans/Source"


def log(msg):
    unreal.log(f"[make_metahumans] {msg}")


def free_gb():
    return shutil.disk_usage(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).free / 1e9


def set_body(character, mf, fat, muscle, height):
    constraints = MH.get_body_constraints(character=character, scale_measurement_ranges_with_height=False)
    targets = {"Masculine/Feminine": mf, "Fat": fat, "Muscularity": muscle}
    for c in constraints:
        name = str(c.name)
        if name == "Height":
            c.is_active = True
            c.target_measurement = unreal.MathLibrary.f_clamp(height, c.min_measurement, c.max_measurement)
        elif name in targets:
            c.is_active = True
            c.target_measurement = unreal.MathLibrary.lerp(c.min_measurement, c.max_measurement, targets[name])
    MH.set_body_constraints(character=character, body_constraints=constraints)
    MH.commit_body_state(character=character)


def build(name, spec):
    mf, fat, muscle, height, skin, eyes = spec
    path = f"{SOURCE}/MH_{name}"
    character = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if character is None:
        character = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name=f"MH_{name}", package_path=SOURCE,
            asset_class=unreal.MetaHumanCharacter, factory=unreal.new_object(type=unreal.MetaHumanCharacterFactoryNew))
    if not MH.try_add_object_to_edit(character):
        raise RuntimeError(f"{name}: asset is open in MetaHuman Creator, close it and retry")
    try:
        set_body(character, mf, fat, muscle, height)

        s = character.skin_settings
        s.skin.u, s.skin.v = skin
        MH.commit_skin_settings(character=character, skin_settings=s)

        e = character.eyes_settings
        for eye in (e.eye_left, e.eye_right):
            eye.iris.primary_color_u = eye.iris.secondary_color_u = eyes[0]
            eye.iris.primary_color_v = eye.iris.secondary_color_v = eyes[1]
        MH.commit_eyes_settings(character=character, eyes_settings=e)

        log(f"{name}: shaped, requesting cloud rig (sign in if asked). free disk {free_gb():.1f} GB")
        rig = unreal.MetaHumanCharacterAutoRiggingRequestParams()
        rig.blocking, rig.report_progress = True, False
        rig.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
        MH.request_auto_rigging(character, rig)

        tex = unreal.MetaHumanCharacterTextureRequestParams()
        tex.blocking, tex.report_progress = True, False
        MH.request_texture_sources(character, tex)
        log(f"{name}: high-res textures={character.has_high_resolution_textures}")

        if not MH.can_build_meta_human(character, True):
            raise RuntimeError(f"{name}: not buildable (cloud rig or textures missing; are you signed in?)")

        params = unreal.MetaHumanCharacterEditorBuildParameters()
        params.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        params.pipeline_quality = unreal.MetaHumanQualityLevel.MEDIUM
        params.absolute_build_path = f"/Game/MetaHumans/{name}"
        params.common_folder_path = "/Game/MetaHumans/Common"
        params.enable_wardrobe_item_validation = False
        MH.build_meta_human(character=character, params=params)
    finally:
        if MH.is_object_added_for_editing(character):
            MH.remove_object_to_edit(character)
    unreal.EditorAssetLibrary.save_directory("/Game/MetaHumans", only_if_is_dirty=True, recursive=True)

    # Report what came out, so the game-side hookup can be checked against it.
    for p in unreal.EditorAssetLibrary.list_assets(f"/Game/MetaHumans/{name}", recursive=True):
        a = unreal.EditorAssetLibrary.find_asset_data(p)
        log(f"{name} -> {a.asset_class_path.asset_name}: {p}")
    log(f"{name}: done. free disk {free_gb():.1f} GB")


names = [a for a in sys.argv[1:] if a in CAST] or list(CAST)
log(f"building {names}, free disk {free_gb():.1f} GB")
for n in names:
    build(n, CAST[n])
