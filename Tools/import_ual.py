"""Imports Quaternius' Universal Animation Library 1 and 2 (CC0, SourceArt/UniversalAnimationLibrary)
and retargets every clip onto the UE5 mannequin, into /Game/Characters/UAL/Anims.

Close the editor, then:
  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/import_ual.py -unattended -nullrhi
Re-running rebuilds /Game/Characters/UAL from scratch.
"""
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "UniversalAnimationLibrary")
ROOT = "/Game/Characters/UAL"
PACKS = ["UAL1_Standard", "UAL2_Standard"]
MANNY = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")

lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
SRC, DST = unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET


def limb(side):
    s = "_" + side
    return [
        ("Clavicle" + s, "clavicle" + s, "clavicle" + s),
        ("Arm" + s, "upperarm" + s, "hand" + s),
        ("Leg" + s, "thigh" + s, "ball" + s),
    ] + [(f + s, f.lower() + "_01" + s, f.lower() + "_03" + s) for f in ("Thumb", "Index", "Middle", "Ring", "Pinky")]


def make_rig(name, mesh, spine_tip, neck_tip, head):
    rig = tools.create_asset(name, ROOT + "/Rigs", unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    c = unreal.IKRigController.get_controller(rig)
    assert c.set_skeletal_mesh(mesh), name
    assert c.set_retarget_root("pelvis"), name
    chains = [("Root", "root", "root"), ("Spine", "spine_01", spine_tip), ("Neck", "neck_01", neck_tip), ("Head", head, head)]
    for chain, start, end in chains + limb("l") + limb("r"):
        assert str(c.add_retarget_chain(chain, start, end, "None")) != "None", (name, chain)
    return rig


def find(folder, cls):
    out = []
    for path in lib.list_assets(folder, recursive=True):
        asset = unreal.load_asset(path)
        if isinstance(asset, cls):
            out.append(asset)
    return out


if lib.does_directory_exist(ROOT):
    lib.delete_directory(ROOT)

manny_rig = make_rig("IK_Manny", MANNY, "spine_05", "neck_02", "head")
total = 0
for pack in PACKS:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, pack + ".glb")
    task.destination_path = f"{ROOT}/Source/{pack}"
    task.automated = True
    task.replace_existing = True
    task.save = False
    # The pack's own setup sheet: own skeleton, animations baked at 30 Hz (the default pipeline is never saved).
    pipe = unreal.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    pipe.get_editor_property("animation_pipeline").set_editor_property("use30_hz_to_bake_bone_animation", True)
    stack = unreal.InterchangePipelineStackOverride()
    stack.add_pipeline(pipe)
    task.options = stack
    tools.import_asset_tasks([task])

    mesh = find(task.destination_path, unreal.SkeletalMesh)[0]
    clips = [a for a in find(task.destination_path, unreal.AnimSequence) if "TPose" not in a.get_name()]
    unreal.log(f"[import_ual] {pack}: {mesh.get_name()}, {len(clips)} clips")

    rig = make_rig("IK_" + pack, mesh, "spine_03", "neck_01", "Head")
    rtg = tools.create_asset("RTG_" + pack, ROOT + "/Rigs", unreal.IKRetargeter, unreal.IKRetargetFactory())
    r = unreal.IKRetargeterController.get_controller(rtg)
    r.set_ik_rig(SRC, rig)
    r.set_ik_rig(DST, manny_rig)
    r.set_preview_mesh(SRC, mesh)
    r.set_preview_mesh(DST, MANNY)
    r.remove_all_ops()
    r.add_default_ops()
    r.assign_ik_rig_to_all_ops(SRC, rig)
    r.assign_ik_rig_to_all_ops(DST, manny_rig)
    r.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    r.auto_align_all_bones(DST)  # A-pose mannequin -> the pack's T-pose

    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.set_editor_property("assets_to_retarget", [lib.find_asset_data(a.get_path_name()) for a in clips])
    inputs.set_editor_property("source_mesh", mesh)
    inputs.set_editor_property("target_mesh", MANNY)
    inputs.set_editor_property("ik_retarget_asset", rtg)
    inputs.set_editor_property("search", pack)      # UAL1_StandardInteract -> UAL_Interact
    inputs.set_editor_property("replace", "UAL_")
    inputs.set_editor_property("target_path", ROOT + "/Anims")
    inputs.set_editor_property("include_referenced_assets", False)
    inputs.set_editor_property("overwrite_existing_files", True)
    made = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    total += len(made)
    for m in made:
        a = m.get_asset()
        unreal.log(f"[import_ual]   {a.get_path_name()} {a.get_play_length():.2f}s")
        if a.get_editor_property("skeleton") != MANNY.get_editor_property("skeleton"):
            unreal.log_error(f"[import_ual] wrong skeleton: {a.get_name()}")

lib.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
unreal.log(f"[import_ual] retargeted {total} clips into {ROOT}/Anims")
