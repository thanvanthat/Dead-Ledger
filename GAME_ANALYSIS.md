# Dead Ledger: full analysis and what's left to do

Written 4 December 2026, after a pass over the code, the levels, the characters, the story and the audio.

## Be realistic about the bar

Red Dead Redemption 2 was made by well over a thousand people over about eight years. One developer can't match its
scale, and trying to will stop the game shipping. What one developer *can* match is the feeling of quality: a
smaller game where everything on screen holds up. So the goal here is a **tight 4 to 6 hour noir mystery where
nothing breaks the spell**: no cars through lampposts, no clothes that look like plastic, no clue that gives the
killer away by accident. Every task below serves that goal.

## Where it stands

Works and is solid:
- Seven chapters, fully playable start to finish, with four endings.
- The case rules (evidence, one arrest, heat, ciphers, tapes) are unit-tested.
- Ten-district city, 770 lamps, interiors behind doors, night lighting.
- Traffic, police on beats who hunt you when you're Wanted, a car you can drive, cabs.
- Faces that blink, look and talk; a score that rises with danger.
- 8 automated tests, all passing.

## Fixed in this pass

**Logic and physics**
- **Traffic turns** follow a circle a real car can steer (rear axle on the arc, at most 27Â° of lock), slow to a speed
  the tyres can hold, and line up before a tight turn so the car never crosses the kerb. Test: `DeadLedger.Traffic`.
- **The harbour gate** no longer stands across the westbound lane of Harbour Road; its arm is raised.
- **Your own car** now drives on a real steering model:
  - It turns about its rear axle, never tighter than full lock allows, and runs wide when the tyres can't hold the turn.
  - The steering wheel takes time to turn (no instant lock).
  - It pulls like a 1930s six (strong off the line, fading near top speed) and brakes on drums (about 0.75 g)
    instead of the old 0.9 g launch and 2.2 g stop.
  - A glancing hit scrapes along a wall and keeps some speed; only a head-on hit stops it.
  - Test: `DeadLedger.Car`.

**Clothes**
- **Fabric, not plastic.** Coats and clothes use the Cloth lighting model (the soft sheen wool has at the edges), a
  twill weave and soft hanging wrinkles (`Tools/People/make_fabric.py`, `fabric.py`).
- **Fit.** Coats hang from the chest and shoulder blades instead of following the mannequin's muscles (no more abs
  through the coat). Sleeves have room up the arm. The skirt starts under the belt so its seam never shows. The pocket
  flaps that floated off the coat are gone.
- Found on the way: the colour grain on hair, hats and leather never followed the body, because of a wrong input
  name in `import_people.py`. Fixed for the next full rebuild.

## What's left, in priority order

Legend: **[code]** I can do it in the project. **[asset]** needs art, sound or a download you choose and accept.
**[you]** needs your decision or your hands.

### 1. Logic and physics (finish first: these break the spell)

