"""Parks the 1930s sedan (SM_VintageParked, from import_vintage_car.py) wherever the map had the old street sedans,
in the colours of the day: mostly black, then maroon, bottle green, grey, cream and the odd blue.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/City/park_vintage_cars.py" -unattended -nullrhi
Run it again after dress_district.py, which brings the old sedans back. Safe to run twice.
"""
import random
import unreal

MAP, DEST = "/Game/Maps/PierDistrict", "/Game/Vehicles"
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
car = unreal.load_asset(DEST + "/SM_VintageParked")
PAINTS = [("Black", 40), ("Maroon", 15), ("Green", 13), ("Grey", 15), ("Cream", 9), ("", 8)]  # "" is the car's own blue
paint = {n: unreal.load_asset(DEST + ("/MI_Vintage_Paint" + n if n else "/MI_Vintage_Paint")) for n, _ in PAINTS}
R = random.Random(1947)
OLD = ("SM_CarA", "SM_CarB", "SM_VintageParked")


def pick():
    return R.choices([n for n, _ in PAINTS], [w for _, w in PAINTS])[0]


unreal.EditorLoadingAndSavingUtils.load_map(MAP)
singles = groups = 0
INST = unreal.load_class(None, "/Script/DeadLedger.DLInstances")
rows = []
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor):  # the cars near the case, one actor each
        c = a.static_mesh_component
        if c.static_mesh and c.static_mesh.get_name() in OLD:
            c.set_static_mesh(car)
            c.set_material(2, paint[pick()])
            singles += 1
    elif a.get_class() == INST and any(str(t) in ("CarA", "CarB", "Car") for t in a.tags):  # the rest of the city
        c = a.get_component_by_class(unreal.HierarchicalInstancedStaticMeshComponent)
        rows += [c.get_instance_transform(i, True) for i in range(c.get_instance_count())]
        eas.destroy_actor(a)

# One instanced group per colour.
by_paint = {}
for t in rows:
    by_paint.setdefault(pick(), []).append(t)
for name, ts in by_paint.items():
    a = eas.spawn_actor_from_class(INST, unreal.Vector(0, 0, 0))
    a.set_actor_label("City_Car" + (name or "Blue"))
    a.set_folder_path("Dressing/Saltreach")
    a.set_editor_property("tags", ["Car"])
    c = a.get_component_by_class(unreal.HierarchicalInstancedStaticMeshComponent)
    c.set_static_mesh(car)
    c.set_material(2, paint[name])
    c.set_collision_profile_name("BlockAll")
    c.set_editor_property("can_ever_affect_navigation", True)
    c.set_editor_property("cast_shadow", True)
    c.set_editor_property("affect_distance_field_lighting", False)
    c.set_cull_distances(8370, 9000)
    c.add_instances(ts, False, True)
    groups += 1

unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.log(f"[park] {singles} cars near the case, {len(rows)} along the city's kerbs in {groups} colours")
