"""Imports the lying and sitting poses (SourceArt/Poses/*.fbx) onto the game's own skeleton, into /Game/Characters/Poses.
The pack uses the UE5 mannequin's bone names, so nothing is retargeted.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/import_poses.py -unattended -nullrhi
"""
import json, os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "Poses")
DEST = "/Game/Characters/Poses"
SKELETON = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple").get_editor_property("skeleton")

tasks = []
for name in sorted(os.listdir(SOURCE)):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.automated, t.replace_existing, t.save = os.path.join(SOURCE, name), DEST, True, True, False
    o = unreal.FbxImportUI()
    o.automated_import_should_detect_type = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    o.import_mesh, o.import_animations, o.import_materials, o.import_textures = False, True, False, False
    o.skeleton = SKELETON
    t.options = o
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
BONES = ["pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r"]
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        if not isinstance(a, unreal.AnimSequence):
            continue
        assert a.get_editor_property("skeleton") == SKELETON, p
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(a, 0, unreal.AnimPoseEvaluationOptions())
        w = {b: unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD).translation for b in BONES}
        unreal.log(f"[poses] {a.get_name()} {a.get_play_length():.2f}s " + " ".join(f"{b}({v.x:.0f},{v.y:.0f},{v.z:.0f})" for b, v in w.items()))
# build_city.py drapes the sheet over this one.
a = unreal.load_asset(DEST + "/AS_DeadBody_Pose_Lie_16")
pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(a, 0, unreal.AnimPoseEvaluationOptions())
at = lambda b: unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD).translation.to_tuple()
bones = {b + s: at(b + s) for b in ("upperarm", "lowerarm", "hand", "thigh", "calf", "foot") for s in ("_l", "_r")} | {b: at(b) for b in ("head", "neck_01", "spine_05", "pelvis")}
json.dump(bones, open(os.path.join(os.path.dirname(SOURCE), "victim_pose.json"), "w"), indent=1)
unreal.EditorAssetLibrary.save_directory(DEST, only_if_is_dirty=False, recursive=True)
