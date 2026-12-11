# Dead Ledger: studio reports

The six reports asked for by the master prompt (`MASTER_PROMPT.md`), written 10 December 2026 after reading the
code, docs, assets and repository. Everything listed as "built" was checked in the code. Proposals are proposals:
nothing in sections 2 to 6 is built unless it says **Done** or **In progress**.

**Recommendations at a glance:**
1. Make chapter 1 a demo you can't fault.
2. Stop the game pointing at clues (done 10 December).
3. Add contradictions you catch by showing evidence.
4. Make the arrest a reasoned charge, not a points count.
5. Give Locke a pin-board in his rooms.
6. Add a reconstruction of the Pier 9 night.

Everything else waits until a playtest says it's needed.

---

## Report 1: existing project audit

### Structure

| Part | What's there |
|---|---|
| Engine | UE 5.8.3, Desktop install. Plugins: Enhanced Input, Python scripting, Editor Scripting, Model Context Protocol, RigLogic, Hair Strands |
| Code | `Source/DeadLedger`: 32 C++ files, about 8,700 lines, plus `Source/Jolt` (Jolt Physics 5.7.0, MIT, built from source). **No gameplay Blueprints**: the game, its UI and its city are made in C++ and Python tools |
| Story data | `DLStory.cpp`: 7 chapters, 34 clues, 5 deductions, 3 ciphers, 44 talk choices, tapes, cast, supplies |
| Map | One map, `PierDistrict`: a 0.52 km² city in ten districts, built by `Tools/City` |
| Content | 746 MB: city meshes, people (heads, coats, uniforms), audio (30 cues, 297 voice lines), UI textures |
| Tools | Python and C# tools for the city, people, animation, voices (Kokoro), score (own composer + ACE-Step), audio import |
| Tests | 12 automation tests in `Private/Tests` (case rules, story, heat, music, traffic, car, cover, walkers, tail, satchel, broadcast, car doors) |
| Docs | `README.md` (430 lines), `GAME_ANALYSIS.md` (roadmap), `STORY.md`, `SCRIPT.md`, `OPENING.md`, `MASTER_PROMPT.md` |
| Repo | github.com/thanvanthat/Dead-Ledger, public, one branch (`main`), Git LFS for uasset, umap, wav, png, jpg, mp4 |

### Built and working

- **The case:** seven chapters playable start to finish, four endings (arrest, confession, shoot him, wrong arrest).
- **Investigation:**
  - Clues in scenes and in searchable rooms behind street doors.
  - The satchel (clues, items, deductions); deductions that join two clues.
  - Ciphers.
  - Night Caller tapes recorded at radio boxes.
- **Talks:**
  - Press, sympathise or show evidence; the right way gets a slip, the wrong way shuts the witness up.
  - Inez remembers what Locke told her.
- **Pressure:** heat, Wanted at 50, cops who take cover and flank, recognition from chapter 5.
- **City:**
  - Traffic and walkers who go somewhere.
  - Cabs, a map with routes.
  - A physics car (Jolt), Locke's rooms.
- **Presentation:**
  - Faces that blink and talk, foot IK, coat cloth.
  - Music that moves with heat and chapter; subtitles always on, with text size and a background.
- **Quality:**
  - Save and continue (chapter, clues, items, place, health).
  - Settings (graphics, audio buses, look, FOV, text).
  - 12 tests.

### Unfinished or uncommitted

| Item | State |
|---|---|
| Walkers with destinations, tailing Ashby (ch. 2), Locke's rooms | Built and checked in the game; not committed or packaged. Tail checked 10 Dec: at 5 m in the open he spots Locke on his first look back and walks off; at 22 m he walks about 230 m to the pawnshop unaware and the clue is learned |
| Clue finding without markers | **Done** 10 Dec: map marks removed, lens limited to sight with no names on evidence, clue glow dimmed. Built, tests pass, checked in the game. A cold playtest of chapter 1 is still to do |
| Packaged game in `Game/` | Older than all of the above |
| Eddie's clothes | **Done** 11 Dec: Kellan's face on the period work jacket (roadmap 2.3) |
| Cars | Locke can't be seen inside his own car (opaque windows) |
| Weather | No rain; the README lists it as placeholder work |
| Faces | MetaHuman pipeline written (`Tools/make_metahumans.py`), needs your Epic sign-in |

