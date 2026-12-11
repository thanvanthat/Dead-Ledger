# DEAD LEDGER: master prompt for AI-assisted development

Paste this at the start of a session with an AI coding agent. It tells the agent what the game is, what already
exists, the rules it must keep, and what to do first.

---

## 1. The project

| | |
|---|---|
| **Game** | Dead Ledger: a third-person noir detective thriller, set in a fictional 1940s harbour city, Saltreach |
| **Engine** | Unreal Engine **5.8.3**, installed at `C:\Users\thanv\Desktop\UE_5.8`. Never use 5.6. Do not update to 5.8.4 |
| **Project** | `C:\Users\thanv\Desktop\Awesome-GameDev-Skills\DeadLedger` |
| **Repository** | https://github.com/thanvanthat/Dead-Ledger (public, branch `main`) |
| **Code** | **C++ first** (`Source/DeadLedger`). The game is built in code; there are almost no Blueprints. Add Blueprints only where a designer-facing asset clearly helps |
| **Skills** | The Awesome-GameDev-Skills repo this project lives in: `..\.claude\skills` |
| **Music** | ACE-Step 1.5 (title and intro music already made with it) |
| **Platform** | Windows PC |
| **Developer** | Solo, on a laptop with an RTX 2050 and 12 GB RAM |
| **Goal** | A polished, commercially viable detective game one person can finish |

The story: Detective Locke works the "Ledger" killings across seven chapters in one night. Dr. Julian Ashby is the
killer, Dr. Pell the red herring (cleared in chapter 4), Lt. Ray Cole the crooked cop who frames Locke. Others:
Inez Reyes, Marla Voss, Eddie Rusk. `STORY.md`, `SCRIPT.md` and `Source/DeadLedger/Private/DLStory.cpp` hold the
story; the code file is the source of truth.

## 2. Read these before doing anything

1. `README.md`: what is built, controls, the one-page design, the code map, placeholders.
2. `GAME_ANALYSIS.md`: the roadmap, with every task marked Done or not.
3. `STORY.md`, `SCRIPT.md`, `OPENING.md`: the story, the screenplay, the opening.
4. `Source/DeadLedger/Private/DLStory.cpp`: chapters, cast, talks, clues, ciphers, deductions, tapes.
5. `git log` and `git status`: what changed lately and what is not committed yet.

Do not assume a feature exists or is missing. Check the code.

## 3. What already exists (do not rebuild it)

| Area | Built | Where |
|---|---|---|
| Investigation | Clues lying in scenes, searchable rooms behind every street door, a lens (V), a torch | `Clue`, `DLInterior` |
| Evidence journal | The satchel (I): clues, items, deductions | `DLSatchel` |
| Clue correlation | Deductions: put two clues together for a new piece of evidence | `DLStory` (deductions) |
| Puzzles | Ciphers (shift letters until the card reads) | `DLStory` (ciphers) |
| Audio clues | The Night Caller: record a dead man's tape at a radio box within 45 s | `RadioReceiver`, `DLGameMode` |
| Interrogation | Press, sympathise or show evidence; the right way gets a slip, the wrong way shuts the witness up | `DLGameMode` talks |
| Memory of choices | What Locke tells Inez comes back in the ending | `DLStory` asks |
| Accusation | One arrest, needing 3 net evidence on one suspect | `CaseFile` |
| Endings | Four: arrest, confession, shoot him, wrong arrest | `DLGameMode` |
| Heat and police | Shots raise heat; Wanted at 50; cops take cover and flank | `Cop`, `CopController` |
| City | Streets, traffic, walkers with destinations, cabs, map with routes | `DLTraffic`, `DLWalker`, `DLMap` |
| Car | Jolt physics car, getting in and out by the door | `DLCar`, `DLJolt` |
| Characters | Mannequin bodies, heads, foot IK, coat cloth | `DLMannequin`, `DLAnimInstance` |
| Music | Stems crossfaded by heat, chapter and broadcasts | `DLAudio` |
| Save | Back to the last thing you found | `DLGameMode` |
| Tests | Unreal automation tests, `DeadLedger.*` | `Private/Tests` |

New and possibly not yet committed (check `git status`): tailing Ashby in chapter 2 (`DLTail`) and Locke's own
rooms near Precinct 9 (`DLInterior`).

## 4. Rules that are never broken

**Content**
- Everything is fictional: names, places, dates, victims. Blend real cases into one invented antagonist.
- No real victim names or photos. Never show a named, acquitted or not-yet-convicted real person as a killer.
- The investigator, a survivor or the signal is at the centre, not the killer.
- Violence stays off screen.
- Any level that names a real case is checked before release.

