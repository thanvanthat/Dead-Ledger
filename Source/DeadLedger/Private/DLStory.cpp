#include "DLStory.h"
#include "CityLayout.inl"

#define T(x) TEXT(x)

namespace DLStory
{

// ---------------------------------------------------------------- chapters

const TArray<FDLChapter>& Chapters()
{
	static const TArray<FDLChapter> All = {
		{ T("CHAPTER 1  -  THE FIFTH ENTRY"), T("Victor Hale is dead in the Pier 9 warehouse. Search it, question the people waiting outside, and read the card the killer left."),
			T("Pier 9 Warehouse"), { 2000, -1600 }, { "glass", "shell_casing", "card_1", "cipher_1" },
			{ 1300, -2300, 1100 }, { 1650, -1950, 650 }, { 2000, -1600, 0 }, T("Pier 9.  2:13 AM."),
			{ T("Five dead in five weeks. I have written up every one of them."), T("Locke says the dead are the only honest witnesses. They never change their story.") } },
		{ T("CHAPTER 2  -  RENT DUE"), T("The cipher names Crane House, Old Town. Find out what the first victim collected, and who came to collect from him."),
			T("Crane House"), { 10000, 8500 }, { "rent_book", "bag_note", "talk_inez" },
			{ 10000, 4300, 1500 }, { 10000, 5100, 900 }, { 10000, 8000, 300 }, T("Old Town.  2:51 AM."),
			{ T("Silas Crane was the first account to be closed. Nobody in Old Town wept."), T("Locke knocked on every door anyway. It is a habit I have never managed to cure.") } },
		{ T("CHAPTER 3  -  THE NIGHT CALLER"), T("A dead man is talking on 91.4 MHz. Record his tape at a radio receiver, hear out Inez Reyes, then see what the pawnbroker wrote down."),
			T("Finch & Co. Pawn"), { -10000, 8500 }, { "tape_1", "pawn_ticket", "talk_inez_3" },
			{ -10000, 4200, 1300 }, { -10000, 5000, 800 }, { -10000, 8000, 300 }, T("Gaslight Row.  3:24 AM."),
			{ T("Then the radio spoke, and it spoke in Victor Hale's voice."), T("I confess I had not planned for that.") } },
		{ T("CHAPTER 4  -  CLOSED FILE"), T("The Sleeper case was closed on one confession. Search the Courthouse steps, then the Infirmary, for who wrote it and who signed for the bodies."),
			T("Saltreach Courthouse"), { 3500, 24400 }, { "closed_file", "death_reports", "night_rota" },
			{ 3500, 22200, 1700 }, { 3500, 22900, 900 }, { 3500, 26500, 900 }, T("Downtown.  3:58 AM."),
			{ T("A judge, a clerk, a lieutenant. Each of them signed one page, and a man went to prison."), T("Signatures, Locke says, are just fingerprints people are proud of.") } },
		{ T("CHAPTER 5  -  TITHE"), T("The third victim preached at St. Brannoc's on Cathedral Hill. Find the killer's second card and break it. Every cop has your face now: don't let one look at you for long."),
			T("St. Brannoc's"), { 28000, 37000 }, { "hymn_card", "cipher_2" },
			{ 28000, 33800, 2300 }, { 28000, 35000, 1400 }, { 28000, 39000, 900 }, T("Cathedral Hill.  4:31 AM."),
			{ T("By half past four the Courier had a new front page. Ray Cole had given them the Auditor, and the Auditor was Locke."), T("Reverend Moor took a collection for the widows of the docks. The widows never saw it.") } },
		{ T("CHAPTER 6  -  BADGE 4471"), T("Lt. Cole is the sixth entry, and he has told every patrol you did it. Reach the Ironworks alive and hear him out."),
			T("Vance Ironworks"), { -28000, 32500 }, { "talk_cole_works", "cole_tape", "cipher_3" },
			{ -28000, 28200, 2200 }, { -28000, 29000, 1300 }, { -28000, 32500, 700 }, T("The Ironworks.  5:07 AM."),
			{ T("Ray Cole has lied in this city for twenty years. I wondered if tonight he might stop."), T("It would be such a pity, so close to the end.") } },
		{ T("CHAPTER 7  -  THE LAST ENTRY"), T("The seventh name is yours. Cross the causeway to Lighthouse Point. You have one arrest. Do not pay the debt."),
			T("Lighthouse Point"), { 24000, -17000 }, {},
			{ 26800, -13200, 1600 }, { 25600, -14600, 1100 }, { 24000, -18400, 1300 }, T("Lighthouse Point.  5:40 AM."),
			{ T("I arrived first. I always do."), T("Come and read me the last page, Locke.") } },
	};
	return All;
}

// ---------------------------------------------------------------- cast

const TArray<FDLCast>& Cast()
{
	static const TArray<FDLCast> All = {
		{ "ashby", T("Dr. Julian Ashby"), { 0.20f, 0.19f, 0.17f }, false,
			{ { 1, { 1712, -1938 }, 45 }, { 2, { 8600, 5800 }, -90 }, { 3, { -8500, 5800 }, -90 }, { 4, { 10200, 23800 }, -90 }, { 5, { 28000, 35850 }, -90 }, { 6, { 0, 0 }, 999 }, { 7, { 24000, -17400 }, 90 } } },
		{ "marla", T("Marla Voss"), { 0.6f, 0.05f, 0.1f }, true, { { 1, { 2000, 300 }, 270 } } },
		{ "cole", T("Lt. Ray Cole"), { 0.1f, 0.15f, 0.5f }, false, { { 1, { -2000, -300 }, 90 }, { 6, { -27830, 32984 }, -90 }, { 7, { 0, 0 }, 999 } } },
		{ "eddie", T("Eddie Rusk"), { 0.35f, 0.25f, 0.1f }, false, { { 1, { 5200, -2100 }, 180 } } },
		{ "inez", T("Inez Reyes"), { 0.10f, 0.22f, 0.20f }, true, { { 1, { 0, 0 }, 999 }, { 2, { 10000, 8300 }, -90 }, { 3, { -10000, 8300 }, -90 }, { 4, { 10000, 8300 }, -90 } } },
		// The coroner: signs most of the city's death papers, and wears a grey coat too.
		{ "pell", T("Dr. Edwin Pell"), { 0.30f, 0.30f, 0.31f }, false, { { 1, { -4250, -3150 }, 90 }, { 2, { 0, 0 }, 999 }, { 4, { 9500, 26000 }, -90 }, { 5, { 0, 0 }, 999 } } },
	};
	return All;
}

// ---------------------------------------------------------------- conversations

const TArray<FDLTalk>& Talks()
{
	static const TArray<FDLTalk> All = {
		// Dr. Ashby: the friend who writes the stories
		{ "talk_ashby_1", "ashby", 1, {
			{ T("ashby"), T("There you are. I'd only just put the kettle on when dispatch rang. You look dreadful.") },
			{ T("locke"), T("You got here before the coroner, Doctor.") },
			{ T("ashby"), T("Pell? Pell is never early. He likes his bodies cold and his papers warm. Hale's been dead under an hour. No struggle. He let them in, poor fellow.") },
			{ T("locke"), T("Two glasses. One with lipstick. Somebody wants me to look at the Velvet Room.") },
			{ T("ashby"), T("And are you going to?") },
			{ T("locke"), T("I'm going to look at the card. He ruled it twice, in red. What does a bookkeeper mean by that?") },
			{ T("ashby"), T("That the sum is finished. Try the letters, Locke. He numbers his victims. I'd wager he counts with the same number.") } } },
		{ "talk_ashby_2", "ashby", 2, {
			{ T("locke"), T("You beat me here again.") },
			{ T("ashby"), T("I took a cab. You walked, brooding. It makes a better chapter, but it's slower.") },
			{ T("ashby"), T("Crane was found in that courtyard, sitting in his own rent chair. The tenants say he had a visitor with a black bag.") },
			{ T("locke"), T("Half the doctors in Saltreach carry one.") },
			{ T("ashby"), T("All of them do, I should think.") } } },
		{ "talk_ashby_3", "ashby", 3, {
			{ T("ashby"), T("Did you hear it? Hale, on the wireless. A dead man reading out his own accounts.") },
			{ T("locke"), T("Somebody's playing his tapes on a clock. The question is who he trusted with them.") },
			{ T("ashby"), T("And is it all true, what he says? Every name?") },
			{ T("locke"), T("The real ones say line forty-one. The fakes don't know to.") },
			{ T("ashby"), T("Remarkable. I must write that down.") } } },
		{ "talk_ashby_4", "ashby", 4, {
			{ T("locke"), T("Three drownings, three death papers. They came out of this building.") },
			{ T("ashby"), T("Ah. The Sleepers. We had forty beds and two doctors that winter. I signed what I was handed.") },
			{ T("locke"), T("You signed them?") },
			{ T("ashby"), T("Somebody had to. Old friend, you have the look of a man adding a column twice.") },
			{ T("locke"), T("It's how you find the mistake.") } } },
		{ "talk_ashby_5", "ashby", 5, {
			{ T("ashby"), T("Moor was on his knees at the rail when they found him. I thought it rather apt.") },
			{ T("locke"), T("That's not in the report.") },
			{ T("ashby"), T("Isn't it? Then I must have imagined it. The mind supplies these things.") },
			{ T("locke"), T("Yours does. I've never known you to imagine anything, Doctor.") } } },
		{ "talk_ashby_7", "ashby", 7, {
			{ T("ashby"), T("You came alone. Good. I've kept the last page blank for you.") },
			{ T("locke"), T("You were first at every scene because you'd never left.") },
			{ T("ashby"), T("Three men froze to death in the river that winter, and a whole city made money on it. I signed the papers. Forty pounds a name. I have been trying to balance that book ever since.") },
			{ T("locke"), T("You killed five people and called it arithmetic.") },
			{ T("ashby"), T("Six is in the furnace room, unless you were kind to him. And seven is the detective who arrested Tomas Reyes. You knew he was innocent, and you signed.") },
			{ T("locke"), T("I did. I'll answer for it in a room with a judge in it. So will you.") },
			{ T("ashby"), T("There's the gun at your hip. One shot and the column adds up. You become the last debt and I become the total. Or you can put me in irons, and leave it unfinished.") } } },

		// Lt. Cole: the crooked one everyone should suspect
		{ "talk_cole_1", "cole", 1, {
			{ T("cole"), T("Rough night, kid. Start with Marla Voss, Hale owed her money. I'll keep my boys off your back.") },
			{ T("locke"), T("You're being helpful, Lieutenant. It doesn't suit you.") },
			{ T("cole"), T("You lost your badge over the Reyes business. I'm letting you walk around my crime scene. Say thank you.") },
			{ T("locke"), T("Whose badge is 4471?") },
			{ T("cole"), T("Careful where you point that mouth. Accidents happen on the docks.") } } },
		{ "talk_cole_4", "cole", 4, {
			{ T("locke"), T("You typed the confession, Cole. Two spaces after every stop. You type everything that way.") },
			{ T("cole"), T("Reyes signed it.") },
			{ T("locke"), T("After nineteen hours with no lawyer and no sleep.") },
			{ T("cole"), T("The Mayor wanted the Sleeper closed before the ball. So it closed. You want a killer? I was on the desk when Hale died. Forty men saw me. Go and bother somebody else.") },
			{ T("cole"), T("Keep pushing and I'll give the Courier a killer by breakfast. Ex-detective, holds a grudge, first at every scene. You'd make a lovely front page.") } } },
		{ "talk_cole_works", "cole", 6, {
			{ T("cole"), T("Don't shoot. I called off the two outside. I figured if anyone got through it'd be you.") },
			{ T("locke"), T("You told the whole force I was armed and unstable.") },
			{ T("cole"), T("I got a card, Locke. Red lines, like the others. Number six. I panicked. I thought it was you settling up.") },
			{ T("locke"), T("You took the money and you typed the lie.") },
			{ T("cole"), T("Both. I'll say it to anyone. It's on a tape, in the tin by the chimney. But I never killed a soul. I never even knew who signed the death papers. Somebody always had them ready for me.") },
			{ T("locke"), T("Ready before you asked?") },
			{ T("cole"), T("Before I asked. God help us. Who writes a death paper before there's a death?") } } },

		// Marla Voss
		{ "talk_marla_1", "marla", 1, {
			{ T("marla"), T("Victor kept my books. Dead men don't balance ledgers, so you can guess how I feel.") },
			{ T("locke"), T("There's your lipstick on a glass next to his body.") },
			{ T("marla"), T("There's my lipstick on half the glasses in this town. I sell it at the bar. Ask who bought one tonight and didn't wear it.") },
			{ T("locke"), T("Did you see?") },
			{ T("marla"), T("A gentleman. Grey coat, lovely manners. Helped one of my girls with a turned ankle and wouldn't take a drink for it.") } } },
		{ "talk_marla_3", "marla", 3, {
			{ T("marla"), T("So now I'm on the wireless. \"Marla Voss killed me.\" I was on stage from midnight till three, darling. There's a tape out back.") },
			{ T("locke"), T("It didn't say line forty-one.") },
			{ T("marla"), T("I don't know what that means, but I like the way you said it.") } } },

		// Eddie Rusk
		{ "talk_eddie_1", "eddie", 1, {
			{ T("eddie"), T("I unload crates. Lately the radio tells me which ones.") },
			{ T("locke"), T("Whose voice?") },
			{ T("eddie"), T("Don't know. Polite. Said leave the crowbar by the yard, so I left it. I don't ask, I listen.") },
			{ T("locke"), T("Did he ever pay you?") },
			{ T("eddie"), T("He fixed my hand when it went bad. Never charged. You do a man like that a favour.") } } },
		{ "talk_eddie_4", "eddie", 4, {
			{ T("eddie"), T("My mate Tomas never hurt nobody. Nineteen hours they had him. He'd have signed for the moon.") },
			{ T("locke"), T("I know. I was the one who brought him in.") },
			{ T("eddie"), T("Then you'd best be the one who gets him out.") } } },

		// Inez Reyes: the survivor's sister, and the voice behind the radio
		{ "talk_inez", "inez", 2, {
			{ T("inez"), T("You. You're the one who arrested my brother.") },
			{ T("locke"), T("Yes.") },
			{ T("inez"), T("Three years. He writes to me every Sunday and never once says he's innocent. He thinks I'd only worry. Why are you here?") },
			{ T("locke"), T("Because Silas Crane died in this courtyard, and I think whoever did it is fixing the same wrong I made. The worst way there is.") },
			{ T("inez"), T("A man came to see Crane. He stopped for old Mrs. Dell on the stairs, carried her coal up, took her pulse. Then he went in to Crane and came out alone. He tipped his hat to me.") },
			{ T("locke"), T("A kind man.") },
			{ T("inez"), T("The kindest I ever saw. That's what frightens me. Go to the radio boxes tonight. Somebody who loved Victor Hale is keeping a promise.") } } },
		{ "talk_inez_3", "inez", 3, {
			{ T("inez"), T("I heard the wireless. Victor's voice. You came running like a dog to a whistle.") },
			{ T("locke"), T("Inez. You shouldn't be on Gaslight Row at this hour.") },
			{ T("inez"), T("I go where the tapes go. Before you go any further tonight, I want one thing from you.") },
			{ T("inez"), T("When you put my brother in that room for nineteen hours, did you know he hadn't done it?") } } },
		{ "talk_inez_4", "inez", 4, {
			{ T("locke"), T("You worked the harbour relay. It's you. You're the Night Caller.") },
			{ T("inez"), T("Victor found the payments. He came to me to say sorry, and gave me his tapes in case. I only press play.") },
			{ T("locke"), T("Someone's cutting in with fakes.") },
			{ T("inez"), T("Then he's frightened. Good. Finish it, Detective. Don't kill him. Tomas needs somebody alive to tell the truth out loud.") } } },

		// Dr. Pell: the coroner, the doctor everyone suspects first
		{ "talk_pell_1", "pell", 1, {
			{ T("pell"), T("Pell. City coroner. You'll be Locke. Ashby's friend, the one without a badge.") },
			{ T("locke"), T("The gate log has a doctor signing in before Hale was dead.") },
			{ T("pell"), T("Then it has a doctor's handwriting, which is to say nobody can read it. I sign forty bodies a month, Mr. Locke. I'm early to none of them.") },
			{ T("locke"), T("Victor kept a column for the physician. Forty pounds a time.") },
			{ T("pell"), T("Half this city owes a physician forty pounds. Mind your step on the way out.") } } },
		{ "talk_pell_4", "pell", 4, {
			{ T("pell"), T("Back again. You've found the Sleepers, I suppose. Everybody finds the Sleepers in the end.") },
			{ T("locke"), T("Three drownings, signed the day before the bodies came out of the river.") },
			{ T("pell"), T("Not by me. That winter I was in the sanatorium with my chest. Somebody else had my desk, and my stamp.") },
			{ T("locke"), T("Who?") },
			{ T("pell"), T("Whoever the Infirmary sent. Forty beds and two doctors. Work it out.") } } },

		// Lies Locke reads back once he can break them (Lies()). TalkFor never picks these.
		{ "talk_cole_lie", "cole", 1, { { T("locke"), T("You told me you were on the desk, with forty witnesses.") } } },
		{ "talk_ashby_lie", "ashby", 4, { { T("locke"), T("You told me you'd only just put the kettle on when dispatch rang.") } } },
	};
	return All;
}

// After the lines, Locke's choice. Keep each talk's asks together: their order is their number (voice keys).
const TArray<FDLAsk>& Asks()
{
	static const TArray<FDLAsk> All = {
		// Chapter 1
		{ "talk_cole_1", EDLAsk::Press, NAME_None, T("Where were you when Hale died?"), { { T("cole"), T("On the desk, with forty witnesses. Next question costs you the crime scene.") } }, NAME_None, true },
		{ "talk_cole_1", EDLAsk::Sympathise, NAME_None, T("You look like a man who hasn't slept, Ray."), { { T("cole"), T("Nobody sleeps on the ninth. Go on, get.") } }, NAME_None, false },
		{ "talk_cole_1", EDLAsk::Show, "shell_casing", T("A department thirty-eight, unfired, left by the body."), { { T("cole"), T("The armoury drawer's been light for a month. All right. It's my key. But I never went near that warehouse.") } }, "cole_key", false },
		{ "talk_marla_1", EDLAsk::Press, NAME_None, T("Your lipstick, your bar, your bookkeeper. It looks bad, Marla."), { { T("marla"), T("Then arrest me, darling, or buy a drink. I've nothing else for you tonight.") } }, NAME_None, true },
		{ "talk_marla_1", EDLAsk::Sympathise, NAME_None, T("Victor was more than your bookkeeper."), { { T("marla"), T("He was kind to me when nobody was. The gentleman in the grey coat left by the pier gate, not the street. Towards the Infirmary road. I thought he was going home.") } }, "marla_gate", false },
		{ "talk_marla_1", EDLAsk::Show, "glass", T("The lipstick on Victor's glass was painted on."), { { T("marla"), T("Then somebody bought a tube at my bar to paint it with. Ask my barman.") } }, NAME_None, false },
		{ "talk_eddie_1", EDLAsk::Press, NAME_None, T("You left a crowbar where a voice told you to. That makes you part of it, Eddie."), { { T("eddie"), T("I'm not part of nothing. I'm done talking.") } }, NAME_None, true },
		{ "talk_eddie_1", EDLAsk::Sympathise, NAME_None, T("Show me the hand."), { { T("eddie"), T("There. Stitches like a lady's sewing. He did it in the dark by the gate and never even looked. Said he'd done a thousand.") } }, "eddie_stitches", false },
		{ "talk_eddie_1", EDLAsk::Show, "crowbar", T("Your crowbar. The stain on it is paint."), { { T("eddie"), T("Told you. He said leave it, so I left it.") } }, NAME_None, false },
		{ "talk_pell_1", EDLAsk::Press, NAME_None, T("Where were you at half past one?"), { { T("pell"), T("In bed, alone, which is the alibi of every honest man. Good night, Mr. Locke.") } }, NAME_None, true },
		{ "talk_pell_1", EDLAsk::Sympathise, NAME_None, T("Forty bodies a month. Nobody thanks you for any of them."), { { T("pell"), T("The harbour line does, at Christmas. A hamper and an envelope, for keeping the drownings tidy. That isn't murder, Locke. It's manners.") } }, "pell_envelope", false },
		{ "talk_pell_1", EDLAsk::Show, "gate_log", T("Doctor, at one thirty-five. Is that your hand?"), { { T("pell"), T("Mine slopes the other way. Whoever wrote that was taught by nuns. I was taught by drink.") } }, NAME_None, false },
		// Chapter 2
		{ "talk_inez", EDLAsk::Press, NAME_None, T("Where were you when Crane died?"), { { T("inez"), T("At the prison gate, where I am every Sunday at dawn. We're done.") } }, NAME_None, true },
		{ "talk_inez", EDLAsk::Sympathise, NAME_None, T("Tomas writes to you. What does he say?"), { { T("inez"), T("That the only kind face he saw that winter was a man with blankets and a flask. He never got his name.") } }, NAME_None, false },
		{ "talk_inez", EDLAsk::Show, "bag_note", T("A gentleman with a black bag. You saw him."), { { T("inez"), T("Grey coat, black bag, and a doctor's habit of looking at your eyes before your face. He looked at mine. I'd know him again.") } }, "inez_eyes", false },
		// Lies caught (Lies())
		{ "talk_cole_lie", EDLAsk::Catch, "gate_log", T("An unmarked cruiser at Pier 9, twenty to two. Your desk has wheels, Ray."), { { T("cole"), T("All right. I drove down for Victor's envelope. Door shut, lights off. I sat in the car ten minutes and went back. Somebody'd been there before me.") } }, "cole_pier", false },
		{ "talk_ashby_lie", EDLAsk::Catch, "call_book", T("You said dispatch rang you. Dispatch rang nobody until five past two. You signed out at twenty past one."), { { T("ashby"), T("Did I say dispatch? The porter, then. One forgets who rings, at that hour. You are adding the column twice again, old friend.") } }, "ashby_kettle", false },
		// Chapter 3
		{ "talk_marla_3", EDLAsk::Press, NAME_None, T("Somebody wants you hanged for this, Marla. Who?"), { { T("marla"), T("Ray Cole has had it in for me since I stopped paying him. That's all I'll say, and I've said it.") } }, "marla_cole", false },
		{ "talk_marla_3", EDLAsk::Sympathise, NAME_None, T("You must be frightened."), { { T("marla"), T("Of a radio? Darling, I've sung to worse.") } }, NAME_None, false },
		{ "talk_marla_3", EDLAsk::Show, "alibi_tape", T("Your tape clears you. So why fake one?"), { { T("marla"), T("To make you waste your night on me. It's working. Good night.") } }, NAME_None, true },
		{ "talk_inez_3", EDLAsk::Answer, NAME_None, T("I knew. I signed anyway, because Cole said the city needed it closed."), { { T("inez"), T("Then you'll say that. Out loud, to a judge, with Tomas in the room.") } }, NAME_None, false },
		{ "talk_inez_3", EDLAsk::Answer, NAME_None, T("I did what I was told. We all did."), { { T("inez"), T("So did everyone who ever hurt anyone. Go on. Your dead man's waiting.") } }, NAME_None, false },
		{ "talk_inez_3", EDLAsk::Answer, NAME_None, T("He confessed, Inez."), { { T("inez"), T("After nineteen hours without sleep. You know what that's worth. I thought you did.") } }, NAME_None, false },
		// Chapter 4
		{ "talk_ashby_4", EDLAsk::Press, NAME_None, T("You signed three men dead before they drowned."), { { T("ashby"), T("Did I? Then I was tired, or drunk, or both. Arrest me for bad handwriting, Locke. Good night.") } }, NAME_None, true },
		{ "talk_ashby_4", EDLAsk::Sympathise, NAME_None, T("Forty beds and two doctors. That winter must have been hell."), { { T("ashby"), T("It was cold. That's all anybody remembers, the cold. Their lashes were white with frost when they came in. You don't drown with frost on your lashes.") } }, "ashby_frost", false },
		{ "talk_ashby_4", EDLAsk::Show, "death_reports", T("Dated the day before. Explain that."), { { T("ashby"), T("Clerks, dear boy. They date things when they file them. Ask Pell. It was his desk.") } }, NAME_None, false },
		{ "talk_cole_4", EDLAsk::Press, NAME_None, T("You'll hang for that confession, Ray."), { { T("cole"), T("Not before you do. Read tomorrow's paper.") } }, NAME_None, true },
		{ "talk_cole_4", EDLAsk::Sympathise, NAME_None, T("Who made you type it?"), { { T("cole"), T("The Mayor's office rang. Close it before the ball. I closed it.") } }, "cole_mayor", false },
		{ "talk_cole_4", EDLAsk::Show, "closed_file", T("Two spaces after every stop, and somebody else's Latin in the margin."), { { T("cole"), T("Not mine. I can't spell Latin. It went up to the Infirmary to be read over before the judge saw it.") } }, "cole_margin", false },
		{ "talk_eddie_4", EDLAsk::Press, NAME_None, T("You knew the voice on the radio was a doctor."), { { T("eddie"), T("I knew it was kind. That's all I knew.") } }, NAME_None, true },
		{ "talk_eddie_4", EDLAsk::Sympathise, NAME_None, T("Tell me about Tomas."), { { T("eddie"), T("He slept under the crane with the others that winter. The night the three went in the river, a doctor came round with blankets and a flask. Tomas didn't drink. That's why he woke up.") } }, "eddie_flask", false },
		{ "talk_eddie_4", EDLAsk::Show, "closed_file", T("This is the confession they got out of him."), { { T("eddie"), T("Then you know. Get him out.") } }, NAME_None, false },
		{ "talk_inez_4", EDLAsk::Press, NAME_None, T("You're tampering with police business."), { { T("inez"), T("I'm doing police business. Somebody has to.") } }, NAME_None, true },
		{ "talk_inez_4", EDLAsk::Sympathise, NAME_None, T("Victor said sorry. Did you forgive him?"), { { T("inez"), T("I played his tapes. That's the same thing.") } }, NAME_None, false },
		{ "talk_inez_4", EDLAsk::Show, "fake_letter", T("A policeman typed the fake letter. Is a policeman cutting into your relay too?"), { { T("inez"), T("Not on my relay. Somebody's using the Precinct's own transmitter after midnight, with a policeman's key.") } }, "inez_relay", false },
		{ "talk_pell_4", EDLAsk::Press, NAME_None, T("You took the harbour's envelope. Why not theirs too?"), { { T("pell"), T("Because envelopes are for tidy deaths. Get out, Locke.") } }, NAME_None, true },
		{ "talk_pell_4", EDLAsk::Sympathise, NAME_None, T("You knew those reports were wrong."), { { T("pell"), T("Don't pity me. Pity the men in the river.") } }, NAME_None, false },
		{ "talk_pell_4", EDLAsk::Show, "death_reports", T("J. Ashby, M.D. Your desk, his name."), { { T("pell"), T("My desk, my stamp, his pen. He minded the office for me that winter, and he spells his Latin properly. He minds everything, our Julian.") } }, "pell_away", false },
		// Chapter 5
		{ "talk_ashby_5", EDLAsk::Press, NAME_None, T("You weren't imagining it. You were there."), { { T("ashby"), T("I was at my supper, with a book. You'd find the book very dull. Good night, Locke.") } }, NAME_None, true },
		{ "talk_ashby_5", EDLAsk::Sympathise, NAME_None, T("You knew Moor, didn't you?"), { { T("ashby"), T("He heard my confession once. I told him about a winter and three men in the river, and he told me God would balance it.") } }, "ashby_moor", false },
		{ "talk_ashby_5", EDLAsk::Show, "hymn_card", T("Forty-one, and a correction in Latin. You never could leave a mistake alone."), { { T("ashby"), T("Nobody who's been to school can. Half the Infirmary would have fixed it.") } }, NAME_None, false },
		// Chapter 6
		{ "talk_cole_works", EDLAsk::Press, NAME_None, T("Give me one reason not to bring you in."), { { T("cole"), T("Because I'm the only one who'll say it in court. Bring me in and I'll say nothing.") } }, NAME_None, true },
		{ "talk_cole_works", EDLAsk::Sympathise, NAME_None, T("You're scared, Ray."), { { T("cole"), T("Course I'm scared. Those death papers had a stamp on them, kid. The Infirmary's stamp. I just never looked at the name.") } }, "cole_stamp", false },
		{ "talk_cole_works", EDLAsk::Show, "ledger_page", T("Line forty-one. Badge 4471, and the physician."), { { T("cole"), T("Same envelope, different column. Hale paid us both. I never met the doctor.") } }, NAME_None, false },
		// Chapter 7: the last page
		{ "talk_ashby_7", EDLAsk::Answer, NAME_None, T("I was always bad at sums."), {}, NAME_None, false },
		{ "talk_ashby_7", EDLAsk::Answer, NAME_None, T("Then write this down. I knew Tomas was innocent, and I signed. The seventh debt is mine, and I'll pay it in a courtroom."), { { T("ashby"), T("How very honest of you. Then nobody will ever read my book.") } }, "confess", false },
	};
	return All;
}

TArray<const FDLAsk*> AsksFor(FName Talk)
{
	TArray<const FDLAsk*> Out;
	for (const FDLAsk& A : Asks()) if (A.Talk == Talk) Out.Add(&A);
	return Out;
}

const TCHAR* AskLabel(EDLAsk Kind)
{
	switch (Kind)
	{
	case EDLAsk::Press: return T("PRESS");
	case EDLAsk::Sympathise: return T("SYMPATHISE");
	case EDLAsk::Show: return T("SHOW EVIDENCE");
	case EDLAsk::Catch: return T("THAT'S NOT TRUE");
	default: return T("");
	}
}

// ---------------------------------------------------------------- evidence

const TArray<FDLClue>& Clues()
{
	static const TArray<FDLClue> All = {
		// Chapter 1, Pier District
		{ "glass", T("Lipstick-stained glass"), T("Two glasses beside Victor. One has lipstick from the Velvet Room on the rim, but no smudge and no breath. It was painted on."), "marla", 1, 1, { 1500, -1500 }, 8 },
		{ "shell_casing", T("Police-issue casing"), T(".38 Special, department stock. Nobody was shot. It was left to be found."), "cole", 1, 1, { 2600, -1900 }, 1 },
		{ "card_1", T("The Auditor's card, No. 5"), T("A plain white card, ruled twice in red under the writing, the way a bookkeeper closes a sum. The writing is in cipher. Open it in your satchel."), NAME_None, 0, 1, { 2150, -1250 }, 9 },
		{ "matchbook", T("Velvet Room matchbook"), T("Dropped in the alley Victor cut through. Marla Voss owns the Velvet Room."), "marla", 1, 1, { -2000, 2500 }, 15 },
		{ "alibi_tape", T("Club security tape"), T("Marla on stage from midnight to 3 AM. She couldn't have done it."), "marla", -2, 1, { 2800, 3050 }, 10 },
		{ "ledger_page", T("Torn ledger page"), T("Line 41 of the second ledger: monthly payments to badge #4471, and a second column of forty pounds a time to \"the physician\"."), "cole", 1, 1, { 0, -7600 }, 11 },
		{ "gate_log", T("Pier 9 gate log"), T("An unmarked cruiser signed in at 1:40 AM. Above it, in a neat hand: \"Dr., 1:35.\" Hale was still alive at 1:35. The city coroner signs in as Dr. on every gate on the waterfront."), "pell", 1, 1, { -5000, -3500 }, 11 },
		{ "crowbar", T("Marked crowbar"), T("Eddie's crowbar. Half the pier borrows it. The stain on it is paint."), "eddie", 1, 1, { 5800, -2000 }, 15 },
		// Chapter 2, Old Town
		{ "rent_book", T("Silas Crane's rent book"), T("Every family in Crane House, overcharged for years. The last page is ruled twice in red, with a line so fine it could only have been cut by a surgeon's blade."), NAME_None, 0, 2, { 9300, 8700 }, 11 },
		{ "bag_note", T("A tenant's note"), T("\"The gentleman with the black bag carried my coal up two flights and would not take a penny. He asked which door was Mr. Crane's.\""), NAME_None, 0, 2, { 10800, 8300 }, 11 },
		// Chapter 3, Gaslight Row
		{ "pawn_ticket", T("Pawn ticket No. 441"), T("One case of surgeon's instruments, the smallest blade missing. Pawned and redeemed the same week by \"J.A., Infirmary\". Ada Finch died the next day."), NAME_None, 0, 3, { -10400, 8800 }, 11 },
		{ "fake_letter", T("A letter to the Courier"), T("\"I am the Auditor. Marla Voss is my partner.\" No red rule, no cipher, two spaces after every stop. A policeman's typing: a fake."), "cole", 1, 3, { -9300, 8300 }, 9 },
		// Chapter 4, Downtown
		{ "closed_file", T("The Sleeper confession"), T("Tomas Reyes signed it after nineteen hours with no lawyer. Cole typed it. In the margin someone has corrected the Latin in the cause of death."), "cole", 1, 4, { 3100, 24500 }, 11 },
		{ "death_reports", T("Three death reports"), T("Three dock sleepers, three \"accidental drownings\", each signed J. Ashby, M.D. Each report is dated the day BEFORE the body was found."), NAME_None, 0, 4, { 10500, 26800 }, 11 },
		{ "night_rota", T("Infirmary night rota"), T("Who was on call the nights the five victims died. One name is on all five. He swapped shifts to get them."), NAME_None, 0, 4, { 9500, 26300 }, 11 },
		{ "call_book", T("Infirmary call book"), T("The night Hale died: \"Dr. J. Ashby, out to Pier 9, 1:20 AM.\" Dispatch rang nobody until 2:05."), "ashby", 1, 4, { 10000, 26550 }, 11 },
		// Chapter 5, Cathedral Hill
		{ "hymn_card", T("The Auditor's card, No. 3"), T("Tucked in the hymn board: the numbers of the last hymn add up to forty-one. The card is ruled twice and signed with a correction in Latin. Open it in your satchel."), NAME_None, 0, 5, { 28400, 37300 }, 9 },
		// Chapter 6, Ironworks
		{ "cole_tape", T("Lt. Cole's tape"), T("\"I took the money. I typed the confession. The death papers were always ready before I rang for them.\""), "ashby", 1, 6, { -28900, 33100 }, 10 },
		// What witnesses let slip when Locke asks the right way (FDLAsk::Gives). Nowhere in the street.
		{ "cole_key", T("Cole's armoury key"), T("The casing came out of the Precinct 9 armoury. Cole holds the key, and admits it. He swears he never went near the warehouse."), "cole", 1, 1, { 0, 0 }, 11, true },
		{ "cole_pier", T("Cole at the pier"), T("Cole drove to Pier 9 at 1:40 to collect his money from Hale and found the place dark. He lied about the desk. Someone had been and gone before him."), "cole", 1, 1, { 0, 0 }, 11, true },
		{ "ashby_kettle", T("Ashby's kettle"), T("Ashby said dispatch woke him. The call book has him out to Pier 9 forty-five minutes before dispatch rang anyone."), "ashby", 1, 4, { 0, 0 }, 11, true },
		{ "marla_gate", T("Marla saw him go"), T("The gentleman in the grey coat left Pier 9 by the gate, towards the Infirmary road, a little after half past one. The coroner's office is on that road."), "pell", 1, 1, { 0, 0 }, 11, true },
		{ "eddie_stitches", T("Eddie's stitches"), T("Somebody stitched Eddie's hand in the dark by the pier gate, neat as a surgeon, and said he'd done a thousand. Eddie never saw his face."), NAME_None, 0, 1, { 0, 0 }, 11, true },
		{ "pell_envelope", T("Pell's Christmas envelope"), T("The coroner takes an envelope from the harbour line every Christmas for calling dock deaths accidents. He calls it manners."), "pell", 1, 1, { 0, 0 }, 11, true },
		{ "ashby_tail", T("Where Ashby went"), T("At three in the morning Dr. Ashby walked to Gaslight Row, looking behind him twice, and let himself in at the side door of Finch & Co. Pawn. He had a key."), "ashby", 1, 2, { 0, 0 }, 11, true },
		{ "inez_eyes", T("What Inez saw"), T("The man with the black bag looked at her eyes before her face, the way a doctor does. She would know him again."), NAME_None, 0, 2, { 0, 0 }, 11, true },
		{ "marla_cole", T("Marla and Cole"), T("Marla stopped paying Cole off this spring. Since then he has wanted her in a cell."), "cole", 1, 3, { 0, 0 }, 11, true },
		{ "ashby_frost", T("Frost on their lashes"), T("Ashby remembers the Sleepers came in with frost on their lashes, and signed them as drownings anyway. Only the man who saw the bodies could know."), "ashby", 1, 4, { 0, 0 }, 11, true },
		{ "cole_mayor", T("The Mayor's call"), T("The Mayor's office wanted the Sleeper closed before the ball. Cole typed what he was told."), "cole", 1, 4, { 0, 0 }, 11, true },
		{ "cole_margin", T("Read over at the Infirmary"), T("Before the judge saw the confession, it went up to the Infirmary to be read over. That is where somebody corrected the Latin."), "ashby", 1, 4, { 0, 0 }, 11, true },
		{ "eddie_flask", T("Blankets and a flask"), T("The night the Sleepers died, a doctor brought the men under the crane blankets and a flask. Tomas didn't drink, and woke up alone."), "ashby", 1, 4, { 0, 0 }, 11, true },
		{ "inez_relay", T("The Precinct transmitter"), T("The fake tapes go out on the Precinct's own transmitter after midnight, with a policeman's key."), "cole", 1, 4, { 0, 0 }, 11, true },
		{ "pell_away", T("Pell's empty desk"), T("Pell was in a sanatorium the winter the Sleepers died. Ashby minded his desk and his stamp, and signed the three reports at it."), "pell", -2, 4, { 0, 0 }, 11, true },
		{ "ashby_moor", T("Ashby's confession"), T("Ashby once confessed to Reverend Moor: a winter, and three men in the river. Moor told him God would balance it."), "ashby", 1, 5, { 0, 0 }, 11, true },
		{ "cole_stamp", T("The Infirmary stamp"), T("Every death paper Cole was handed carried the Infirmary's stamp. He never looked at the name under it."), "ashby", 1, 6, { 0, 0 }, 11, true },
		{ "card_3", T("The Auditor's card, No. 6"), T("The card Cole was sent. Ruled twice, still damp. Open it in your satchel."), NAME_None, 0, 6, { -27300, 32850 }, 9 },
	};
	return All;
}

const TArray<FDLCipher>& Ciphers()
{
	static const TArray<FDLCipher> All = {
		{ "cipher_1", "card_1", T("Cipher: card No. 5"), T("FOUR ARE CLOSED. HALE IS FIVE. THE FIRST RENT WAS NEVER PAID. ASK AT CRANE HOUSE."), 5, T("He numbers his victims. Victor was the fifth. Turn the letters back until they speak.") },
		{ "cipher_2", "hymn_card", T("Cipher: card No. 3"), T("SIX WEARS A BADGE. HE BURNS WHAT HE CANNOT BURY. COME TO THE IRONWORKS BEFORE THE WHISTLE."), 15, T("The hymn numbers add up to forty-one. The alphabet has twenty-six letters. What is left over?") },
		{ "cipher_3", "card_3", T("Cipher: card No. 6"), T("SEVEN SIGNED HIS NAME UNDER REYES. SEVEN IS YOU, LOCKE. COME TO THE LIGHT BEFORE DAWN."), 6, T("Sixth card, sixth debt.") },
	};
	return All;
}

const TArray<FDLDeduction>& Deductions()
{
	static const TArray<FDLDeduction> All = {
		{ "ded_invited", "glass", "bag_note", T("They opened the door"), T("Two glasses, no struggle. Coal carried up the stairs. Every victim let him in because he was kind to someone first. He isn't hunted for. He is sent for."), "ashby", 1 },
		{ "ded_blade", "rent_book", "pawn_ticket", T("The red rule is cut, not drawn"), T("The double line was scored with a surgeon's smallest blade. The pawned case was missing exactly that one, and J.A. of the Infirmary came back for it."), "ashby", 1 },
		{ "ded_signed", "death_reports", "night_rota", T("The papers came first"), T("One doctor signed three drownings the day before they happened, and was on call for all five murders."), "ashby", 1 },
		{ "ded_latin", "closed_file", "hymn_card", T("One hand corrects the Latin"), T("The correction in the confession's margin and the one on the killer's card are the same hand. A policeman typed it. A doctor couldn't bear the spelling."), "ashby", 1 },
		{ "ded_planted", "shell_casing", "fake_letter", T("Two liars, not one"), T("A casing nobody fired, and a letter typed by a policeman. Cole is covering for himself. The man he's covering isn't the Auditor."), "cole", -1 },
	};
	return All;
}

// The Night Caller. Every real tape names line forty-one; the copycat doesn't. Missed ones come round again.
const TArray<FDLTape>& Tapes()
{
	static const TArray<FDLTape> All = {
		{ "tape_1", 3, T("Night Caller tape No. 1"), T("\"If this is playing, I'm dead. My name is Victor Hale. I kept two sets of books, and the second one kept me honest. Line forty-one. Remember it.\""), NAME_None, 0 },
		{ "tape_copy", 3, T("Night Caller tape No. 2 (?)"), T("\"This is Victor. Marla Voss killed me. Arrest her tonight.\"\nNo hiss, no room tone. Too clean. And no line forty-one."), "marla", 1 },
		{ "tape_2", 4, T("Night Caller tape No. 3"), T("\"Line forty-one: badge 4471, paid every month. He closed the Sleeper file with a confession he typed himself.\""), "cole", 1 },
		{ "tape_3", 5, T("Night Caller tape No. 4"), T("\"Line forty-one, one last time. I paid a doctor too. Forty pounds a name. I never saw his face. Cold hands, and the warmest voice you ever heard.\""), "ashby", 1 },
	};
	return All;
}

// ---------------------------------------------------------------- satchel

// Icons are cells of T_Icons (Tools/UI/make_icons.py), left to right, top to bottom.
const TArray<FDLItem>& Items()
{
	static const TArray<FDLItem> All = {
		{ "pistol", T("M1911 pistol"), T("Seven rounds. Every shot is heard, and every shot is remembered."), 0, 1, true },
		{ "rounds", T("Pistol rounds"), T("For the M1911. R reloads."), 1, 49, false },
		{ "bandage", T("Field dressing"), T("Gives back 50 health."), 2, 5, true },
		{ "coffee", T("Black coffee"), T("Run faster for half a minute. It's that kind of night."), 3, 5, true },
		{ "notes", T("Folded banknotes"), T("Somebody forgets they saw you: 35 less heat. Not while they're looking at you."), 4, 5, true },
		{ "lantern", T("Pocket torch"), T("On and off. L does the same."), 5, 1, true },
		{ "lens", T("The lens"), T("Look the way Locke looks: for eight seconds, everything that matters shows itself. V does the same."), 6, 1, true },
		{ "fists", T("Holster the pistol"), T("People talk more easily to empty hands."), 7, 1, true },
	};
	return All;
}

const TArray<FDLSupply>& Supplies()
{
	static const TArray<FDLSupply> All = {
		{ "rounds", 7, { 3100, -1300 } }, { "bandage", 1, { -900, -3700 } }, { "coffee", 1, { -5600, -250 } }, { "notes", 1, { 3000, 350 } }, { "bandage", 1, { 4300, 2600 } },
		{ "rounds", 7, { 9216, 8428 } }, { "coffee", 1, { 10500, 9200 } }, { "bandage", 1, { 16000, 14500 } }, { "notes", 1, { -9216, 8872 } }, { "rounds", 7, { -10700, 8400 } },
		{ "coffee", 1, { -16000, 8500 } }, { "bandage", 1, { 1400, 24500 } }, { "rounds", 7, { 10900, 26200 } }, { "notes", 1, { 9100, 26900 } }, { "coffee", 1, { -3500, 26500 } },
		{ "bandage", 1, { 26500, 37800 } }, { "rounds", 14, { 29300, 36500 } }, { "coffee", 1, { 0, 44500 } }, { "notes", 1, { -4500, 50300 } }, { "bandage", 2, { -26800, 31900 } },
		{ "rounds", 14, { -29100, 32300 } }, { "coffee", 1, { -16000, 53900 } }, { "bandage", 1, { 24200, -15600 } }, { "rounds", 7, { 25200, -16600 } }, { "notes", 1, { 16000, 2700 } },
	};
	return All;
}

const TArray<FVector2D>& Receivers()
{
	static const TArray<FVector2D> All = { { -4300, 300 }, { 4200, -1000 }, { 300, 3800 }, { -4600, -3000 }, { 9600, 5850 }, { 12600, 8500 }, { -9500, 5850 }, { -12600, 8500 }, { 600, 11050 }, { 600, 17050 },
		{ 2500, 23900 }, { -7400, 23900 }, { 9200, 23900 }, { 27000, 35900 }, { 13400, 35950 }, { -27000, 29950 }, { -18600, 17050 }, { 600, 41050 }, { -16600, 53950 }, { 18600, 17050 }, { 24300, -4300 } };
	return All;
}

const TArray<FVector2D>& Patrols()
{
	static const TArray<FVector2D> All = { { -4000, 1500 }, { 4000, 1500 }, { 0, -3200 }, { -4000, -3200 }, { 4000, -3200 }, { -3000, 0 }, { 7000, 8500 }, { 13000, 5500 }, { -7000, 8500 }, { -13000, 5500 }, { 0, 17500 },
		{ 0, 26500 }, { 7000, 23500 }, { -7000, 23500 }, { 25000, 35500 }, { 19000, 41500 }, { -25000, 29500 }, { -31000, 35500 }, { -19000, 29500 }, { 0, 41500 }, { -13000, 53500 }, { 19000, 17500 } };
	return All;
}

TConstArrayView<FDLPlace> Places() { return GPlaces; }
TConstArrayView<FDLPlace> Cabs() { return GCabs; }
TConstArrayView<FDLPlace> Districts() { return GDistricts; }

// ---------------------------------------------------------------- look-ups

const FDLClue* Clue(FName Id) { return Clues().FindByPredicate([Id](const FDLClue& C) { return C.Id == Id; }); }
const FDLItem* Item(FName Id) { return Items().FindByPredicate([Id](const FDLItem& I) { return I.Id == Id; }); }

const TArray<FDLLie>& Lies()
{
	// Heard: the talk (or "talk_ask" index, as FinishTalk learns it) where they said it.
	static const TArray<FDLLie> All = {
		{ "talk_cole_lie", { "talk_cole_1_0", "talk_cole_4" }, T("Cole: \"On the desk, with forty witnesses.\"") },
		{ "talk_ashby_lie", { "talk_ashby_1" }, T("Ashby: \"I'd only just put the kettle on when dispatch rang.\"") },
	};
	return All;
}

const FDLLie* LieIn(FName Talk)
{
	return Lies().FindByPredicate([Talk](const FDLLie& L) { return L.Talk == Talk; });
}

const FDLTalk* TalkFor(FName With, int32 Chapter)
{
	const FDLTalk* Best = nullptr;
	for (const FDLTalk& K : Talks())
		if (!LieIn(K.Id) && K.With == With && K.FromChapter <= Chapter && (!Best || K.FromChapter > Best->FromChapter)) Best = &K;
	return Best;
}

const FDLPost* PostFor(const FDLCast& Who, int32 Chapter)
{
	const FDLPost* Best = nullptr;
	for (const FDLPost& P : Who.Posts) if (P.FromChapter <= Chapter) Best = &P;
	return Best && Best->Yaw < 900.f ? Best : nullptr;
}

const FDLDeduction* Deduce(FName A, FName B)
{
	return Deductions().FindByPredicate([A, B](const FDLDeduction& D) { return (D.A == A && D.B == B) || (D.A == B && D.B == A); });
}

FString Caesar(const FString& Text, int32 Shift)
{
	FString Out = Text;
	for (TCHAR& C : Out) if (C >= 'A' && C <= 'Z') C = TCHAR('A' + ((C - 'A' + Shift) % 26 + 26) % 26);
	return Out;
}

TArray<FVector2D> Beat(const FVector2D& At, int32 Pick)
{
	int32 Near = 0;
	for (int32 i = 1; i < UE_ARRAY_COUNT(GRoadNodes); ++i)
		if (FVector2D::DistSquared(At, FVector2D(GRoadNodes[i])) < FVector2D::DistSquared(At, FVector2D(GRoadNodes[Near]))) Near = i;
	TArray<int32> Next;
	for (const auto& E : GRoadEdges) if (E[0] == Near || E[1] == Near) Next.Add(E[0] == Near ? E[1] : E[0]);
	if (Next.IsEmpty()) return { FVector2D(GRoadNodes[Near]) };
	const FVector2D A(GRoadNodes[Near]), B(GRoadNodes[Next[(Pick & 0xffff) % Next.Num()]]);
	return { A, A + (B - A).GetClampedToMaxSize(4500.f) }; // long streets: the first 45 m of it
}

TConstArrayView<FVector2f> RoadNodes() { return GRoadNodes; }

const TArray<TArray<int32>>& RoadLinks()
{
	static const TArray<TArray<int32>> Out = []
	{
		TArray<TArray<int32>> Links;
		Links.SetNum(UE_ARRAY_COUNT(GRoadNodes));
		for (const auto& E : GRoadEdges) { Links[E[0]].Add(E[1]); Links[E[1]].Add(E[0]); }
		return Links;
	}();
	return Out;
}

TArray<FVector2D> Route(const FVector2D& From, const FVector2D& To)
{
	constexpr int32 N = UE_ARRAY_COUNT(GRoadNodes);
	const TArray<TArray<int32>>& Next = RoadLinks();
	auto At = [](int32 i) { return FVector2D(GRoadNodes[i]); };
	// Join the streets on the one you're standing in, at either end of it.
	auto Join = [&At](const FVector2D& P, TArray<TPair<int32, float>>& Ends)
	{
		float Best = TNumericLimits<float>::Max();
		for (const auto& E : GRoadEdges)
		{
			const FVector2D A = At(E[0]), B = At(E[1]);
			const FVector2D On = FMath::ClosestPointOnSegment2D(P, A, B);
			const float Off = FVector2D::Distance(P, On);
			if (Off < Best)
			{
				Best = Off;
				Ends = { { E[0], Off + (float)FVector2D::Distance(On, A) }, { E[1], Off + (float)FVector2D::Distance(On, B) } };
			}
		}
	};
	TArray<TPair<int32, float>> Starts, Goals;
	Join(From, Starts);
	Join(To, Goals);

	// ponytail: Dijkstra with a linear scan, 204 street corners. A heap if the city ever has thousands.
	TArray<float> Cost; Cost.Init(TNumericLimits<float>::Max(), N);
	TArray<int32> Back; Back.Init(INDEX_NONE, N);
	TArray<bool> Done; Done.Init(false, N);
	for (const auto& S : Starts) Cost[S.Key] = S.Value;
	for (int32 k = 0; k < N; ++k)
	{
		int32 i = INDEX_NONE;
		for (int32 j = 0; j < N; ++j) if (!Done[j] && Cost[j] < TNumericLimits<float>::Max() && (i == INDEX_NONE || Cost[j] < Cost[i])) i = j;
		if (i == INDEX_NONE) break;
		Done[i] = true;
		for (int32 j : Next[i])
		{
			const float C = Cost[i] + FVector2D::Distance(At(i), At(j));
			if (C < Cost[j]) { Cost[j] = C; Back[j] = i; }
		}
	}
	int32 End = INDEX_NONE;
	float Best = TNumericLimits<float>::Max();
	for (const auto& G : Goals) if (Cost[G.Key] + G.Value < Best) { Best = Cost[G.Key] + G.Value; End = G.Key; }

	TArray<FVector2D> Out = { To };
	if (FVector2D::Distance(From, To) > 3000.f) // closer than 30 m: just point at it
		for (int32 i = End; i != INDEX_NONE; i = Back[i]) Out.Insert(At(i), 0);
	Out.Insert(From, 0);
	return Out;
}

}
#undef T