### Technical risks

| Risk | Detail | Mitigation |
|---|---|---|
| Git LFS quota | About 746 MB in LFS. GitHub's free LFS is about 1 GB storage and 1 GB bandwidth a month | Keep source art out of git; buy a data pack or move LFS before adding big assets |
| GPU budget | RTX 2050, 1080p: "Epic" 15.6 ms GPU (limit 16.7), "High" 11.0 ms | Measure every new effect in the packaged build; ship "High" as default (already so) |
| Story data in code | All content is C++ data; a writer can't edit it without a build | Fine for one developer; tests catch broken links. Move to data tables only if a second writer joins |
| Case logic | Arrest is a sum of points; tests have hand-written exceptions (`ashby_tail`) | The arrest redesign below replaces the sum |
| Licences | Some ambience, poses and M1911 textures came without a licence; they're git-ignored but **still used in the game** | Replace or confirm them before any public build (see report 4) |
| Single map, everything streamed by distance | Fine now; memory grows with every district | Profile memory before adding districts |

---

## Report 2: gameplay gap analysis

### The detective loop today

| Loop step | Today | Gap |
|---|---|---|
| 1. Receive a case | Chapter objective | Fine |
| 2. Travel | City, car, cabs, map routes | Fine |
| 3–4. Observe, spot details | Clues lie in scenes, rooms to search, lens | **Clues were marked** (map, lens through walls, spinning glow). Being fixed |
| 5–6. Collect, record | Satchel | Fine; "Examine" doesn't let you turn and read the object |
| 7–8. Correlate, hypothesise | 5 deductions, fixed pairs | Few; no place to think (a board) |
| 9–10. Question, interrogate | Press / sympathise / show | Good base |
| 11. Confront contradictions | **Done (11 Dec)** | Two lies: Cole's desk (gate log, ch. 1), Ashby's kettle (call book, ch. 4). Statements in the satchel; test `DeadLedger.Lies` |
| 12. Reconstruct | Missing | No moment where the player rebuilds the night |
| 13. Accuse | 3 points against one person | **A count, not a deduction** |
| 14. Consequences | Four endings, Inez remembers | Good |
| 15. Review | Missing | No end-of-case summary |

### Proposals, in order of value per effort

| Feature | Purpose | Player value | Technical design | Dependencies | Complexity | Risk | Test plan |
|---|---|---|---|---|---|---|---|
| **A. Find clues by looking** (done) | Stop showing the answer | Finding something is earned | Remove the minimap clue marks; the lens rings only what's in sight within 20 m and names no evidence; clues stop spinning and catch the light dimly | `DLMap`, `DLHUD`, `Clue` | Low | Players miss clues: watch playtests, add a scene light if a clue is never found | Build, tests, chapter 1 screenshots with and without lens; 5-person playtest timing |
| **B. Contradictions** | Real interrogation | You catch someone lying | Witnesses give statements (new data). A statement sits in the satchel; showing the clue that breaks it gives new evidence | `DLStory`, talks, satchel | Medium | Writing load: each lie needs a fair, findable clue | Story test: every statement's breaking clue exists and comes from an earlier or same chapter |
| **C. Arrest by reasoning** | The ending tests understanding | Winning means you solved it | The arrest asks for motive, means and opportunity, each picked from your evidence | `CaseFile`, arrest screen, `DLStory` | Medium | End-game frustration: let players change picks before they confirm | Accuse test: right picks solve; a missing piece is refused; wrong person fails |
| **D. Deduction board** | Make thinking visible | Pin clues, draw links; true links become deductions | A board screen in the satchel's style, opened from Locke's case board; 5 → about 12 deductions | Satchel, deductions, Locke's rooms | Medium–High | Largest UI job; gamepad navigation | Test each link's result; gamepad playthrough |
| **E. Reconstruct Pier 9** | A set-piece for the demo | You put the night in order | 4–5 event cards ordered by the player before chapter 1 closes; right order gives evidence; violence off screen (events are arrivals, a gate log, a light going out) | Ch. 1 clues, `DLGameMode` | Medium | Pacing | Test: only the right order gives the evidence |
| F. Inspect objects | Close reading | Turn a matchbook, read the back | On "Examine", a close-up of the clue mesh you can rotate, with its text | `Clue`, `DLIntro` camera | Medium | Needs real clue meshes (today: boxes) | Manual check per clue |
| G. Eavesdropping | Stealth beyond tailing | Overhear two people | Built on `DLTail`'s sight rules: stand close, unseen, for N seconds, to learn a said clue | `DLTail`, `DLStory` | Medium | One more fair clue per use | Logic test like `DeadLedger.Tail` |
| H. Case review | Closure | See what you found and missed | End screen: clues found / missed per chapter, choices made | Save data | Low | None | Manual |
| I. Rain | Atmosphere | It's noir; it should rain | Niagara rain near the camera, wet material already exists | Niagara | Medium | GPU cost on the 2050 | Before/after GPU ms in the packaged build |

