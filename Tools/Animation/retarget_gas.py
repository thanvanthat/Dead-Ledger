"""Retarget the Game Animation Sample's neutral walk, run, sprint and idle loops onto our mannequin skeleton.

First copy from the Game Animation Sample project (same paths under Content/Characters/):
  UEFN_Mannequin/Meshes, Materials, Textures, Rigs/IK_UEFN_Mannequin
  UE5_Mannequins/Rigs/IK_UE5_Mannequin_Retarget and RTG_UEFN_to_UE5_Mannequin
  UEFN_Mannequin/Animations/{Walk,Run}/M_Neutral_*_Loop_{F,FR,RR,BR,B,BL,LL,FL}, Idle/M_Neutral_Stand_Idle_Loop,
  Sprint/M_Neutral_Sprint_Loop_F
Then: UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script=<project>/Tools/Animation/retarget_gas.py -unattended -nullrhi
Writes /Game/Characters/Mannequins/Anims/Neutral/*, root-locked; logs each loop's captured speed (DLAnimInstance refs).
"""
import unreal
L = lambda *a: unreal.log_warning("RTG " + " ".join(str(x) for x in a))
EAL = unreal.EditorAssetLibrary
src = "/Game/Characters/UEFN_Mannequin/Animations/"
dst = "/Game/Characters/Mannequins/Anims/Neutral/"
names = [f"Walk/M_Neutral_Walk_Loop_{d}" for d in ("F", "FR", "RR", "BR", "B", "BL", "LL", "FL")] + \
        [f"Run/M_Neutral_Run_Loop_{d}" for d in ("F", "FR", "RR", "BR", "B", "BL", "LL", "FL")] + \
        ["Idle/M_Neutral_Stand_Idle_Loop", "Sprint/M_Neutral_Sprint_Loop_F"]
ar = unreal.AssetRegistryHelpers.get_asset_registry()
data = [ar.get_asset_by_object_path(src + n + "." + n.split("/")[-1]) for n in names]
L("found", sum(1 for d in data if d.is_valid()), "of", len(names))
smesh = unreal.load_asset("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin")
tmesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
rtg = unreal.load_asset("/Game/Characters/UE5_Mannequins/Rigs/RTG_UEFN_to_UE5_Mannequin")
L("meshes", smesh, tmesh, rtg)
EAL.make_directory(dst)
out = unreal.IKRetargetBatchOperation.duplicate_and_retarget(data, smesh, tmesh, rtg, search="", replace="", prefix="", suffix="_DL", target_path=dst.rstrip("/"))
L("out", len(out))
EAL.make_directory(dst)
for o in out:
    p = str(o.package_name); n = str(o.asset_name)
    a = unreal.load_asset(p)
    if not isinstance(a, unreal.AnimSequence): L("skip", p, type(a).__name__); continue
    new = dst + n.replace("M_Neutral_", "").replace("_DL", "")
    if EAL.does_asset_exist(new): EAL.delete_asset(new)
    ok = EAL.rename_asset(p, new)
    a = unreal.load_asset(new)
    # How far the root travels in one loop is the speed the clip was captured at.
    ln = a.get_play_length()
    try:
        t0 = unreal.AnimationLibrary.get_bone_pose_for_time(a, "root", 0.0, False)
        t1 = unreal.AnimationLibrary.get_bone_pose_for_time(a, "root", ln, False)
        dist = (t1.translation - t0.translation).length()
    except Exception as e:
        dist = -1; L("pose err", e)
    a.set_editor_property("force_root_lock", True)
    a.set_editor_property("enable_root_motion", False)
    EAL.save_asset(new)
    L("made", new, ok, "skel", a.get_editor_property("skeleton").get_name(), "len %.2f speed %.0f cm/s" % (ln, dist / ln if ln else 0))