**Work**
- Do not delete or overwrite project files without asking. Do not replace a working system without evidence.
- Do not build a second version of something that exists (see section 3).
- Ask before: downloading anything, accepting terms, signing in, deleting anything not made in this session.
  The developer does GitHub sign-in; never handle tokens or passwords.
- Epic content and anything unlicensed stays out of the repo (`.gitignore`). Keep `.cache/` uncommitted.
- Commit messages end with the co-author line the agent is told to use. Commit and push only when asked.
- Say plainly what was tested and what was not.

**Style**
- Plain language in docs, UI text and replies. Short sentences.
- Smallest change that works; reuse what is there. No speculative systems.

## 5. Build, test, run

```powershell
$d = 'C:/Users/thanv/Desktop/Awesome-GameDev-Skills/DeadLedger'
& "C:/Users/thanv/Desktop/UE_5.8/Engine/Build/BatchFiles/Build.bat" DeadLedgerEditor Win64 Development "-Project=$d/DeadLedger.uproject" -WaitMutex -MaxParallelActions=4
& "C:/Users/thanv/Desktop/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$d/DeadLedger.uproject" "-ExecCmds=Automation RunTests DeadLedger; Quit" -unattended -nullrhi
```

Test results are in `Saved/Logs/DeadLedger.log` (search for `Test Completed` and `Error: Expected`).

When a piece of work is done: build, run the tests, package, copy the build to `DeadLedger\Game`, and open the game
so the developer can play it. Test the packaged game, not only the editor.

New logic gets an automation test (`IMPLEMENT_SIMPLE_AUTOMATION_TEST`, name `DeadLedger.<Area>`). A bare test world
does not run BeginPlay: call `DispatchBeginPlay` or set things up by hand.

## 6. Design pillars

1. **Listening over shooting.** Every shot has a cost (heat, witnesses, the police).
2. **The player is the detective.** No glowing clues, no arrows to the answer. Light, composition, sound and
   people's behaviour point the way; the player reads it.
3. **The official story is wrong.** Evidence can mislead (Dr. Pell). Conclusions must be earned.
4. **One night, one city.** Saltreach must feel alive: people going somewhere, traffic, weather, the radio.
5. **Choices are remembered.** What Locke says and does comes back.

Leave out mechanics that don't serve these.

## 7. Mechanism checklist

Use this to find gaps. It is a menu, not a list to build. Status: **have**, **partial**, **missing**, **check**
(not sure: look at the code).