**Left out on purpose** (from the 100-item catalogue):
- Forensic lab, fingerprints, blood analysis: big systems; the story doesn't hinge on them.
- Disguise: no story need.
- Procedural clues: they'd break a hand-written mystery.
- Daily routines for everyone: large; walkers already sell a living city.
- Mind palace: the deduction board does that job.
- Difficulty settings: wait for playtest data. The roadmap already has hints when stuck.

---

## Report 3: technical design

### Why C++ stays the main language

The master prompt says "Blueprint-first". Dead Ledger is already built in C++: about 8,700 lines, covered by tests.
Moving it to Blueprints would mean replacing working systems with no evidence that's needed (rule 3). New features
follow the existing pattern: story data in `DLStory.cpp`, state in the game mode, drawing in the Canvas HUD. A
Blueprint is worth adding only for something a designer tunes by hand in the editor; nothing planned needs one.

### How the systems talk today

```
DLStory (static data: chapters, clues, talks, asks, deductions, ciphers, tapes)
   │ read by
   ▼
ADLGameMode ── owns the case state: Chapter, Known clues, FCaseFile, phase, heat
   │  Learn(), CollectClue(), FinishTalk(), Accuse(), Save()
   │                                    ▲
   │ read every frame by                │ calls from the world
   ▼                                    │
ADLHUD (+ DLMap, DLSatchel)      AInteractable → AClue, ASuspect, ARadioReceiver, ADLSearchSpot, doors
                                        ▲
                                 ADLCharacter: focus trace, E to interact
UDLSave (SaveGame): Chapter, Known[], Items, supplies, magazine, tape, health, position
```

### Designs for the proposals

**B. Contradictions**
- Data, in `DLStory`:
  - `struct FDLStatement { FName Id; FName Who; int32 Chapter; const TCHAR* Text; FName BrokenBy; FName Gives; };`
  - A statement is learned like a clue: it goes into `Known` and needs no new save field.
- Flow:
  - A talk line can give a statement (the `Gives` field on asks already does this for said clues).
  - In a later talk with the same person, a new **Show** choice lists your statements from them.
  - Picking one, with its `BrokenBy` clue known, plays the caught-out reply and learns `Gives`.
- UI: a "Statements" page in the satchel, reusing the clue list drawing.
- Save: nothing new.

**C. Arrest by reasoning**
- `FCaseFile::Accuse(Suspect, Motive, Means, Opportunity)` replaces the points sum.
- Each clue gets a role tag in `FDLClue` (`EDLRole { None, Motive, Means, Opportunity }`).
- A charge is valid when each pick is a known clue with that role against that suspect.
- The arrest screen picks one of each from the satchel. The four endings stay as they are.
- Tests: the existing `DeadLedger.Accuse` is rewritten.

**D. Deduction board**
- Reuses `FDLDeduction { A, B }`: a link between A and B is correct if a deduction has that pair.
- Pins and links are saved in `UDLSave` (`TMap<FName, FVector2D> Pins; TArray<FName> Links;`) with a `SavedVersion`
  bump.
- Drawn on the Canvas like the satchel; mouse drag, or gamepad (select pin, select pin, link).

**E. Reconstruction**
- `struct FDLReconStep { FName Chapter1Clue; const TCHAR* Card; }` × 5, plus a reward clue.
- Shown when the chapter-1 objective completes.
- A wrong order costs nothing and can be retried.

