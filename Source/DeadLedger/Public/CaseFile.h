#pragma once

#include "CoreMinimal.h"

// Pure game rules, no world needed, so they are unit-tested in Private/Tests/CaseFileTests.cpp.

enum class EAccuseResult : uint8 { NeedMoreEvidence, Wrong, Solved };

struct FCaseFile
{
	static constexpr int32 EvidenceToArrest = 3;

	// Each clue points at one suspect. Weight can be negative (an alibi clears someone).
	void Collect(FName ClueId, FName Suspect, int32 Weight)
	{
		Collected.Add(ClueId, TPair<FName, int32>(Suspect, Weight));
	}

	bool Has(FName ClueId) const { return Collected.Contains(ClueId); }
	int32 Num() const { return Collected.Num(); }

	int32 EvidenceAgainst(FName Suspect) const
	{
		int32 Total = 0;
		for (const auto& It : Collected)
		{
			if (It.Value.Key == Suspect) Total += It.Value.Value;
		}
		return Total;
	}

	// You get one arrest. Too little evidence and they walk; the wrong person and the case is lost.
	EAccuseResult Accuse(FName Suspect, FName Killer) const
	{
		if (EvidenceAgainst(Suspect) < EvidenceToArrest) return EAccuseResult::NeedMoreEvidence;
		return Suspect == Killer ? EAccuseResult::Solved : EAccuseResult::Wrong;
	}

private:
	TMap<FName, TPair<FName, int32>> Collected;
};

// What the detective carries. Nothing goes below zero or over what fits.
struct FSatchel
{
	TMap<FName, int32> Count;

	int32 Num(FName Item) const { return Count.FindRef(Item); }

	// How many went in.
	int32 Add(FName Item, int32 N, int32 Max)
	{
		int32& Have = Count.FindOrAdd(Item);
		const int32 In = FMath::Clamp(N, 0, FMath::Max(0, Max - Have));
		Have += In;
		return In;
	}

	bool Take(FName Item, int32 N = 1)
	{
		int32* Have = Count.Find(Item);
		if (!Have || *Have < N) return false;
		*Have -= N;
		return true;
	}

	// Fills a magazine from the loose rounds. Returns how many rounds it took.
	int32 Reload(int32& Mag, int32 MagSize, FName Rounds)
	{
		const int32 N = FMath::Min(MagSize - Mag, Num(Rounds));
		if (N <= 0) return 0;
		Take(Rounds, N);
		Mag += N;
		return N;
	}
};

// Which tape the Night Caller plays next: the first allowed one after Last that isn't recorded yet, going round.
// Chapters holds the chapter each tape needs.
inline int32 NextTape(TConstArrayView<int32> Chapters, TConstArrayView<bool> Recorded, int32 Chapter, int32 Last)
{
	const int32 N = Chapters.Num();
	for (int32 Step = 1; Step <= N; ++Step)
	{
		const int32 i = (Last + Step) % N;
		if (i >= 0 && Chapters[i] <= Chapter && !Recorded[i]) return i;
	}
	return INDEX_NONE;
}

// Police attention. Gunfire raises it; it cools off while no cop can see you. Once your face is in the
// paper (bRecognised), a cop who sees you warms it up too: about four seconds in plain sight and you're wanted.
struct FHeat
{
	static constexpr float Max = 100.f;
	static constexpr float WantedAt = 50.f;
	static constexpr float DecayPerSecond = 4.f;
	static constexpr float RecognisedPerSecond = 12.f;

	float Value = 0.f;

	void Add(float Amount) { Value = FMath::Clamp(Value + Amount, 0.f, Max); }
	void Tick(float DeltaSeconds, bool bSeenByPolice, bool bRecognised = false)
	{
		Add((bSeenByPolice ? (bRecognised ? RecognisedPerSecond : 0.f) : -DecayPerSecond) * DeltaSeconds);
	}
	bool IsWanted() const { return Value >= WantedAt; }
};
