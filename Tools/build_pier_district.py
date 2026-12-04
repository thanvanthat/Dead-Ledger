"""Builds /Game/Maps/PierDistrict: the hand-placed Dead Ledger level.

Run headless (editor closed):
  UnrealEditor-Cmd.exe DeadLedger.uproject -run=pythonscript -script="<abs path>/Tools/build_pier_district.py"
Or in the editor: Tools > Execute Python Script. Re-running rebuilds the map from scratch,
so hand edits made in the editor are lost; edit this file, or stop using it once you sculpt by hand.

Layout (cm, +X east, +Y north). Streets are 1000 wide:
  Main Street  y = 0        Harbor Road y = -3200      quay + water south of y = -4000
  Cross streets at x = -4000, 0, 4000; alley x = -2000 (north); service alley y = 3050 (behind club)
"""
import unreal

MAP = "/Game/Maps/PierDistrict"
MAT_DIR = "/Game/Materials"

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
BASE_MAT = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial")


def material(name, r, g, b):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant,
                                      unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, BASE_MAT)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(r, g, b, 1.0))
    eal.save_loaded_asset(mi)
    return mi


M = {
    "asphalt":  material("MI_Asphalt", 0.012, 0.012, 0.015),
    "concrete": material("MI_Concrete", 0.06, 0.06, 0.065),
    "brick":    material("MI_Brick", 0.09, 0.035, 0.025),
    "dark":     material("MI_DarkFacade", 0.03, 0.03, 0.04),
    "club":     material("MI_VelvetRoom", 0.08, 0.01, 0.06),
    "precinct": material("MI_Precinct", 0.05, 0.06, 0.08),
    "wood":     material("MI_PierWood", 0.08, 0.05, 0.03),
    "water":    material("MI_Water", 0.005, 0.012, 0.025),
    "metal":    material("MI_Metal", 0.02, 0.02, 0.02),
    "crate":    material("MI_Crate", 0.15, 0.1, 0.05),
    "cont_red": material("MI_ContainerRed", 0.25, 0.03, 0.02),
    "cont_blu": material("MI_ContainerBlue", 0.02, 0.06, 0.2),
    "cont_grn": material("MI_ContainerGreen", 0.03, 0.12, 0.05),
    "blood":    material("MI_Blood", 0.3, 0.0, 0.0),
    "neon_pk":  material("MI_SignPink", 1.0, 0.1, 0.6),
    "neon_bl":  material("MI_SignBlue", 0.2, 0.4, 1.0),
    "neon_gr":  material("MI_SignGreen", 0.2, 1.0, 0.3),
}

# Fresh map every run.
if eal.does_asset_exist(MAP):
    eal.delete_asset(MAP)
world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)