### Unreal 5.8.3 compatibility

Everything above uses engine core only: Canvas HUD, `USaveGame`, line traces, automation tests. Rain needs Niagara,
which ships with 5.8. No marketplace plugin is needed. Jolt is built from source in the project, so it moves with
the engine.

---

## Report 4: art and audio

### Existing assets and their licences

| Asset | Source | Licence | Status |
|---|---|---|---|
| City meshes and materials | Made by `Tools/City` (+ Material Maker graphs, MIT tool) | Own | OK |
| People: heads, coats, uniforms | Made by `Tools/People` from Epic mannequins | Epic content licence (Unreal projects only) | OK in the game; kept out of the repo |
| Animations | Universal Animation Library (`SourceArt/UniversalAnimationLibrary`) | CC0 | OK |
| Poses | `SourceArt/Poses` | **Unknown** | Replace or confirm before release |
| Vintage car | Fab, "1930s vintage car" by NimZeWarhog | CC-BY: **credit required** | Credit them in the game's credits |
| Pistol (M1911) textures | `SourceArt/M1911Textures` | **Unknown** | Replace or confirm |
| Ambience: club, harbour, warehouse, water | `SourceArt/EssentialAmbience` | **Unknown** | Replace or confirm |
| Score: explore, tension, chase, stingers | Own composer (`Tools/Score/Composer.cs`) | Own | OK |
| Menu and opening music | ACE-Step 1.5 (`Tools/Score/make_ace_music.py`) | MIT code and weights | OK (see the note on outputs below) |
| Voices (297 lines) | Kokoro-82M | Apache 2.0 | OK; real actors are planned |
| MetaHuman (Kellan) | Epic | Epic licence | Kept out of the repo |

### Visual direction (keep)

- 1940s harbour city at night: wet setts, sodium lamps, lit windows, deep shadow.
- Dull wool coats and hats; nothing modern on screen.
- Clues draw the eye with light and placement, not markers.
- The screenshot from the 10 December tail test shows the look working: lamps pooling on wet stone, a figure ahead
  in the dark.

### Missing assets (in priority order)

| Asset | Purpose | Format / import | Free option | Licence to check | Performance |
|---|---|---|---|---|---|
| Real clue props (matchbook, glass, casing, ledger page, crowbar, cards) | Clues are boxes today; needed for close inspection (F) | FBX/GLB, < 5k tris, 1K textures | Fab free props, Poly Haven (CC0), or Blender | Per item | Negligible |
| Period clothes for speaking characters | Nothing modern on screen | Skeletal mesh on the UE5 mannequin | Fab; Marvelous Designer | Per item | Cloth is costly: keep it to coats |
| Rain (Niagara, splashes, window streaks) | Atmosphere | Niagara system near the camera | Build it (`unreal-niagara` skill) | Own | Measure: aim < 1 ms GPU |
| Licensed ambience | Replace the unknown-licence files | 48 kHz WAV loops | freesound CC0, Sonniss GDC bundles | Per file | None |
| Building kit pieces | Brick depth, window frames | Static meshes, Nanite off on the 2050 | Fab / Megascans (free with Unreal) | Unreal-only licence | Watch draw calls |

### ACE-Step 1.5 music plan

Every cue below must be original. Write captions in terms of mood and instruments; never name a composer or a film.
- **Output licence:** the code and weights are MIT. Keep the seed and caption for every cue in
  `make_ace_music.py` as a record of how it was made. Read ACE-Step's model card for any limits on generated
  output before release.
- **Format:** export 48 kHz WAV, then import with `Tools/import_audio.py`.

