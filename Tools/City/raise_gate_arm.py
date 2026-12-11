"""Raises the harbour gate's arm. The map still had the old arm: a 9 m bar lying flat at waist height along the quay,
painted with the pink sign material, right over the gate log clue. This stands it up at 80 degrees from its booth end
and paints it container red, as build_pier_district.py does.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/raise_gate_arm.py" -unattended -nullrhi
Safe to run twice: an arm that is already raised is left alone.
"""
import math
import unreal

MAP = "/Game/Maps/PierDistrict"
unreal.EditorLoadingAndSavingUtils.load_map(MAP)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
red = unreal.load_asset("/Game/Materials/MI_ContainerRed")

for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor): continue
    c = a.static_mesh_component
    mats = [m.get_name() for m in c.get_materials() if m]
    o, e = a.get_actor_bounds(False)
    if "MI_SignPink" not in mats or abs(o.x + 4750) > 200 or abs(o.y + 3500) > 200 or e.x < 300: continue
    # Lying flat along X, from the booth end (west) to the free end. Pivot about the booth end.
    a.modify(); c.modify()  # a script move doesn't mark the map changed on its own
    end = unreal.Vector(o.x - e.x, o.y, o.z)
    up = math.radians(80)
    a.set_actor_location(unreal.Vector(end.x + e.x * math.cos(up), end.y, end.z + e.x * math.sin(up)), False, False)
    a.set_actor_rotation(unreal.Rotator(roll=0, pitch=80, yaw=0), False)
    c.set_material(0, red)
    unreal.log("raise_gate_arm: raised %s (%s)" % (a.get_actor_label(), a.get_name()))

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