def box(label, x0, y0, x1, y1, z0, z1, mat, folder="City", hidden=False):
    """Axis-aligned box from min/max corners, using the 100 cm engine cube."""
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor,
                                   unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    a.set_actor_label(label)
    smc = a.static_mesh_component
    smc.set_static_mesh(CUBE)
    smc.set_material(0, M[mat])
    a.set_actor_scale3d(unreal.Vector((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100))
    a.set_folder_path(folder)
    if hidden:
        a.set_actor_hidden_in_game(True)
    return a


def point_light(label, x, y, z, rgb, candelas, radius, shadows=True, folder="Lighting"):
    a = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, z))
    a.set_actor_label(label)
    a.set_folder_path(folder)
    c = a.get_component_by_class(unreal.PointLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_intensity(candelas)
    c.set_attenuation_radius(radius)
    c.set_light_color(unreal.LinearColor(*rgb, 1.0))
    c.set_cast_shadows(shadows)
    c.set_volumetric_scattering_intensity(0.35)  # a soft halo in the fog, not a white bloom
    return a


# ---------------------------------------------------------------- ground, water, edges
box("Ground", -6500, -4000, 6500, 5000, -100, 0, "asphalt")
box("Water", -9000, -9000, 9000, -4000, -400, -150, "water")
box("QuayFace", -6500, -4100, 6500, -4000, -150, 0, "concrete")
for name, x0, x1 in (("West", -6500, -600), ("East", 600, 6500)):
    box(f"QuayRail_{name}", x0, -4040, x1, -4000, 0, 100, "metal")
    box(f"QuayBlocker_{name}", x0, -4050, x1, -4000, 0, 400, "metal", "Blockers", hidden=True)

# Pier 9 jutting into the harbour; the torn ledger page is out at the end.
box("Pier9_Deck", -600, -8000, 600, -4000, -60, 0, "wood")
box("Pier9_RailW", -620, -8000, -580, -4000, 0, 100, "wood")
box("Pier9_RailE", 580, -8000, 620, -4000, 0, 100, "wood")
box("Pier9_RailEnd", -620, -8040, 620, -8000, 0, 100, "wood")
for i, y in enumerate((-5000, -6200, -7400)):
    box(f"Pier9_Bollard{i}", -500, y, -400, y + 100, 0, 70, "metal")

# Tall facades boxing in the district.
box("Edge_North", -6500, 4500, 6500, 5000, 0, 3500, "brick")
box("Edge_West", -6500, -4000, -6000, 4500, 0, 3500, "dark")
box("Edge_East", 6000, -4000, 6500, 4500, 0, 3500, "dark")

# ---------------------------------------------------------------- north row (y 500..4500)
box("Tenement_NW", -6000, 500, -4500, 4500, 0, 2400, "brick")
box("Hotel_A", -3500, 500, -2200, 4500, 0, 1800, "concrete")     # alley x -2200..-1800
box("Hotel_B", -1800, 500, -500, 4500, 0, 2600, "dark")
box("VelvetRoom", 500, 500, 3500, 2800, 0, 900, "club")           # service alley y 2800..3300
box("VelvetRoom_Sign", 1000, 470, 1600, 500, 600, 700, "neon_pk", "Signs")
box("Apartments_N", 500, 3300, 3500, 4500, 0, 2000, "brick")
box("Office_NE", 4500, 500, 6000, 4500, 0, 3000, "concrete")
box("Alley_Dumpster", -2150, 3600, -1850, 3900, 0, 150, "cont_grn")

# ---------------------------------------------------------------- south row (y -2700..-500)
box("HarborDiner", -6000, -2700, -4500, -500, 0, 700, "brick")
box("HarborDiner_Sign", -5500, -500, -5000, -470, 450, 520, "neon_gr", "Signs")
box("Precinct9", -3500, -2700, -500, -500, 0, 1500, "precinct")
box("Precinct9_Sign", -2300, -500, -1700, -470, 550, 640, "neon_bl", "Signs")
box("Precinct9_Steps", -2300, -560, -1700, -500, 0, 20, "concrete")

# Pier 9 warehouse: the crime scene. Open roof, doors south (harbour) and east (container yard).
W = "Warehouse"
box("Warehouse_N", 500, -550, 3500, -500, 0, 700, "dark", W)
box("Warehouse_S1", 500, -2700, 1800, -2650, 0, 700, "dark", W)
box("Warehouse_S2", 2200, -2700, 3500, -2650, 0, 700, "dark", W)
box("Warehouse_W", 500, -2700, 550, -500, 0, 700, "dark", W)
box("Warehouse_E1", 3450, -2700, 3500, -1800, 0, 700, "dark", W)
box("Warehouse_E2", 3450, -1400, 3500, -500, 0, 700, "dark", W)
box("Crate_1", 900, -1200, 1300, -800, 0, 400, "crate", W)
box("Crate_2", 900, -2400, 1500, -2000, 0, 300, "crate", W)
box("Crate_3", 2800, -1100, 3200, -700, 0, 500, "crate", W)
box("Crate_4", 2900, -2400, 3300, -2000, 0, 250, "crate", W)
box("VictorHale_Body", 1850, -1630, 2150, -1570, 0, 6, "blood", W)

# Container yard: cover, and Eddie's turf.
Y = "ContainerYard"
box("Container_1", 4700, -900, 5900, -650, 0, 260, "cont_red", Y)
box("Container_1b", 4700, -900, 5900, -650, 260, 520, "cont_blu", Y)
box("Container_2", 4700, -1500, 5900, -1250, 0, 260, "cont_grn", Y)
box("Container_3", 4700, -2500, 4950, -1700, 0, 260, "cont_red", Y)
box("Container_4", 5400, -2500, 5650, -1700, 0, 260, "cont_blu", Y)
box("Container_4b", 5400, -2500, 5650, -1700, 260, 520, "cont_grn", Y)

# Harbour gate booth, on the quay side clear of the traffic lanes (they reach y -3463), its arm raised.
box("GateBooth", -5650, -3950, -5300, -3720, 0, 300, "concrete")
box("GateArm", -5300, -3740, -5280, -3720, 100, 500, "cont_red")

# ---------------------------------------------------------------- lighting
LAMPS = [(-5200, 420), (-2600, -420), (-1000, 420), (1000, -420), (2600, 420), (5200, -420),   # Main St
         (-5200, -3650), (-2000, -3650), (2000, -3650), (5200, -3650),                         # Harbor Rd
         (-3550, 2500), (450, 2000), (3550, 2500), (-3550, -1600), (450, -1600), (4450, -1600),
         (-550, -5500), (550, -7000)]                                                          # Pier
for i, (x, y) in enumerate(LAMPS):
    box(f"LampPost{i}", x - 10, y - 10, x + 10, y + 10, 0, 500, "metal", "Lighting")
    point_light(f"Lamp{i}", x, y, 480, (1.0, 0.55, 0.25), 35, 1500)  # pools of light with dark gaps between

point_light("Neon_Club1", 1300, 430, 650, (1.0, 0.1, 0.6), 40, 1400, False)
point_light("Neon_Club2", 2800, 430, 650, (1.0, 0.1, 0.6), 40, 1400, False)
point_light("Neon_Precinct", -2000, -430, 600, (0.2, 0.4, 1.0), 40, 1400, False)
point_light("Neon_Diner", -5250, -430, 480, (0.2, 1.0, 0.3), 30, 1200, False)
point_light("CrimeSceneWorkLight", 2000, -1600, 600, (0.8, 0.9, 1.0), 35, 1800)
point_light("YardFlood", 5200, -1100, 750, (1.0, 0.6, 0.3), 50, 2200)
point_light("AlleyBulb", -2000, 2500, 400, (1.0, 0.7, 0.4), 15, 900)
point_light("ServiceAlleyBulb", 2000, 3050, 400, (1.0, 0.7, 0.4), 15, 900)

moon = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 3000),
                                  unreal.Rotator(roll=0, pitch=-35, yaw=40))