| Cue | Purpose | Mood / instruments | Length, BPM | Loop | Transition in `DLAudio` |
|---|---|---|---|---|---|
| MUS_Menu | Title | Done (jazz ballad, muted trumpet) | 50 s, 66 | Yes | — |
| MUS_Intro | Opening | Done (orchestral build) | 47 s, 80 | No | — |
| MUS_Investigate | Searching a scene | Sparse piano, brushed snare, upright bass, low clarinet | 90 s, 70 | Yes, bar-cut | Crossfade from Explore near a clue scene |
| MUS_Interrogate | Talks | Low strings, a ticking pulse, no melody under speech | 60 s, 60 | Yes | Ducks under voice |
| STG_Discovery | Found something important | 3–4 s: piano + vibraphone rise | 4 s | No | One-shot over the bed |
| STG_Revelation | Deduction or a contradiction caught | 6 s: brass swell, cymbal | 6 s | No | One-shot, music dips 6 dB |
| MUS_Grief | Inez's scene, endings | Solo cello and piano | 80 s, 58 | Yes | Chapter scene |
| MUS_Chase (replace) | Wanted | Driving timpani, staccato low brass | 60 s, 132 | Yes | Already wired to heat |
| MUS_CaseClosed | Ending | Warm jazz quartet resolve | 45 s, 72 | No | End screen |
| AMB_Rain | Rain bed | Steady rain on stone, distant gutters (ACE-Step does music; for rain, a CC0 recording is better) | 60 s | Yes | Ambience bus |

**Sound effects still needed:**
- Footsteps on wood and wet stone (only 3 generic steps today).
- Doors, paper handling, the typewriter, a camera shutter (only if photographs are added), rain and distant traffic.

---

## Report 5: AI tool integration

### The skills repository

- **What it is:** gamedev-skills/awesome-gamedev-agent-skills on GitHub. Apache-2.0 licence, about 14,300 stars,
  last updated 7 December 2026. The folder this project lives in (`Awesome-GameDev-Skills`) has 43 of its skills
  installed under `.claude/skills`, pinned by hash in `skills-lock.json`.
- **What it contains:** Unreal (6 skills), Godot, Unity, other engines, web engines, disciplines (16),
  genres (9) and workflows (5).
- **What isn't there:** no stealth or detective-specific skill exists. Tailing and eavesdropping design comes
  from `game-ai` and `level-design`.

| Skill | Unreal 5.8? | Use in Dead Ledger |
|---|---|---|
| `unreal-cpp-gameplay` | Yes, written for 5.8 | Every code change: UHT errors, GC-safe pointers, builds |
| `unreal-packaging` | Yes | Packaging, Shipping builds, Steam depots later |
| `unreal-niagara` | Yes | Rain |
| `unreal-enhanced-input` | Yes | Rebind menu (roadmap 6.1) |
| `unreal-behavior-trees` | Yes | Only if cop AI outgrows its 4 C++ states |
| `unreal-blueprints` | Yes | Not needed now (see report 3) |
| `dialogue-systems` | Engine-neutral | Contradictions and statements (B) |
| `game-ai`, `ai-behavior-trees-utility-ai` | Engine-neutral | Walkers, Ashby's tail, eavesdropping |
| `level-design` | Engine-neutral, Godot checks | Chapter layouts, sight lines for clues |
| `game-ui-ux` | Engine-neutral | Board, arrest screen, gamepad focus |
| `game-feel`, `camera-systems` | Engine-neutral | Clue pickup feedback, inspection camera |
| `audio-design` | Engine-neutral | Mix to about -24 LUFS, ducking under voices |
| `save-systems` | Engine-neutral | Save versioning when the board adds fields |
| `performance-optimization` | Covers Unreal | Rain and GPU budget on the 2050 |
| `game-docs` | Engine-neutral | Keeping README and roadmap true to the code |
| `steam-publish` | Engine-neutral | The demo's store page |
| Not for this game | — | Godot, Unity, Phaser, PixiJS, three.js, and the genre skills (card game, roguelike, platformer, tower defense, RPG, survival, FPS, visual novel, puzzle) |

No new skills need installing. Skills are read when a task fits, not all at once.

### ACE-Step workflow (already set up)

1. **Install:** ACE-Step 1.5 at `Desktop\ACE-Step-1.5`, models in its `checkpoints` folder. Runs offline on the
   laptop; turbo model, fixed seeds.
2. **Add a cue:** add a row to `CUES` in `Tools/Score/make_ace_music.py`: caption, length, BPM, seed, loudness.
3. **Generate:** `uv run --project C:/Users/thanv/Desktop/ACE-Step-1.5 python Tools/Score/make_ace_music.py C:/Users/thanv/Desktop/ACE-Step-1.5`
4. **Import:** `Tools/import_audio.py`, then wire the cue in `DLAudio`.
5. **Record:** keep the caption, seed and model version in git for each cue.

