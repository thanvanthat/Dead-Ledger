# Dead Ledger

Third-person noir crime thriller for **Unreal Engine 5.8** (built and tested on 5.8.3).

> Saltreach, 2:13 AM. Five dead in five weeks, and a card beside each, ruled twice in red.
> Seven debts. **One** arrest. Somebody is keeping the book.

Script: [SCRIPT.md](SCRIPT.md). Story notes: [STORY.md](STORY.md).

## Play it

Double-click **`Game/DeadLedger.exe`** (no editor needed). To rebuild it after changes, editor closed:

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$PWD\DeadLedger.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -archive "-archivedirectory=$PWD\Build" -map=/Game/Maps/PierDistrict -nodebuginfo -unattended "-ubtargs=-MaxParallelActions=1"
```

Then replace `Game` with the new `Build/Windows` folder.

## Run it in the editor

**From a fresh clone.** Install [Git LFS](https://git-lfs.com) before cloning. Some content is not in this
repository and has to be added before the game runs:
- **Epic content** (licensed for Unreal Engine projects, not for a public repository): from Epic's free
  **Game Animation Sample**, copy `Characters/Mannequins`, `Characters/UEFN_Mannequin`, `Characters/UE5_Mannequins`
  and `MetaHumans` into `Content/`. `Weapons/Pistol` and `Weapons/Rifle` are Epic template content too.
- **Downloads without a licence file**, kept out until their licences are checked: the poses (`SourceArt/Poses`,
  `Content/Characters/Poses`), the M1911 textures and the *Essential Ambience* recordings (`AMB_Club`,
  `AMB_Harbour`, `AMB_Warehouse`, `AMB_Water`).

1. Right-click `DeadLedger.uproject` → **Generate Visual Studio project files** (optional, for editing code).
2. Double-click **`Open DeadLedger.bat`**. If asked to rebuild modules, click **Yes**.
3. The editor opens on `Content/Maps/PierDistrict`. Press **Play**.

Unity builds are off (`bUseUnity = false` in `DeadLedger.Build.cs`): several files share helper names that clash
when merged into one.

Open the project with **`Open DeadLedger.bat`**. Double-clicking `DeadLedger.uproject` goes
through the Epic Launcher's version picker, which doesn't know about the UE 5.8 install on the
Desktop and offers 5.6 instead. Never pick 5.6: the project won't build with it.

**Graphics and lag.** The graphics card is the limit. On an RTX 2050 at 1920x1080, "Epic" took
15.6 ms of GPU time per frame (60 FPS allows 16.7) and "High" took 11.0. First-run quality is
High (`Config/DefaultGameUserSettings.ini`); change it in Settings.

**First-start stutter.** The game ships a list of the shaders it needs
(`Build/Windows/PipelineCaches/DeadLedger_PCD3D_SM5.spc`) and prepares them at start. After big changes to
materials, refresh it: package, play with `-logPSO`, close the game normally, copy the files from its
`Saved/CollectedPSOs` and from `Saved/Cooked/Windows/DeadLedger/Metadata/PipelineCaches` (`*.shk`) into one
folder, run this, and package again:

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" -run=ShaderPipelineCacheTools expand "<folder>/*.rec.upipelinecache" "<folder>/*.shk" "$PWD/Build/Windows/PipelineCaches/DeadLedger_PCD3D_SM5.spc" -unattended -nullrhi
```

## The map: Saltreach

0.52 km² in ten districts, about 44 times the first version: 104 blocks, 1,034 building parts, 13,362 placed pieces, a
lighthouse island, a park, a cathedral hill, an ironworks. Cabs take you between 11 stands.

