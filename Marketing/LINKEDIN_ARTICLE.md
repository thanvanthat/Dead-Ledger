# LinkedIn article

**Title:** Building Dead Ledger: a noir detective game in Unreal Engine 5

**Cover:** `Cover.jpg` (the trailer's title frame, 1280×720).
**Images in the body:** `Still_MainStreet.jpg` under "Building the city", `Still_OldTown.jpg` under "The details I
cared about". To paste with formatting, open `LINKEDIN_ARTICLE.html` in a browser, select all and copy.

---

*Saltreach, 2:13 AM. Five dead in five weeks, and a card beside each, ruled twice in red. Seven debts. One arrest.
Somebody is keeping the book.*

I've been building **Dead Ledger**, a third-person noir crime thriller in Unreal Engine 5.
You play Rowan Locke, a detective in the fictional port city of Saltreach. A killer the papers call the Auditor is
closing accounts on everyone who profited from an old, false confession, and leaves a ciphered card at every
scene. You have one night and one arrest. Arrest the wrong person and the case is lost.

Here's the trailer, and a look at how it was made.

## What the game is

Dead Ledger is about **listening, not shooting**. Each of its seven chapters has the same loop:

- **Search the scene.** Glass, a casing, a pawn ticket, a rent book.
- **Talk to people.** Every face blinks, looks around and reacts as they speak.
- **Work it out in the satchel.** Turn the cipher wheel to read the killer's cards, and hold one clue up against
  another to make a deduction.
- **Follow the lead across the city** on foot, by cab or in your own 1930s sedan, then record a mystery caller on
  the police radio before the signal drops.
- **Make your one arrest**, once you have three pieces of evidence against one suspect.

Fire your gun and the heat rises. Past a point the crooked cops start hunting you.

## Building the city

Saltreach covers about half a square kilometre in ten districts: the harbour, Main Street's neon, Old Town,
Gaslight Row, a cathedral hill, an ironworks and a lighthouse on its own island. Placing it by hand would have taken
months, so I wrote a set of Python tools that lay out the street grid, generate the buildings and dress every
block: 104 blocks, more than 13,000 placed pieces, 770 street lamps, and the shops, fire escapes, hydrants and
parked cars in between.

That raised the next problem, performance. Hundreds of lamps can't all be real lights, so a dozen real lights
follow the camera to the nearest lamps. Repeated meshes are drawn as instances, and the game ships with its shader
cache so it doesn't stutter on first start.

## The details I cared about

- **Traffic that behaves.** The streets are narrow and lined with parked cars. The traffic drives on the right and
  takes corners the way a real car does: the rear axle follows a circle the steering can actually reach, the car
  slows to a speed its tyres can hold, and it lines up before a tight turn so no part of it crosses the kerb. It
  pulls out round a parked car only when the oncoming lane is clear, and otherwise waits tucked in to the kerb so
  the other car can get by.
- **A car that feels heavy.** The wheels roll and steer, the body squats when it pulls away and dives under
  braking, and the engine is a straight six synthesised in code that climbs through three gears.
- **An original score, composed in code.** D minor at 90 BPM, with a three-note piano motif, ticking strings and
  brass braams. Three synced layers (explore, tension, chase) fade in and out with the danger.
- **Fair-play mystery design.** Every clue you need is in the game, and the killer can be worked out before the
  reveal.

## How I worked, and where AI helped

I designed the game, wrote the story, built the world and made the calls on how it should look, sound and play.
For the programming I used **Claude** (Anthropic's AI assistant) as a coding partner. It helped me write and
review the C++ gameplay code and the Python tools, and it was most useful when I was hunting bugs. A few that
taught me something:

- **The invisible car.** My car rendered in the editor but vanished in the packaged build. Assets loaded only from
  code aren't packaged unless you tell Unreal to cook them. That's a one-line config fix once you know it, and it
  taught me to always test the shipped build, not just the editor.
- **Traffic stuck at every crossing.** The cars weren't broken; the police were standing in the middle of the
  intersections. Their patrol posts sat on the street centrelines, so I moved them onto the pavement corners.
- **Cars that clipped the lampposts.** Watching my own trailer frame by frame, I saw cars swing through a
  lamppost on a tight corner. The turns were drawn as curves no real car could steer. I rebuilt them around the
  rear axle and a real steering limit, and added an automated test that traces the whole outline of the car through
  every kind of turn and fails if any part leaves the road.
- **Cabs that came out brown.** The repaint shader only caught part of the model's dark blue paint. I measured the
  texture's real colours and changed the mask to judge how blue a pixel is for its brightness rather than by a fixed
  gap, which fixed every car's colour at once.

The lesson I keep relearning: **measure before you fix.** Logging what a stuck car was actually waiting for found
the real cause in minutes, where guessing would have taken hours.

## Writing a crime story responsibly

Dead Ledger takes inspiration from noir fiction, not from real cases. Every character, place and crime is invented.
The violence happens off-screen, and the story is told from the investigator's side, never the killer's.

## What's next

More of the city to explore, richer interviews, and a full playtest of all seven chapters. If you work in games,
narrative design or Unreal, I'd love your feedback. And if you like noir, follow along.

*Car model: "1930s vintage car" by NimZeWarhog (Fab), CC BY. Animations: Universal Animation Library by Quaternius,
CC0.*

#GameDev #UnrealEngine #UE5 #IndieGame #GameDesign #NarrativeDesign #Noir #DetectiveGame #MadeWithUnreal

---

## Short post to go with the video

> Saltreach, 2:13 AM. Five dead in five weeks. Seven debts. One arrest.
>
> Here's the first trailer for **Dead Ledger**, the noir detective game I've been building in Unreal Engine 5. A
> half-square-kilometre city at night, ciphers to break, witnesses to question, and one chance to arrest the right
> person.
>
> I designed and built it, with Claude as my coding partner for the C++ and for tracking down bugs. The full write-up
> is in the article below. Feedback very welcome.
>
> #GameDev #UnrealEngine #IndieGame #Noir