moon.set_actor_label("Moon")
mc = moon.get_component_by_class(unreal.DirectionalLightComponent)
mc.set_mobility(unreal.ComponentMobility.MOVABLE)
mc.set_intensity(0.4)
mc.set_light_color(unreal.LinearColor(0.5, 0.6, 1.0, 1.0))

sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 3000))
sky.set_actor_label("SkyLight")
sc = sky.get_component_by_class(unreal.SkyLightComponent)
sc.set_mobility(unreal.ComponentMobility.MOVABLE)
# No SkyAtmosphere at night, so real-time capture would be black (and warns on screen).
sc.set_editor_property("real_time_capture", False)
sc.set_intensity(0.3)

fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
fog.set_actor_label("HarbourFog")
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
fc.set_fog_density(0.02)
fc.set_fog_inscattering_color(unreal.LinearColor(0.02, 0.025, 0.035, 1.0))  # night haze, not daylight grey
fc.set_volumetric_fog(True)  # lamps still glow through it

ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
ppv.set_actor_label("NoirGrade")
ppv.set_editor_property("unbound", True)
pp = ppv.get_editor_property("settings")
pp.set_editor_property("override_vignette_intensity", True)
pp.set_editor_property("vignette_intensity", 0.6)
pp.set_editor_property("override_film_grain_intensity", True)
pp.set_editor_property("film_grain_intensity", 0.15)
pp.set_editor_property("override_color_saturation", True)
pp.set_editor_property("color_saturation", unreal.Vector4(0.7, 0.7, 0.75, 1.0))
# Auto exposure would lift the dark street to daylight; keep it in a night range (EV100).
# Calibration knob: raise both numbers to darken, lower them to brighten.
pp.set_editor_property("override_auto_exposure_min_brightness", True)
pp.set_editor_property("auto_exposure_min_brightness", -2.5)
pp.set_editor_property("override_auto_exposure_max_brightness", True)
pp.set_editor_property("auto_exposure_max_brightness", 1.0)
ppv.set_editor_property("settings", pp)

# Runtime-generated navmesh (RuntimeGeneration=Dynamic in DefaultEngine.ini) inside this volume.
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, -1500, 0))
nav.set_actor_label("NavBounds")
nav.set_actor_scale3d(unreal.Vector(70, 70, 10))  # default brush is 200 cm -> 14000 x 14000 x 2000

# ---------------------------------------------------------------- the case
CLUE = unreal.load_class(None, "/Script/DeadLedger.Clue")
SUSPECT = unreal.load_class(None, "/Script/DeadLedger.Suspect")
COP = unreal.load_class(None, "/Script/DeadLedger.Cop")
RECEIVER = unreal.load_class(None, "/Script/DeadLedger.RadioReceiver")