- `Tools/City/layout.py <work folder>` plans it: streets, blocks, the map picture (`SourceArt/Map/T_CityMap.png`) and
  `CityLayout.inl` (places, cabs and streets for the game's route finder).
- `Tools/City/build_city.py <work folder>` makes the shapes. `Tools/City/dress_district.py` places everything.
  Delete `Content/City` before running it.
- `Tools/UI/make_icons.py` draws the map and satchel icons. `Tools/UI/import_ui.py` imports them and the map picture.
- `DLWorld` draws thousands of pieces as a few instanced meshes, and moves 12 real lights to the street lamps nearest you.
  Cops more than 130 m away sleep.

### The Pier District (the first district, built by hand)

Built by [`Tools/build_pier_district.py`](Tools/build_pier_district.py). Everything is grouped in
the Outliner (City, Warehouse, ContainerYard, Lighting, Case/Clues, Case/Suspects, Case/Cops).

- **Main Street** with the **Velvet Room** (pink neon, Marla out front) and **Precinct 9** (blue
  light, Lt. Cole on the steps).
- **Pier 9 warehouse**, the open-roofed crime scene: Victor under a sheet, crates, two clues. Doors face
  the harbour and the container yard.
- **Container yard**: stacked containers for cover; Eddie and the crowbar.
- **Harbour Road and quay**: gate booth with the gate log. **Pier 9** runs out over the water,
  with the torn ledger page at the far end.
- **The alley** off Main Street and the **service alley** behind the club, where the alibi tape is.
- 18 sodium street lamps, neon, moonlight, volumetric harbour fog and a desaturated noir grade.
- **The city dressing** (Outliner folder *Dressing*): windows, doors, shops, cornices, fire escapes,
  pavements, parked cars, street furniture, neon, a skyline, three dockers sleeping rough.
  [`Tools/City/build_city.py`](Tools/City/build_city.py) makes the shapes (numpy, scipy) and
  [`Tools/City/dress_district.py`](Tools/City/dress_district.py) makes the brick, wet road, paving, planks,
  water and glass materials and places everything. Nothing solid stands within 4 m of a clue, suspect,
  receiver or cop. Delete `Content/City` before running the second one again.
- The navmesh **generates at runtime** (`RuntimeGeneration=Dynamic`), so you can move buildings
  without rebuilding paths.

To regenerate the bare district (this **overwrites hand edits**; run the City tools after it), close the editor and run:

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" -run=pythonscript "-script=$PWD\Tools\build_pier_district.py" -unattended -nullrhi
```

If a build fails with `C1076 internal heap limit`, the machine is low on RAM: add `-MaxParallelActions=1`.

Command-line build (editor closed):

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Build\BatchFiles\Build.bat" DeadLedgerEditor Win64 Development "-Project=$PWD\DeadLedger.uproject" -WaitMutex
```

Tests (six: accuse, broadcast, heat, music, satchel, story). The story test fails if a chapter can't be finished:

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" "-ExecCmds=Automation RunTest DeadLedger;Quit" -unattended -nullrhi -nosplash
```

## Characters: faces, clothes and aim

- **Faces and clothes** are made by [`Tools/People`](Tools/People): `export_base.py` reads the base face and
  mannequin, `build_people.py` (numpy, scipy) sculpts nine heads, paints skin and eyes and cuts four outfits,
  `import_people.py` brings them into `/Game/People` (delete that folder first). They are stylised.
  - **Cloth, not skin.** Before cutting the clothes, `drape()` fills the hollows of the mannequin's muscles (outward
    only, sleeves and legs kept apart), so coats hang like cloth instead of showing the body. Under a coat the
    trousers are 2.5 cm slimmer and the coat skirt has room in front for the knee, so a running stride no longer
    pushes the leg out through the coat.
  - **Hang and ease.** `hang_from_peaks()` lets the coat fall from the chest and shoulder blades instead of following
    the muscles beneath, sleeves have room up the arm, and the skirt starts under the belt so its seam never shows.
    To change the cut without remaking the cast: `export_base.py` and `build_people.py` into a work folder, then
    `refit_bodies.py <work folder>` writes the four outfits into the `SK_` bodies in place.
  - **Fabric.** Clothes use `M_Wool` (coats, tinted per person) and `M_Cotton`, built by `fabric.py` on the Cloth
    shading model with a twill weave and soft wrinkles from `make_fabric.py`. `refit_fabric.py` rebuilt the old flat
    materials into these.
  - **Coat tails.** The skirts of the two coats are Chaos Cloth: free below the belt, most at the hem, held at the
    belt and sleeves, kept off the legs by the mannequin's physics asset. `coat_cloth.py` adds it (run it again after
    `import_people.py` or `refit_bodies.py`, which rebuild the coats without it). Street walkers turn it off.
  - **Eddie** wears Kellan's MetaHuman face on the dockers' work jacket. Kellan's own body comes with a hoodie, cargo
    trousers and running shoes, which are modern, so it isn't worn (`ReadyMade` in `DLMannequin.h`).

- **Poses.** `Tools/import_poses.py` imports the lying and sitting mocap poses in `SourceArt/Poses` straight
  onto the mannequin skeleton. One lies under Victor's sheet (a sheet, no wounds, no blood); two sitting ones are the
  sleeping dockers. Keep violence off screen.
- **The gun** is an M1911 made by `Tools/build_m1911.py`, using the steel and walnut of the texture pack in
  `SourceArt/M1911Textures`. The pack has no gun model and its sheets fit only its own, so most of it can't be used.

- **Bodies and animation.** Everyone is an Epic UE5 mannequin driven by `UDLAnimInstance`
  (C++, no Anim Blueprint): unarmed walk/run in 8 directions, idle and sprint from Epic's **Game Animation Sample**
  (its neutral motion-capture loops, retargeted onto our mannequin by
  [`Tools/Animation/retarget_gas.py`](Tools/Animation/retarget_gas.py) into `/Game/Characters/Mannequins/Anims/Neutral`;
  Epic content, for Unreal Engine projects only), falling, and while aiming a crossfade to the pistol walk/jog set.
  The sample's motion matching (its Anim Blueprint) isn't used: it needs its own Blueprint character. The arms hold the gun up while the legs strafe, and the
  `AO_Pistol` aim offset bends the spine to the camera's pitch (or a cop's pitch toward you).
- **Universal Animation Library 1 and 2** by [Quaternius](https://quaternius.com) (CC0; sources and
  licence in `SourceArt/UniversalAnimationLibrary`). All 84 clips are retargeted onto the mannequin
  in `/Game/Characters/UAL/Anims`; only the ones the code uses ship in a build. In use: sprint,
  picking up a clue, using a radio, flinching when hit, and the suspects
  (Marla folds both arms, Cole is on a call, Eddie waits; they gesture when questioned and shake
  their head once you hold evidence). Re-import with the editor **closed** (rebuilds the folder):

  ```powershell
  & "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" -run=pythonscript "-script=$($PWD -replace '\\','/')/Tools/import_ual.py" -unattended -nullrhi
  ```

  To play another clip: add it to `FDLActionClips` and call `DLMannequin::Act(Mesh, &FDLActionClips::X, bUpperBody)`.
- **Moving faces.** Every head blinks, looks around, talks and shows a mood (`DLFace`). The 12 motions come from
  Epic's MetaHuman base face rig, read by `Tools/People/face_rig.py` and stored as morph targets. Run that file to
  check them.
- **Full MetaHumans.** Any character whose `/Game/MetaHumans/<Name>/` folder holds a skeletal mesh with `Face` in its
  name wears it at Begin Play, with every groom binding in that folder (hair, brows, stubble) and the folder's own hair
  materials. Without one, the head from `Tools/People` is worn. Its face rig (RigLogic) is driven by the same blink,
  look, talk and mood weights as the other heads (`FaceControls` in `DLAnimInstance.cpp`).
  - **Eddie wears the face of Kellan**, Epic's ready-made MetaHuman in the free Game Animation Sample (copied from the Launcher's
    vault cache; Epic content, licensed for Unreal Engine projects only). The `ReadyMade` map in `DLMannequin.h` says
    who wears which. More ready-made heads: Fab's free City Sample Crowds (Add to Project), then add a line there.
  - Hair is strands only (no cards), about 6-8 ms on an RTX 2050 when his head fills the screen in a talk.
  [`Tools/make_metahumans.py`](Tools/make_metahumans.py) builds the four. What it needs:
  1. **MetaHuman Creator Core Data** for UE 5.8: 5.3 GB download, 6.2 GB on disk. Epic Games Launcher, Library, the
     5.8 engine, arrow next to Launch, Options, tick it, Apply. If the engine shows Update or Resume, finish that first.
  2. About 25 GB free on C:.
  3. An Epic account and internet: the face rig and skin textures are made on Epic's servers.
  4. The **MetaHuman Creator** plugin (`-EnablePlugins=MetaHumanCharacter` below turns it on for the build only).
  5. Epic recommends 16 CPU cores, 32 GB RAM and an RTX 3070 with 8 GB. With less, build one face at a time
     and expect it to be slow or to run out of memory.

  ```powershell
  & "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" -run=pythonscript "-script=$($PWD -replace '\\','/')/Tools/make_metahumans.py Detective" -EnablePlugins=MetaHumanCharacter -AllowCommandletRendering -unattended
  ```

## Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move / look | WASD / mouse | Left / right stick |
| Sprint | Left Shift | L3 |
| Jump | Space | A / Cross |
| Aim (over-shoulder) | Right mouse | LT |
| Fire revolver | Left mouse | RT |
| Examine / question / record radio / open a door / search / get in or out of the car | E | X / Square |
| Drive (in the car) | W / S throttle and brake, A / D steer, mouse looks | Left stick |
| In a talk: pick press / sympathise / show, then say it | W / S, then E | Stick or D-pad, then A |
| Arrest | F | Y / Triangle |
| Reload | R | RB |
| Torch / lens / field dressing | L / V / H | D-pad down / up / left |
| Quick wheel (hold) | Tab | LB |
| Satchel | I | D-pad right |
| Map | M | Back / Share |
| Pause menu (case file, map, satchel, settings, customize) | P or Esc | Start / Options |
| On the map: move, zoom, mark a place | WASD or right-drag, wheel, click | Stick, triggers, A |
| Menu: move, change, select, back | WASD or arrows, Enter, Esc or Backspace, mouse | D-pad or stick, A, B |
| Menu: switch tab | Q / E | LB / RB |
| Skip the opening | Space, Enter or Esc | A or Start |

In the editor's Play-In-Editor, **Esc stops PIE**: use **P** for the pause menu there.

## The city: police, buildings and your car

- **Why the police are on the streets.** Victor Hale has been found dead at Pier 9, so every crossing in the district
  has an officer on it. A third of them guard a corner and face the street; the rest walk a short beat along one street
  at a walk, stopping at each end to look up and down it. They only run when you are Wanted. (Before this they picked a
  random spot within 30 m every ten seconds, which is why they seemed to roam about for no reason.)
- **Every street door opens.** Walk up to any door on a tenement, walk-up, house, hotel, office, shop, diner, bar, shed,
  church, the Courthouse or Precinct 9 and press E. Inside is a room that fits the building (home, office, shop, bar,
  store or chapel) with things to search: drawers, desks, wardrobes, tills, filing cabinets, crates. Each can be
  searched once. About half hold a paper (letters, receipts, memos, ledgers: all invented, and they fill in the case and
  the city), a quarter something for the satchel, the rest nothing. The same door always gives the same room. You
  can't go in while you're Wanted. The Pier 9 warehouse and the lighthouse keep their own insides.
- **Your car** is parked outside Precinct 9: a big late-thirties sedan, blue with a cream canvas roof, chrome grille and
  side pipes. E gets in and out: Locke walks to the driver's door (the other one if something's in the way), opens it,
  sits down behind the wheel and pulls it shut, and gets out the same way. W/S drive and brake, A/D steer. It is a real vehicle in Jolt (below): four sprung
  wheels, rear drive, three gears and a light traction control. The body squats, dives and leans on its springs, the headlamps light the street and the tail lamps brighten on the brake. The
  engine is a straight six that climbs through three gears (`Tools/make_engine.py` makes the two loops). The car is a
  green car icon on the map ("Your car"), at the edge of the minimap when it's far off; mark it to get a route back.
  It stops on anything solid and never hurts anyone. A real hit crunches (louder the harder), shakes the camera,
  stops a traffic car dead (it honks at you) and bends a lamp post over, its light going with it; a glancing blow
  scrapes along. Nothing else dents.
  - **Model:** ["1930s vintage car"](https://www.fab.com/listings/eab4461b-9abf-49ab-86ad-d7888664dcd4) by
    **NimZeWarhog**, from Fab, under Creative Commons Attribution (CC-BY): the game must credit them. The GLB is in
    `SourceArt/VintageCar`. `Tools/City/build_vintage_car.py <work folder>` splits off the road wheels and scales it to
    4.7 m; `Tools/City/import_vintage_car.py <work folder>` (Unreal, `-EnablePlugins=GeometryScripting`) makes
    `/Game/Vehicles`.
  - **The city's other cars** are the same model in the colours of the day (mostly black, then maroon, green, grey,
    cream and blue); the cabs are amber. `Tools/City/park_vintage_cars.py` swaps them in. Run it again after
    `dress_district.py`, which puts the old sedans back.
- **Physics: Jolt.** [Jolt Physics](https://github.com/jrouwe/JoltPhysics) 5.7.0 (MIT, Jorrit Rouwe) is compiled
  into the game as its own module (`Source/Jolt`) and runs beside Unreal's physics, which still does walking and
  traces. It moves three things. **Your car.** **Loose street props**: bins and barrels within 25 m of you come loose,
  so a bullet rattles a bin and the car shoves barrels aside; once still and out of sight they go back to being part
  of the street. **A cop who goes down** falls as a ragdoll of eleven bodies with joints, pushed the way the shot came.
  The street around whatever Jolt is moving is copied in as static bodies, and people and traffic as moving ones.
  Code: `DLJolt.cpp`. Test `DeadLedger.Car` drives the car on a test slab (pull-away, turn, brakes, a dropped box).
- **Traffic**: 18 cars (the same model, mostly black, a few cabs) drive the streets near you on the right, at about
  36 km/h. They take corners the way a real car does: the rear axle follows a circle the steering can reach,
  slowed to a speed the tyres can hold, and every part of the car stays on the asphalt (test
  `DeadLedger.Traffic`). On narrow streets they pull out round parked cars when the other lane is clear and
  otherwise wait tucked in to the kerb; they stop for people and for each other, and never hurt anyone. They see
  your car too: they brake for it, ease over in their lane when it's in the way or coming at them, pull round it when
  it's parked, honk when you block them or drive at them, and never pass through it. A car that
  gets more than 240 m away comes back 110 to 200 m off, on a street you can't see yet. The dead ends (Pier 9, the
  lighthouse causeway) have none. Code: `DLTraffic.cpp`, on the street map in `CityLayout.inl`. The patrol cops now
  stand on the pavement corner of their crossing rather than in the road.
- **People out at night**: 14 walkers (overcoats or work jackets in dull colours) on the pavements near you. Each
  is going somewhere: a corner 30 to 110 m off, by the shortest way round the pavements, crossing only where the way
  needs it, on the zebras, when no car is coming (tests `DeadLedger.Walkers`). On the way some stop at a shop window;
  at the end they wait on the corner (arms folded, a smoke) before setting off again. A quarter come in twos and stand
  talking first. A gunshot within 35 m, or your gun pointed at one, and they run, then crouch with their heads down;
  barge into one and he staggers and turns to look at you. Halfway over the road with a car coming, they run the rest
  of the way. Nobody stands in the road. Like the traffic, one that gets far away comes back on a corner out of
  sight. Code: `DLWalker.cpp`.
- **Finding clues**: nothing points at them. A clue is a small object catching the light where it lies; the map
  doesn't show them. The lens (V) rings what's worth a look within 20 m and in plain sight, and puts no name on
  evidence: walk over and look.
- **Your rooms**: Locke lives in the lodging house nearest Precinct 9 (a gold house on the map; the door says
  *Go into your rooms*). Rest on the bed (health back, the case saved), read the case board (how much you have on
  each suspect, out of the 3 an arrest needs) or open the desk drawer (a box of 14 rounds, once a chapter).
  Code: `DLInterior.cpp`.

## Opening, menus and settings

- **Title screen** over the harbour skyline: Continue, New case, Settings, Customize, Quit.
- **Saving** is automatic at every find, talk, chapter and cab ride.
- **Chapters** open with a letterboxed scene. Talks cut between close-ups of the two faces.
- **Satchel:** supplies, evidence, tapes and conclusions. Work ciphers on the wheel, hold clues up against each other.
- **Opening** (48 s, skippable; see [OPENING.md](OPENING.md)). Letterboxed shots,
  typewriter narration, the title card on the braam. *Settings → Skip opening* turns it off.
- **Pause** has five tabs: **Case file**, **Map**, **Satchel**, **Settings**, **Customize**. Music keeps playing, ducked, while paused.
- **Settings:** five volume buses (master, music, SFX, ambience, UI), window mode, resolution,
  quality, V-Sync, frame cap, brightness, film grain, look sensitivity, invert Y, field of view,
  text size, caption background, minimap, skip opening. Saved to `GameUserSettings.ini`. The list ends with the
  credits; the licence texts of third-party code in the game (Jolt) ship as plain files from `Content/Licenses`.
- **Customize:** body (broad/slim), coat colour, crosshair style and colour, with a live preview
  of the detective.
- **Map:** full screen, coloured by district, with roads, icons, a legend, pan, zoom, your own mark and a pink route along
  the streets. The minimap turns with you and shows the same route. Cops appear when near or when you are wanted.

To launch straight into play (tests, quick iteration), add `?skipmenu` to the map URL. `-DLChapter=4` on the command
line starts at chapter 4 (for testing).

## Score and sound

Original score, composed in code: [`Tools/Score/Composer.cs`](Tools/Score/Composer.cs).
D minor at 90 BPM over a D pedal: Dm, B♭, E♭ (the Neapolitan, the "wrong" chord), A. A three-note
piano motif (D, F, E♭), ticking spiccato strings, brass braams, taiko, a Shepard riser and a
ghost radio voice.

| Cue | Use |
|---|---|
| `MUS_Menu` | Title screen loop: a noir jazz ballad from ACE-Step 1.5 (`Tools/Score/make_ace_music.py`) |
| `MUS_Intro` | The opening (52 s): an ACE-Step overture into the composer's braam on the title card |
| `MUS_Explore`, `MUS_Tension`, `MUS_Chase` | Three synced stems. Tension comes in with heat, a broadcast or chapter 3; chase while wanted. Each layer holds 8 s before it fades, so it never flip-flops. |
| `STG_*` | Stingers: clue, broadcast, wanted, solved, failed. Music ducks under them. |
| `SFX_*`, `UI_*`, `AMB_Radio` | Gunshot, footsteps (3 takes, pitch varied), cuffs, tape record, heartbeat under 60 health, radio static at receivers on air, menu clicks, typewriter |
| `SFX_EngineIdle`, `SFX_EngineDrive` | The car's straight six at 650 and 1800 rpm, made by `Tools/make_engine.py`; the car pitches and crossfades them with the revs and throttle |
| `SFX_Crunch`, `SFX_Horn` | A crash (thump, folding metal, glass) and a two-tone 1930s horn, made by `Tools/make_car_sounds.py` |
| `AMB_Harbour` | Real recordings: city skyline and waves with a far siren and car horn, a 60 s loop |
| `AMB_Water`, `AMB_Club`, `AMB_Warehouse` | Real recordings placed in the world: water at the pier, voices behind the Velvet Room and diner doors, hum in the warehouse |

The real recordings are the *Essential Ambience* pack (`SourceArt/EssentialAmbience`), mixed by
`Tools/mix_ambience.py`, which fails if a loop would click or clip.

### Voices

Every spoken line is a recording: 297 files, about 22 minutes, in `Audio/Voice`. `Tools/Voice/make_voices.py` reads the
lines out of `DLStory.cpp` and `DLIntro.cpp`, speaks them with **Kokoro-82M v1.0** (free, Apache 2.0, runs offline on the CPU)
and masters them. Nobody real is imitated: each voice is a blend of the model's stock voices.

- Ashby (also the narrator), Cole, Marla, Eddie, Inez, Pell, Victor, the police radio and the cops each have their own voice.
  Locke has two, one for each body in Customize (`_slim`).
- Every file is -19 LUFS with peaks under -1.5 dB. Talks carry the echo of where they happen. Victor sounds like a worn tape
  over the air, and the fake tape sounds too clean.
- `UDLAudio::Say` plays them, ducks the music and drives the mouths. The **Voices** slider sets their level.
- Changed a line? Run the script again (about 2 minutes), then import. The Story test fails if a line has no recording.
  How to get the model is at the top of the script.

Rebuild the score (about 20 s), then import the audio with the editor **closed**:

```powershell
powershell -ExecutionPolicy Bypass -File Tools/Score/compose.ps1
```

```powershell
& "C:\Users\thanv\Desktop\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DeadLedger.uproject" -run=pythonscript "-script=$($PWD -replace '\\','/')/Tools/import_audio.py" -unattended -nullrhi
```

`Audio/levels.txt` lists each file's RMS and peak. Music sits around -24 dBFS RMS with peaks
under -1 dB; sliders are squared before they become gain, and 0 is silence.

**Before selling the game, check the licences** of the poses, the M1911 textures and the ambience pack: the
downloads came without licence files.

## Design (one page)

**Pillars:** listening over shooting · every shot has a cost · the official story is wrong.

**Loop:** search a scene → talk to people → work the cipher and put clues together in the satchel → follow it across the
city on foot, by car or by cab, searching the buildings on the way → record the Night Caller at a green radio box within 45 s → make your one arrest.

An arrest needs **3 net evidence** on one suspect. The coroner, Dr. Pell, looks guilty early and is cleared in chapter 4.

**Talks:** after the lines, choose **press**, **sympathise** or **show evidence** (W / S, then E). The right way in
gets a slip, which goes in the satchel as evidence; the wrong way shuts the witness up for the chapter. Some choices
have no right answer: what Locke tells Inez in chapter 3 comes back in the ending.

**Lies:** some things people tell you go into the satchel as statements (under tapes and conclusions). Find the clue
that breaks one and the next talk with that person is the catch: Locke reads it back, picks **THAT'S NOT TRUE**, and
gets new evidence. It works even on a witness who has shut you out, and opens them up again. Cole's desk alibi
breaks on the Pier 9 gate log (chapter 1); Ashby's kettle breaks on the Infirmary call book (chapter 4).
Data: `DLStory::Lies()`, test `DeadLedger.Lies`.

**Tailing:** in chapter 2, when you've talked to Ashby he tips his hat and walks off across the city. Follow him
without being seen and you learn where he goes at three in the morning (evidence against him). A bar at the top of
the screen shows how wary he is. It fills while you're in his sight: faster when you're close, running or aiming,
and much faster when he stops to look back over his shoulder (the bar says so). It fills slower when you're one face in a crowd or behind a
windscreen, and empties while he can't see you. Full and he runs; more than 45 m behind for 10 s and you've lost
him. Either way, talk to him again to try once more. Code: `DLTail.cpp`, test `DeadLedger.Tail`.

**Endings:** arrest Ashby with the evidence · confess your own part in the Reyes case at the last talk · shoot him ·
arrest the wrong person.

**Heat:** each shot +30, hitting a cop +15, killing one maxes it. At 50 you are **Wanted** and
the crooked cops hunt you. Heat cools 4/s only while no cop can see you. From chapter 5, when Cole has told the Courier you are the Auditor, a cop who keeps you in sight for about 4 s
recognises you and you are Wanted. In chapter 6 the whole force is told to look for you.

**Lose conditions:** wrong arrest · shooting a suspect · dying. You go back to the last thing you found.

## Code map (`Source/DeadLedger`)

| File | Role |
|---|---|
| `DLStory` + `CityLayout.inl` | All the words and places: chapters, cast, talks, clues, ciphers, deductions, tapes, supplies, streets. Change the story here. |
| `CaseFile.h` | Pure rules: evidence, arrest verdict, tape order, satchel, heat. Unit-tested. |
| `DLWorld` | Instanced city pieces, the pooled street lights, the lighthouse beam. |
| `DLSave` | What is saved. |
| `DLGameMode` | Chapters, talks, broadcasts, what is known, saving, cabs, win/lose. |
| `RadioReceiver` | Green radio box; press E while on air to record the broadcast. |
| `DLCharacter` | Detective: camera, Enhanced Input built in code, interact, pistol, aim/death anims, health. |
| `Interactable` → `Clue`, `Suspect`, `CabStand`, `RadioReceiver` | Things you press E or F on. The game mode spawns them from `DLStory`. |
| `DLMannequin.h` | Shared body setup: UE5 Manny/Quinn, pistol on `HandGrip_R`, muzzle socket, aim input, MetaHuman face lookup. |
| `DLAnimInstance` | Native locomotion, upper-body aim, foot IK and one-off actions (`UDLAnimInstance`) and the copy-pose instance that carries MetaHuman heads. |
| `Bullet` | The visible bullet, muzzle flash and spark. Does the damage where it lands. Glow material: `Tools/make_tracer.py`. |
| `Cop` + `CopController` | On duty: guard a corner or walk a beat (`DLStory::Beat`) → when Wanted, the nearest cop pins you and the others flank: each runs to cover (hidden from you, never past you), waits, steps out to shoot, ducks back → search last-known. Navmesh (Recast) with Detour crowd steering, so cops step round each other; straight-line fallback. |
| `DLInterior` | Doors (found by the facade's door material), the rooms built behind them, and the things to search. |
| `DLCar` | Locke's car: doors that swing on their hinges, a cabin with a bench and wheel; he sits in it and his move keys steer it. Crashes: crunch, shake, bent lamps. |
| `DLJolt` | The Jolt world: the car, loose props, ragdolls, and the street copied in around them. |
| `DLTail` | Tailing: the mark's walk, when he looks back, and how wary he grows. |
| `DLTraffic` | The city's traffic: lanes, corners, overtaking, and reacting to your car. |
| `DLWalker` | People on the pavements: where they're going, waiting, talking, running from shots. |
| `DLHUD` | Canvas HUD: objective, ammo, lens marks, prompts, endings, letterbox and captions. |
| `DLMap.cpp`, `DLSatchel.cpp` | Parts of `ADLHUD`: minimap, full map and route; satchel, cipher wheel, quick wheel. |
| `DLMenu.cpp` | The menus (part of `ADLHUD`): title, pause tabs, settings, customize, confirm. A screen stack. |
| `DLPlayerController` | Pause and map keys, menu navigation input (works while paused), mouse cursor. |
| `DLSettings` | Saved options (`UGameUserSettings` subclass): volumes, display, controls, accessibility, look. |
| `DLAudio` | Voices, music stems, stingers, ducking, SFX with variation, footsteps, ambience. |
| `DLIntro` | `ADLCinematic`: title view, opening, chapter scenes, talk close-ups, customize preview. |

## Third-party code and tools

| What | Licence | Used for |
|---|---|---|
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) 5.7.0 | MIT (`Source/Jolt/LICENSE.txt`) | The car, loose props and ragdolls (above). Compiled from source. |
| [Recast & Detour](https://github.com/recastnavigation/recastnavigation) | Zlib | Ships inside Unreal as its navmesh. Tuned in `Config/DefaultEngine.ini` (agent height 190 cm for the cops' 184 cm capsule, steps up to 40 cm for kerbs and pier steps); cops use Detour crowd steering. Walkers keep to their pavement lanes and don't need it. |
| [Material Maker](https://github.com/RodZill4/material-maker) 1.8 | MIT | A tool, not shipped. Its graphs (`Tools/City/MaterialMaker`, from its examples) make the textures on the brick walls, the rust on corrugated iron and the worn paint; `Tools/City/street_textures.py` adds them to the city's materials. The wet setts graph (`dl_setts.ptex`) is ready but the 1.8 command line wouldn't export it: export it from the app by hand. |
| [ACE-Step](https://github.com/ace-step/ACE-Step-1.5) 1.5 | MIT (code and weights) | A tool, not shipped: the title and opening music (`Tools/Score/make_ace_music.py`). |
| Kokoro-82M v1.0 | Apache 2.0 | The voices (above). |

[ozz-animation](https://github.com/guillaumeblanc/ozz-animation) is not used: Unreal's own animation system already
does what ozz does (skeletal playback, blending, retargeting), so a second runtime would mean converting every skeleton
and clip for nothing.

## Taking it toward production (what's placeholder)

This is a small story game, not a shipped AAA game. Art, animation, audio,
VO and level art come from a team or a store. In priority order:

1. **Level art.** The city is built in code. Swap in kit pieces (Fab / Megascans) and add rain (Niagara). Keep
   the street widths: the navmesh and sight lines depend on them.
2. **Characters.** Faces and clothes are built in code and the faces move. Feet plant on kerbs (foot IK) and coat
   tails swing (Chaos Cloth). Next: full MetaHumans, Niagara muzzle flash and impact effects.
3. **Input assets.** Move the code-built bindings to `IA_`/`IMC_` assets so you get a rebind menu
   (see the `unreal-enhanced-input` skill).
4. **Cop AI.** Cover and flanking are in `CopController` as four C++ states. Port to a StateTree with EQS once
   they need radio calls or more roles (see the `unreal-behavior-trees` skill).
5. **Dialogue and UI.** Talks have press / sympathise / show choices, kept as data in `DLStory::Asks`. Move them to
   Ink or Yarn if the branching grows (`dialogue-systems` skill).
6. **Audio.** The score is synthesized: have a composer re-record it with live strings and brass
   (the cue list and structure above are the brief), replace the computer voices with actors, and move the mix
   to MetaSounds or Wwise/FMOD.
