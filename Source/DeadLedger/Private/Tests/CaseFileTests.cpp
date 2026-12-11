#include "CaseFile.h"
#include "DLAudio.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundBase.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerCaseTest, "DeadLedger.Case.Accuse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerCaseTest::RunTest(const FString& Parameters)
{
	FCaseFile Case;
	TestTrue(TEXT("empty case: arrest refused"), Case.Accuse("cole", "cole") == EAccuseResult::NeedMoreEvidence);

	Case.Collect("glass", "marla", 1);
	Case.Collect("matchbook", "marla", 1);
	TestTrue(TEXT("two clues are not enough"), Case.Accuse("marla", "cole") == EAccuseResult::NeedMoreEvidence);

	Case.Collect("tape_copy", "marla", 1);
	TestTrue(TEXT("copycat tape completes the trap: wrong arrest"), Case.Accuse("marla", "cole") == EAccuseResult::Wrong);

	Case.Collect("alibi_tape", "marla", -2);
	TestEqual(TEXT("alibi drops Marla to 1"), Case.EvidenceAgainst("marla"), 1);
	TestTrue(TEXT("cleared suspect can't be arrested"), Case.Accuse("marla", "cole") == EAccuseResult::NeedMoreEvidence);

	Case.Collect("ledger_page", "cole", 1);
	Case.Collect("ledger_page", "cole", 1); // picking the same clue twice must not double count
	TestEqual(TEXT("duplicate clue ignored"), Case.EvidenceAgainst("cole"), 1);

	Case.Collect("tape_1", "cole", 0); // story-only tape
	Case.Collect("shell_casing", "cole", 1);
	TestTrue(TEXT("two on Cole: not yet"), Case.Accuse("cole", "cole") == EAccuseResult::NeedMoreEvidence);

	Case.Collect("closed_file", "cole", 1);
	TestTrue(TEXT("killer arrested"), Case.Accuse("cole", "cole") == EAccuseResult::Solved);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerBroadcastTest, "DeadLedger.Broadcast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerBroadcastTest::RunTest(const FString& Parameters)
{
	const int32 Needs[] = { 3, 3, 4, 5 };
	bool Got[] = { false, false, false, false };
	TestEqual(TEXT("silent before chapter 3"), NextTape(Needs, Got, 2, INDEX_NONE), INDEX_NONE);
	TestEqual(TEXT("first tape"), NextTape(Needs, Got, 3, INDEX_NONE), 0);
	TestEqual(TEXT("missed ones come round"), NextTape(Needs, Got, 3, 1), 0);
	Got[0] = true;
	TestEqual(TEXT("not one that's recorded"), NextTape(Needs, Got, 3, 1), 1);
	TestEqual(TEXT("later chapters add tapes"), NextTape(Needs, Got, 5, 1), 2);
	Got[1] = Got[2] = Got[3] = true;
	TestEqual(TEXT("all recorded: silence"), NextTape(Needs, Got, 7, 3), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerSatchelTest, "DeadLedger.Satchel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerSatchelTest::RunTest(const FString& Parameters)
{
	FSatchel Bag;
	TestEqual(TEXT("takes what fits"), Bag.Add("bandage", 7, 5), 5);
	TestEqual(TEXT("then nothing"), Bag.Add("bandage", 1, 5), 0);
	TestTrue(TEXT("use one"), Bag.Take("bandage"));
	TestFalse(TEXT("can't use what isn't there"), Bag.Take("coffee"));
	Bag.Add("rounds", 9, 49);
	int32 Mag = 2;
	TestEqual(TEXT("a reload tops up"), Bag.Reload(Mag, 7, "rounds"), 5);
	TestEqual(TEXT("to full"), Mag, 7);
	Mag = 0;
	TestEqual(TEXT("or with what is left"), Bag.Reload(Mag, 7, "rounds"), 4);
	TestEqual(TEXT("which is 4"), Mag, 4);
	TestEqual(TEXT("none left"), Bag.Reload(Mag, 7, "rounds"), 0);
	return true;
}

// The whole story, checked as data: it can be finished, nothing points at something that isn't there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerStoryTest, "DeadLedger.Story",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerStoryTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Caesar"), DLStory::Caesar(TEXT("XYZ, abc!"), 3), FString(TEXT("ABC, abc!")));
	for (const FDLCipher& C : DLStory::Ciphers())
	{
		TestEqual(TEXT("a cipher turns back"), DLStory::Caesar(DLStory::Caesar(C.Plain, C.Shift), -C.Shift), FString(C.Plain));
		TestTrue(TEXT("a cipher is on a card"), DLStory::Clue(C.Card) != nullptr);
	}
	auto Exists = [](FName Id, int32 Chapter)
	{
		if (const FDLClue* C = DLStory::Clue(Id)) return C->Chapter <= Chapter;
		if (const FDLCipher* C = DLStory::Ciphers().FindByPredicate([Id](const FDLCipher& X) { return X.Id == Id; })) return DLStory::Clue(C->Card)->Chapter <= Chapter;
		if (const FDLTape* Tape = DLStory::Tapes().FindByPredicate([Id](const FDLTape& X) { return X.Id == Id; })) return Tape->Chapter <= Chapter;
		for (const FDLCast& Who : DLStory::Cast()) // the talk you'd get from someone who is there
			if (const FDLTalk* K = DLStory::TalkFor(Who.Id, Chapter); K && K->Id == Id && DLStory::PostFor(Who, Chapter)) return true;
		return false;
	};
	for (int32 i = 0; i < DLStory::Chapters().Num(); ++i)
		for (const FName& Need : DLStory::Chapters()[i].Needs) TestTrue(FString::Printf(TEXT("chapter %d can get %s"), i + 1, *Need.ToString()), Exists(Need, i + 1));
	for (const FDLDeduction& D : DLStory::Deductions()) TestTrue(D.Name, DLStory::Clue(D.A) && DLStory::Clue(D.B) && DLStory::Deduce(D.B, D.A) == &D);
	// Everything said out loud has a recording.
	auto Voiced = [this](const FString& Key)
	{
		TestTrue(TEXT("a voice for ") + Key, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Voice/VO_%s.VO_%s"), *Key, *Key)) != nullptr);
	};
	for (const FDLTalk& K : DLStory::Talks())
	{
		for (int32 i = 0; i < K.Lines.Num(); ++i)
		{
			Voiced(FString::Printf(TEXT("%s_%d"), *K.Id.ToString(), i));
			if (FName(K.Lines[i].Who) == TEXT("locke")) Voiced(FString::Printf(TEXT("%s_%d_slim"), *K.Id.ToString(), i));
		}
	}
	for (int32 i = 1; i <= DLStory::Chapters().Num(); ++i) for (int32 k = 0; k < 2; ++k) Voiced(FString::Printf(TEXT("chapter_%d_%d"), i, k));
	for (int32 i = 0; i < 5; ++i) Voiced(FString::Printf(TEXT("intro_%d"), i));
	for (const FDLTape& Tape : DLStory::Tapes()) Voiced(Tape.Id.ToString());
	for (const FDLCast& Who : DLStory::Cast()) Voiced(TEXT("nothing_") + Who.Id.ToString());

	// Locke's choices: always one he can make, every line voiced, every slip a said clue that some choice gives.
	for (const FDLTalk& K : DLStory::Talks())
	{
		const TArray<const FDLAsk*> Asks = DLStory::AsksFor(K.Id);
		if (Asks.Num() && !DLStory::LieIn(K.Id)) TestTrue(K.Id.ToString() + TEXT(" always has a choice open"), Asks.ContainsByPredicate([](const FDLAsk* A) { return A->Shows.IsNone(); }));
		for (int32 n = 0; n < Asks.Num(); ++n)
		{
			const FString Key = FString::Printf(TEXT("%s_ask%d"), *K.Id.ToString(), n);
			Voiced(Key + TEXT("_0"));
			Voiced(Key + TEXT("_0_slim"));
			for (int32 i = 0; i < Asks[n]->Reply.Num(); ++i) Voiced(FString::Printf(TEXT("%s_%d"), *Key, i + 1));
			if (const FDLClue* Shown = DLStory::Clue(Asks[n]->Shows))
				TestTrue(Key + TEXT(" shows something you can have by then"), !Shown->bSaid && Shown->Chapter <= K.FromChapter);
			else TestTrue(Key + TEXT(" shows a real clue"), Asks[n]->Shows.IsNone());
			if (Asks[n]->Kind == EDLAsk::Answer) TestFalse(Key + TEXT(": an answer never shuts anyone up"), Asks[n]->bShut);
		}
	}
	for (const FDLAsk& A : DLStory::Asks())
	{
		TestTrue(TEXT("an ask belongs to a talk"), DLStory::Talks().ContainsByPredicate([&A](const FDLTalk& K) { return K.Id == A.Talk; }));
		const FDLClue* Slip = DLStory::Clue(A.Gives);
		if (!A.Gives.IsNone() && A.Gives != TEXT("confess")) TestTrue(TEXT("a slip is a said clue: ") + A.Gives.ToString(), Slip && Slip->bSaid);
	}
	for (const FDLClue& C : DLStory::Clues())
		if (C.bSaid && C.Id != TEXT("ashby_tail")) TestTrue(C.Id.ToString() + TEXT(" can be said"), DLStory::Asks().ContainsByPredicate([&C](const FDLAsk& A) { return A.Gives == C.Id; }));

	// The coroner is a trap: enough to arrest him, until you find where he really was.
	FCaseFile Pell;
	for (const FName Id : { FName("gate_log"), FName("marla_gate"), FName("pell_envelope") }) Pell.Collect(Id, DLStory::Clue(Id)->Against, DLStory::Clue(Id)->Weight);
	TestEqual(TEXT("Pell can be arrested, wrongly"), Pell.Accuse("pell", "ashby"), EAccuseResult::Wrong);
	Pell.Collect("pell_away", DLStory::Clue("pell_away")->Against, DLStory::Clue("pell_away")->Weight);
	TestEqual(TEXT("then he's cleared"), Pell.Accuse("pell", "ashby"), EAccuseResult::NeedMoreEvidence);

	for (const FDLSupply& Supply : DLStory::Supplies()) TestTrue(TEXT("a supply is an item"), DLStory::Item(Supply.Item) != nullptr);

	// The clues the story makes you find are enough to hold the killer, and the traps alone never are.
	FCaseFile Case;
	for (const FDLChapter& Chapter : DLStory::Chapters())
		for (const FName& Need : Chapter.Needs) if (const FDLClue* C = DLStory::Clue(Need)) Case.Collect(Need, C->Against, C->Weight);
	for (const FDLDeduction& D : DLStory::Deductions())
	{
		bool bBoth = true;
		for (const FName& Half : { D.A, D.B })
		{
			bool bNeeded = false;
			for (const FDLChapter& Chapter : DLStory::Chapters()) bNeeded |= Chapter.Needs.Contains(Half);
			bBoth &= bNeeded;
		}
		if (bBoth) Case.Collect(D.Id, D.Against, D.Weight);
	}
	TestTrue(TEXT("the required clues can convict"), Case.Accuse("ashby", "ashby") == EAccuseResult::Solved);

	// Streets: from the pier to every place, and no shorter than a straight line.
	for (const FDLPlace& Place : DLStory::Places())
	{
		const TArray<FVector2D> Way = DLStory::Route(FVector2D(0, -2000), Place.At);
		float Length = 0.f;
		for (int32 i = 1; i < Way.Num(); ++i) Length += FVector2D::Distance(Way[i - 1], Way[i]);
		TestTrue(FString::Printf(TEXT("a way to %s"), Place.Name), Way.Num() >= 2 && Length < 200000.f && Length >= FVector2D::Distance(FVector2D(0, -2000), Place.At) - 1.f);
		TestTrue(FString::Printf(TEXT("%s is on the map"), Place.Name), FBox2D(FVector2D(-48000, -25000), FVector2D(48000, 71000)).IsInside(Place.At));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerLiesTest, "DeadLedger.Lies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Every lie can be heard, broken by a clue Locke can hold by then, and gives evidence; nobody opens a lie by chance.
bool FDeadLedgerLiesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("there are lies to catch"), DLStory::Lies().Num() >= 2);
	for (const FDLLie& L : DLStory::Lies())
	{
		const FString Id = L.Talk.ToString();
		const FDLTalk* K = DLStory::Talks().FindByPredicate([&L](const FDLTalk& X) { return X.Id == L.Talk; });
		const TArray<const FDLAsk*> Asks = DLStory::AsksFor(L.Talk);
		if (!TestTrue(Id + TEXT(" is a talk with one catch"), K && Asks.Num() == 1 && Asks[0]->Kind == EDLAsk::Catch)) continue;
		const FDLClue* By = DLStory::Clue(Asks[0]->Shows);
		const FDLClue* Got = DLStory::Clue(Asks[0]->Gives);
		TestTrue(Id + TEXT(" is broken by a clue in the street"), By && !By->bSaid);
		TestTrue(Id + TEXT(" gives evidence against the liar"), Got && Got->bSaid && Got->Against == K->With && Got->Weight > 0);
		TestFalse(Id + TEXT(" never shuts anyone up"), Asks[0]->bShut);
		for (const FName& H : L.Heard)
		{
			FString Talk = H.ToString(), Index;
			const FDLTalk* Said = DLStory::Talks().FindByPredicate([&H](const FDLTalk& X) { return X.Id == H; });
			if (!Said && H.ToString().Split(TEXT("_"), &Talk, &Index, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
				Said = DLStory::AsksFor(*Talk).IsValidIndex(FCString::Atoi(*Index)) ? DLStory::Talks().FindByPredicate([&Talk](const FDLTalk& X) { return X.Id == FName(*Talk); }) : nullptr;
			TestTrue(Id + TEXT(" is heard in ") + H.ToString(), Said && Said->With == K->With && !DLStory::LieIn(Said->Id));
		}
		for (const FDLCast& Who : DLStory::Cast())
			for (int32 c = 1; c <= DLStory::Chapters().Num(); ++c)
				if (const FDLTalk* T = DLStory::TalkFor(Who.Id, c)) TestFalse(TEXT("TalkFor never picks ") + Id, T->Id == L.Talk);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerHeatTest, "DeadLedger.Heat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerHeatTest::RunTest(const FString& Parameters)
{
	FHeat Heat;
	Heat.Add(35.f);
	TestFalse(TEXT("one shot: not wanted"), Heat.IsWanted());
	Heat.Add(35.f);
	TestTrue(TEXT("two shots: wanted"), Heat.IsWanted());

	Heat.Tick(10.f, /*bSeenByPolice*/ true);
	TestEqual(TEXT("no cooling while seen"), Heat.Value, 70.f);

	Heat.Tick(10.f, false);
	TestEqual(TEXT("cools when hidden"), Heat.Value, 30.f);

	Heat.Add(1000.f);
	TestEqual(TEXT("clamped at max"), Heat.Value, FHeat::Max);
	Heat.Tick(1000.f, false);
	TestEqual(TEXT("clamped at zero"), Heat.Value, 0.f);

	// From chapter 5 your face is in the paper: a cop who looks for four seconds is enough.
	for (int32 i = 0; i < 40; ++i) Heat.Tick(0.1f, true, /*bRecognised*/ true);
	TestFalse(TEXT("four seconds seen: not yet"), Heat.IsWanted());
	for (int32 i = 0; i < 3; ++i) Heat.Tick(0.1f, true, true);
	TestTrue(TEXT("a moment longer: wanted"), Heat.IsWanted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerMusicTest, "DeadLedger.Music",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDeadLedgerMusicTest::RunTest(const FString& Parameters)
{
	FDLStemMix Mix;
	auto Run = [&Mix](bool bTension, float Seconds)
	{
		const bool Want[3] = { true, bTension, false };
		for (float T = 0.f; T < Seconds - 0.001f; T += 0.1f) Mix.Update(Want, 0.1f);
	};

	Run(true, 1.5f);
	TestTrue(TEXT("tension up within 1.5 s"), Mix.Level[1] > 0.99f);
	Run(false, 7.5f);
	TestTrue(TEXT("held 8 s after the reason ends (no flip-flop)"), Mix.Level[1] > 0.99f);
	Run(true, 0.1f);
	Run(false, 7.9f);
	TestTrue(TEXT("a new reason restarts the hold"), Mix.Level[1] > 0.99f);
	Run(false, 3.1f);
	TestTrue(TEXT("then fades, slowly"), Mix.Level[1] > 0.4f && Mix.Level[1] < 0.75f);
	Run(false, 6.f);
	TestEqual(TEXT("and is gone"), Mix.Level[1], 0.f);
	TestEqual(TEXT("explore stem stays up"), Mix.Level[0], 1.f);
	TestEqual(TEXT("bus slider is squared"), UDLSettings::Gain(0.5f), 0.25f);
	TestEqual(TEXT("bus slider 0 is silence"), UDLSettings::Gain(0.f), 0.f);
	return true;
}

#endif