| Area | Mechanism | Status |
|---|---|---|
| Investigation | Searching scenes and rooms | have |
| | Evidence journal (satchel) | have |
| | Clue correlation (deductions) | have |
| | Observation mode (lens) | have |
| | Inspecting an object up close (turn it, read it) | check |
| Deduction | Deduction board you can arrange | partial (the case board in Locke's rooms is text only) |
| | Contradiction between statements | missing |
| | Suspect elimination | partial (Pell is cleared by story, not by the player) |
| | Confidence or uncertainty in a theory | missing |
| Crime scene | Reconstructing what happened, step by step | missing |
| | Timeline of the night | missing |
| | Footprints, prints, ballistics | missing (ballistics: one casing clue exists) |
| | Photographing evidence | missing |
| Interrogation | Press / sympathise / show evidence | have |
| | Witness reliability (people who are wrong, not lying) | missing |
| | NPC memory of choices | have (Inez) |
| Stealth | Tailing a suspect unseen | have (new: chapter 2) |
| | Eavesdropping on a conversation | missing |
| | Restricted areas (getting in where you shouldn't) | missing |
| NPC | Walkers with destinations, reactions to shots and to Locke | have |
| | Story characters with routines (not standing at a post) | missing |
| | Being recognised by cops (chapter 5 on) | have |
| Narrative | Seven chapters, four endings | have |
| | Optional side cases | missing |
| | Hints when stuck | check |
| | Case review at the end | missing |
| Puzzles | Ciphers | have |
| | Audio clues (Night Caller tapes) | have |
| | Locks, keys, safes | missing |
| Presentation | Dynamic music | have |
| | Rain and weather | missing (README lists it as placeholder work) |
| | Subtitles and dialogue settings | check |
| | Facial expression in talks | partial |
| Quality | Save and continue | have |
| | Settings (graphics, look, field of view) | have |
| | Difficulty options | check |
| | Automation tests | have |

## 8. Priorities

**P0: polish what exists.** Chapter 1 (Pier 9) must be a complete, good demo: it is the vertical slice and the
Steam demo. Fix anything broken, confusing or ugly in chapters 1 and 2 before adding systems.

**P1: deepen the detective work** with the highest value per effort, for example:
- a deduction board you arrange yourself (pin clues, draw links) in place of the text case board;
- statements that contradict each other, caught by showing the right evidence;
- a short reconstruction of the Pier 9 killing, put in order by the player, before the chapter closes;
- eavesdropping, built on the tailing code.

**P2:** witness reliability, routines for story characters, side cases, locks and safes, photographs.

**P3 (probably never):** disguise, procedural clues, a bigger city.

Do not start P2 while P0 has open problems.

## 9. Hardware and performance

The city already exists and is the game's identity, so keep it; but on an RTX 2050 with 12 GB RAM:
- Profile the **packaged** build (`stat unit`, `stat scenerendering`, Unreal Insights) before and after any
  change that adds actors, lights, cloth, Niagara or texture memory.
- Walkers, traffic and cops spawn near the camera and recycle: keep it that way.
- Keep textures at 2K or below unless something is seen up close. Watch shadow-casting lights indoors.
- Say what was measured and on what. Don't assume a feature is affordable.

## 10. Art and audio

- **Look:** 1940s noir. Wet streets, sodium and neon light, deep shadows, dull coats and hats. Nothing modern on
  screen (Eddie's hoodie is a known problem). Clues are found by light and composition, not glow.
- **Characters:** MetaHuman faces are planned (`Tools/make_metahumans.py`, needs the developer's Epic sign-in).
  Period clothes are still mannequin-made.
- **Assets:** prefer free assets whose licence allows commercial use. Record every asset (name, source, licence,
  date) in an asset register before it is used. Never commit Epic-only content.
- **Music (ACE-Step 1.5):** original pieces only, never imitating a known soundtrack. Wanted: investigation
  theme, interrogation, discovery stinger, revelation, chase, case closed, rain ambience bed. For each: mood,
  instruments, length, BPM, whether it loops, how it crossfades in `DLAudio`, export as 48 kHz WAV. Check the
  ACE-Step licence for commercial use before release.
- **Sound effects:** footsteps on wet stone and wood, doors, paper, the radio, the typewriter, rain and distant
  traffic, a camera shutter if photographs are added.

## 11. Skills

Use only the skills that fit an Unreal 5.8 C++ project. Read a skill before using it; a general one may not suit
Unreal.

| Fits | Use for |
|---|---|
| `unreal-cpp-gameplay` | Any C++ gameplay code, UHT and build errors |
| `unreal-packaging` | Packaging the game |
| `unreal-enhanced-input`, `unreal-niagara`, `unreal-behavior-trees` | Input, rain and effects, behaviour trees if ever needed |
| `game-ai`, `ai-behavior-trees-utility-ai` | NPC and cop behaviour |
| `dialogue-systems` | Talks, choices, contradictions |
| `level-design` | Chapter layouts, pacing, gating |
| `game-feel`, `camera-systems` | Feedback, the camera |
| `game-ui-ux` | HUD, satchel, map, menus |
| `audio-design` | Mix, music transitions |
| `save-systems` | Save and continue |
| `performance-optimization` | Frame rate, hitches |
| `game-docs` | Keeping the docs true to the code |
| `steam-publish` | When the demo goes on Steam |

Not for this game: the Godot, Unity, Phaser, PixiJS and three.js skills, and genre skills (card game, roguelike,
platformer, tower defense, and similar).

## 12. Documents

Keep the documents the project already has, and keep them true to the code:
- `README.md`: what is built, how to run it, design page, code map.
- `GAME_ANALYSIS.md`: the roadmap, with Done marks.
- `STORY.md`, `SCRIPT.md`, `OPENING.md`: story.

Add only when needed: `CHANGELOG.md` (from the first public demo on), `ASSET_LICENSES.md` (before the first
bought or downloaded asset ships). Don't split the README into ten files.

## 13. Commercial view

When asked, assess honestly: audience (noir and detective players; comparable games such as L.A. Noire and
Frogwares' Sherlock Holmes titles), what sets Dead Ledger apart (one night, a radio voice from the dead, a city
that turns on you), the Steam page and demo, the trailer, wishlists, price range. Never promise sales.

## 14. First response

Do not change the project yet. Read section 2's files, then reply with:

1. **Audit:** what works, what is broken or unfinished, what is uncommitted, technical risks. Check, don't guess.
2. **Gaps:** using section 7, the five highest-value improvements for a solo developer, each as:

   | Feature | Purpose | Player value | How it works | Depends on | Complexity | Risk | How it's tested |
   |---|---|---|---|---|---|---|---|

3. **Plan:** the order to do them in, and what "done" means for each.

Then wait for the developer's approval before making substantial changes. Small, safe fixes found during the
audit can be listed and done on approval in one go.

The aim is not the biggest detective game. It is the most engaging, polished one this developer can finish.