# Story content. Keep in sync with STORY.md and the grey-box tables in DLGameMode.cpp.
# (id, name, description, suspect, weight, chapter it unlocks, x, y)
CLUES = [
    ("glass", "Lipstick-stained glass", "Victor's whisky glass. That shade is sold only at the Velvet Room.", "marla", 1, 0, 1500, -1500),
    ("shell_casing", "Police-issue casing", ".38 Special, department stock. No street thief carries these.", "cole", 1, 0, 2600, -1900),
    ("matchbook", "Velvet Room matchbook", "Dropped in the alley Victor cut through. Marla Voss owns the Velvet Room.", "marla", 1, 0, -2000, 2500),
    ("alibi_tape", "Club security tape", "Behind the club: tape shows Marla on stage from midnight to 3 AM. She couldn't have done it.", "marla", -2, 0, 2800, 3050),
    ("ledger_page", "Torn ledger page", "Snagged on a piling at the end of Pier 9. Line 41 of the second ledger: monthly payments to badge #4471. Lt. Cole.", "cole", 1, 0, 0, -7600),
    ("gate_log", "Pier 9 gate log", "An unmarked cruiser signed in at 1:40 AM. The plate belongs to Cole's unit.", "cole", 1, 0, -5000, -3500),
    ("crowbar", "Bloody crowbar", "Eddie's crowbar, blood on the hook. Half the pier borrows it.", "eddie", 1, 0, 5800, -2000),
    ("closed_file", "Sleeper-case confession", "In an evidence box dumped behind the precinct. Tomas Reyes signed it after 19 hours with no lawyer. The typing has Cole's habits: two spaces, no commas.", "cole", 1, 3, -2000, -2950),
    ("death_reports", "Three coroner reports", "Left in the diner booth. Three dock sleepers, three 'accidental drownings', each closed by badge #4471 within a day. Nobody saw the pattern.", "cole", 1, 3, -5250, -350),
]
for cid, name, desc, who, weight, chapter, x, y in CLUES:
    c = eas.spawn_actor_from_class(CLUE, unreal.Vector(x, y, 60))
    c.set_actor_label(f"Clue_{cid}")
    c.set_folder_path("Case/Clues")
    c.set_editor_property("clue_id", cid)
    c.set_editor_property("display_name", name)
    c.set_editor_property("description", desc)
    c.set_editor_property("implicates", who)
    c.set_editor_property("weight", weight)
    c.set_editor_property("chapter", chapter)

# Cole is the trusted face: helpful first, steering you at Marla. Eddie obeys a voice on the radio.
SUSPECTS = [
    ("marla", "Marla Voss", "Victor kept my books. Dead men don't balance ledgers.",
     "So I poured him a drink. Since when is that murder?", (0.6, 0.05, 0.1), 2000, 300, 270),
    ("cole", "Lt. Ray Cole", "Rough night, kid. Start with Marla Voss, Victor owed her money. I'll keep my boys off your back.",
     "Careful where you point that badge. Accidents happen on the docks.", (0.1, 0.15, 0.5), -2000, -300, 90),
    ("eddie", "Eddie Rusk", "I unload crates. Lately the radio tells me which ones.",
     "The voice on 91.4 said leave the crowbar by the yard. I don't ask, I listen.", (0.35, 0.25, 0.1), 5200, -2100, 180),
]
for sid, name, intro, pressed, rgb, x, y, yaw in SUSPECTS:
    s = eas.spawn_actor_from_class(SUSPECT, unreal.Vector(x, y, 92), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    s.set_actor_label(f"Suspect_{sid}")
    s.set_folder_path("Case/Suspects")
    s.set_editor_property("suspect_id", sid)
    s.set_editor_property("display_name", name)
    s.set_editor_property("intro_line", intro)
    s.set_editor_property("pressed_line", pressed)
    s.set_editor_property("color", unreal.LinearColor(*rgb, 1.0))
    s.set_editor_property("female", sid == "marla")

COPS = [(-4000, 1500), (4000, 1500), (0, -3200), (-4000, -3200), (4000, -3200), (-3000, 0)]
for i, (x, y) in enumerate(COPS):
    cop = eas.spawn_actor_from_class(COP, unreal.Vector(x, y, 100))
    cop.set_actor_label(f"Cop{i}")
    cop.set_folder_path("Case/Cops")

# Radio receivers for recording the Night Caller: one in each quarter, a short sprint from anywhere.
for i, (x, y) in enumerate([(-4300, 300), (4200, -1000), (300, 3800), (-4600, -3000)]):
    r = eas.spawn_actor_from_class(RECEIVER, unreal.Vector(x, y, 60))
    r.set_actor_label(f"RadioReceiver{i}")
    r.set_folder_path("Case/Radio")

start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -2000, 100),
                                   unreal.Rotator(roll=0, pitch=0, yaw=90))
start.set_actor_label("DetectiveStart")

ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log(f"PierDistrict build: saved={ok}, actors={len(eas.get_all_level_actors())}")