| # | Task | Done means |
|---|---|---|
| 1.1 | **Done.** **[code]** Traffic reacts to your car: brakes, swerves within its lane, honks; you can't drive through it | Drive at a car: it stops or you hit its body, never pass through |
| 1.2 | **Done.** **[code]** Pedestrians cross at corners and step back from a car | No one stands in the road; nobody is driven through |
| 1.3 | **Done.** **[code]** Car damage you can see and hear: crunch sound, camera shake, dents in lamps only | Hitting a wall feels like a hit |
| 1.3b | **Done.** **[code]** Real physics from Jolt: the car is a sprung four-wheel vehicle, bins and barrels can be knocked about, a downed cop falls as a ragdoll | Drive into barrels: they scatter; shoot a cop: he falls the way he was hit |
| 1.4 | **Done.** **[code]** Foot IK: feet plant on kerbs and stairs instead of floating (two-bone IK per leg, pelvis drops to the lower foot, feet tilt to the slope) | No floating feet on the 12 cm kerb |
| 1.5 | **Done.** **[code]** Getting in and out of the car: walk to the door, door opens, sit (the other door if the near side is blocked; over the roof only if both are) | You see Locke get in |
| 1.6 | **Done.** **[code]** Coat tails that swing: Chaos Cloth on the coat skirts (Locke, suspects and cops; walkers keep it off) | Coats move when Locke turns and runs |
| 1.7 | **Done.** **[code]** Cop AI with cover and flanking: one cop pins you, the rest take cover out to the sides, step out to shoot and back in. Kept as four states in C++ rather than a StateTree asset: same behaviour, no editor-only asset to keep in step | Cops don't run straight at you in the open |
| 1.8 | **Done.** **[code]** Walkers with somewhere to go: a destination by the shortest way round the pavements, window-shopping, waiting on corners, pairs talking, running and crouching at gunfire or a pointed gun, a stagger when barged | Watch a walker for 30 s: he goes one way, not back and forth (turn-backs 63 → 19 per 30 s across 14 walkers) |
| 1.9 | **Done.** **[code]** Tailing (the signature mechanic): follow Ashby across the city in chapter 2 without being seen; a wary bar, look-backs, crowds and windscreens as cover | Followed 22 m back, he never notices; 5 m back in the open, he spots you and walks off |
| 1.10 | **Done.** **[code]** Locke's rooms near Precinct 9: bed (heal and save), case board (evidence per suspect), desk drawer (rounds once a chapter) | The map shows a gold house; the door says "Go into your rooms" |
| 1.11 | **Done.** **[code]** Find clues by looking: no clue marks on the map; the lens rings only what's in sight within 20 m and names no evidence; clues no longer spin and glow less | Chapter 1 played cold: a clue is found by looking, not by a marker |

### 2. Characters and clothing

| # | Task | Done means |
|---|---|---|
| 2.1 | **[asset][you]** Real faces: MetaHuman Creator (5.3 GB download, Epic sign-in). `Tools/make_metahumans.py` is ready | Every speaking character is a MetaHuman |
| 2.2 | **[asset][you]** Period clothes: 1930s suits, overcoats, hats, uniforms, from Fab or made in Marvelous Designer / Blender | No mannequin-made outfits left on speaking characters |
| 2.3 | **Done.** **[code]** Eddie: Kellan's face on the period work jacket instead of Kellan's hoodie, cargo trousers and running shoes | Nothing modern on screen |
| 2.4 | **[code]** Hands: the gloves are the mannequin's hands. Bare hands with skin for those who don't wear gloves | Not every character in black gloves |
| 2.5 | **[asset]** Motion capture for interrogations: lean in, slam the table, light a cigarette | Talks aren't two people standing still |

### 3. The world, toward "every corner holds up"

| # | Task | Done means |
|---|---|---|
| 3.1 | **[code]** Rain: Niagara rain, splashes, wet streaks on windows, drips from awnings | It's raining in Saltreach |
| 3.2 | **[asset]** Kit pieces for buildings (Fab / Quixel Megascans, free with Unreal) to replace the code-built facades | Brick has depth, windows have frames and glass |
| 3.3 | **[code]** Life on the streets: newspaper vendor, drunks, a dog, steam from grates, flickering neon | Every street has something moving |
| 3.4 | **[code]** Interiors with story: each searchable room tells you who lived there | Rooms aren't empty boxes |
| 3.5 | **[code]** Time passing: the night runs from 2:13 AM to first light across the chapters, the sky with it | The sky at chapter 7 is dawn |

### 4. Story and script: DONE

All five proposals below are in `SCRIPT.md`, `DLStory.cpp` and the game, with tests (Story, Accuse, Heat).
The text below is kept as the reasoning behind them.

The script is strong: the dialogue is sharp, every clue is fair, and the twist (the narrator is the killer) earns
itself. What keeps it from top-tier:

1. **Chapter 1 gives Ashby away.** He's "always already here", Marla describes a "grey coat, lovely manners", and the
   gate log reads "Dr., for the deceased, 1:35", all in the first ten minutes. Mystery players will name him at once.
   **Proposal:** add a second doctor, the coroner **Dr. Pell**, who signs most death papers and has his own motive.
   The gate log then says only "Dr." Marla's gentleman wears a grey coat, and so does Pell. Ashby's give-aways move to
   chapters 4 and 5.