### Cloud AI and the editor

- **The agent (Claude Code)** reads and writes the code, runs builds, tests, packaging and the game.
- **The test driver:** play-throughs are scripted in Python inside the editor's `-game` mode. Screenshots and logs
  are checked automatically, as with the tail test.
- **Editor tools:** the project enables Unreal's Python scripting and the Model Context Protocol plugin, so editor
  tools can be driven by an agent. All tools so far are Python scripts run by the editor.
- **What AI must not do:** generate likenesses of real people, imitate existing soundtracks, or make assets from
  unlicensed sources. All AI output is reviewed and tested before it ships.

### GitHub workflow

- **Branches:** one branch, `main`. Use a branch per large feature (deduction board, arrest redesign); small fixes
  go straight to `main`.
- **What stays out of git:**
  - Unreal output (Binaries, Intermediate, Saved, DerivedDataCache) and `Game/`.
  - Epic content and the unknown-licence downloads.
  - `.cache/`.
- **LFS** is near the free limit (report 1). Check the size before each asset drop.
- **Commits:** a commit after each verified piece of work, pushed when you say so. You sign in to GitHub; the
  agent never handles tokens.

---

## Report 6: development roadmap

| Phase | Work | Depends on | Complexity | Done when (test milestone) |
|---|---|---|---|---|
| **0. Close out** (now) | Build the clue changes; tests; package; launch; commit walkers, tail, rooms, clue finding | Nothing | Low | 12 tests pass; new build in `Game/`; pushed |
| **1. Demo-quality chapter 1** | Chapter 1 played cold without markers; fix what confuses; Eddie's clothes; credits screen with the car's CC-BY credit; replace or confirm the 3 unknown-licence asset sets. *11 Dec: Eddie, credits, Jolt licence file and the gate arm done; all 8 clues photographed from 5 m and visible; licences and the human playtest still open* | Phase 0 | Low–Medium | A 5-person playtest: nobody stuck over 3 minutes; no unknown-licence asset left |
| **2. Contradictions** (B), first two **done 11 Dec** | Statements data; Show-statement choice; satchel page; 2 contradictions in chapters 1–2, then 1 per later chapter | Phase 1 | Medium | Story test proves each is fair; playtesters catch at least one unprompted |
| **3. Arrest by reasoning** (C) | Clue roles; arrest screen; `Accuse` test rewritten | Phase 2 (statements can be evidence) | Medium | All four endings still reachable (tests); a wrong charge explains what's missing |
| **4. Deduction board** (D) | Board UI; pins and links saved; 12 deductions | Phase 3 | Medium–High | Gamepad playthrough; save and load keep the board |
| **5. Reconstruction** (E) + case review (H) | Pier 9 night in order; end-of-case summary | Phase 4 | Medium | Tests; playtest |
| **6. Atmosphere** | Rain (I), new ACE-Step cues, ambience, footsteps per surface | Any time after phase 1 | Medium | GPU stays under 16.7 ms at "High" in the packaged build |
| **7. Steam demo** | Chapter 1 + 2 as the demo; store page, capsule, trailer cut | Phases 1–5 | Medium | Demo build passes a full playthrough on a second PC |

### Commercial view

- **Audience:** players of noir and detective games. Comparable published games include L.A. Noire and Frogwares'
  Sherlock Holmes series.
- **What sets it apart:**
  - One night in one city.
  - A radio voice from the dead you have to record in time.
  - A narrator who is the killer.
  - A city that turns on you from chapter 5.
- **Scope:** a 4–6 hour mystery. Keep it that size.
- **Demo:** chapters 1–2 (the crime scene, the first contradiction, the tail).
- **Store page:** lead with stills like the wet-street shots in `Marketing/`, and the trailer that exists.
- **Before setting a price:** look at what comparable indie detective games of similar length charge on Steam.
- **Sales:** no promise of sales or revenue can be made. Wishlists from a demo and festival entries are the usual
  path, and results vary widely.

### Next decision for you

Phase 0 is underway with your approval. Phases 2–5 change the story data, so before each one the agent shows the new
lines, clues and statements for your approval before writing them in.