2. **Talks are read in order, with no choices.** **Proposal:** in each talk, choose to *press*, *sympathise* or
   *show evidence*. The right approach gets a confession or a slip; the wrong one shuts the witness up for the
   chapter. That gives each conversation stakes.
3. **Locke's guilt is told, not shown.** **Proposal:** a short scene in chapter 3 where Inez confronts Locke about
   arresting her brother, and the player picks how he answers. That answer comes back in the ending.
4. **No midpoint turn.** **Proposal:** at the end of chapter 4, Cole tells the press Locke is the Auditor. From then
   on the police treat you as a suspect, not just in chapter 6.
5. **One more ending.** **Proposal:** Locke can confess his own part in the Reyes case at the end, instead of
   arresting anyone. Tomas walks free and Locke goes to prison: a bitter but honest ending.

### 5. Audio and music

| # | Task | Done means |
|---|---|---|
| 5.1 | **[asset][you]** Real instruments for the score: re-record the cues with free orchestral libraries (see below) | Strings and brass sound real |
| 5.2 | **[code]** Music that follows the scene: a quiet piano for searching, low strings in talks, percussion in chases, and a sting when you find a clue | The music changes with what you do |
| 5.3 | **[asset][you]** Voice actors in place of the computer voices | Real voices |
| 5.4 | **[code]** Mix to the game loudness standard (about -24 LUFS), music dips under speech | No line is lost under the music |
| 5.5 | **[asset]** Period radio and jazz playing from bars and windows | You hear the Velvet Room before you see it |

### 6. Before release

| # | Task |
|---|---|
| 6.1 | **[code]** Rebind menu (move input to Input Action assets) |
| 6.2 | **[code]** Save at any time, not just at clues |
| 6.3 | **[you]** Playtest with five people who haven't seen it; note where they get stuck |
| 6.4 | **[you]** Performance check on a mid-range PC: 60 fps at 1080p |
| 6.5 | **[you]** Legal read of the story notes (the content rules in STORY.md say so) |
| 6.6 | **[you]** Store page, capsule art, trailer (done), press kit |

## Free sources for making the music

Check the licence of every file you use. Keep the licence text with it in `SourceArt/`, the way the car model's is.

**Free instruments (to compose your own score; best option, no licence trouble)**
- **Spitfire LABS**: free strings, piano, brass textures. Needs a free Spitfire account.
- **BBC Symphony Orchestra Discover** (Spitfire Audio): a free full orchestra. Free after sign-up.
- **VSCO 2 Community Edition** (Versilian Studios): orchestral samples, CC0 (public domain).
- **Sonatina Symphonic Orchestra**: free orchestral samples.
- **MuseScore 4 with Muse Sounds**: free notation with realistic orchestral playback; good for writing the cues.
- **Surge XT** and **Vital**: free synths, for drones and the low "braam".

**Free programs to put it together**
- **Cakewalk by BandLab** (Windows) or **LMMS**: free music production software.
- **Audacity**: editing and loudness.

**Free music libraries (finished tracks; credit the composer where the licence asks)**
- **incompetech.com** (Kevin MacLeod): many noir and jazz tracks, CC BY 4.0. Credit required.
- **FreePD.com**: public domain (CC0) music.
- **Free Music Archive**: the licence differs per track; use only CC0 or CC BY for a commercial game.
- **Pixabay Music**: free under the Pixabay licence; read its terms for games.
- **Musopen**: public-domain classical recordings.
- **OpenGameArt.org**: game music; the licence differs per track.

**Sound effects**
- **freesound.org**: use CC0 or CC BY sounds (credit those).
- **Sonniss GDC Game Audio Bundles**: free, royalty-free, for commercial games.
- Avoid the **BBC Sound Effects** archive for a game you sell: its licence is for personal and educational use.

## What I suggest next

1. ACE-Step for more cues: the title and opening are done; explore, tension and chase could follow as stems.
2. Rain (3.1) and the scene-driven music (5.2): the two biggest jumps in atmosphere you'll get from code alone.
