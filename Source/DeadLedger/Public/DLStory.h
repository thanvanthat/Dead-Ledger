// The whole script as data: chapters, cast, conversations, evidence, ciphers, deductions, tapes, supplies.
// SCRIPT.md is the same story as a screenplay. Nobody in it is a real person or a real case.
#pragma once

#include "CoreMinimal.h"

struct FDLPlace { const TCHAR* Name; FVector2D At; const TCHAR* Kind; };

struct FDLLine { const TCHAR* Who; const TCHAR* Text; }; // Who: "locke" or a cast id

// Plays from FromChapter until a later talk with the same person takes over.
struct FDLTalk { FName Id; FName With; int32 FromChapter; TArray<FDLLine> Lines; };

struct FDLChapter
{
	const TCHAR* Title;
	const TCHAR* Objective;
	const TCHAR* Place;
	FVector2D At;
	TArray<FName> Needs;                 // know all of these and the next chapter begins
	FVector From, To, Look;              // the opening shot of the chapter
	const TCHAR* Super;
	const TCHAR* Narration[2];
};

// After a talk's lines, Locke picks how to go on. The right approach gets a slip (Gives); the wrong one shuts the
// witness up for the chapter. Answer: no right or wrong, but the story remembers it. Catch: breaks a lie (FDLLie).
enum class EDLAsk : uint8 { Press, Sympathise, Show, Answer, Catch };
struct FDLAsk
{
	FName Talk;
	EDLAsk Kind;
	FName Shows;              // Show: the evidence Locke must have
	const TCHAR* Say;         // Locke's line
	TArray<FDLLine> Reply;
	FName Gives;              // a said clue (bSaid), "confess" for the confession ending, or none
	bool bShut;
};

// bSaid: something a witness lets slip, not a thing lying in the street.
struct FDLClue { FName Id; const TCHAR* Name; const TCHAR* Text; FName Against; int32 Weight; int32 Chapter; FVector2D At; int32 Icon; bool bSaid = false; };
// A lie Locke can catch. Once he has heard it (any of Heard) and holds the clue its talk's one ask shows, the
// next time he talks to that person is Talk: he reads the lie back and breaks it, even if they'd shut him out.
struct FDLLie { FName Talk; TArray<FName> Heard; const TCHAR* Said; };
struct FDLCipher { FName Id; FName Card; const TCHAR* Name; const TCHAR* Plain; int32 Shift; const TCHAR* Hint; };
struct FDLDeduction { FName Id; FName A, B; const TCHAR* Name; const TCHAR* Text; FName Against; int32 Weight; };
struct FDLTape { FName Id; int32 Chapter; const TCHAR* Name; const TCHAR* Text; FName Against; int32 Weight; };
struct FDLPost { int32 FromChapter; FVector2D At; float Yaw; };   // where someone stands from a chapter on; yaw 999 = gone
struct FDLCast { FName Id; const TCHAR* Name; FLinearColor Coat; bool bFemale; TArray<FDLPost> Posts; };
struct FDLItem { FName Id; const TCHAR* Name; const TCHAR* Text; int32 Icon; int32 Max; bool bUse; };
struct FDLSupply { FName Item; int32 Count; FVector2D At; };

namespace DLStory
{
	constexpr float TapeLength = 45.f;

	const TArray<FDLChapter>& Chapters();
	const TArray<FDLTalk>& Talks();
	const TArray<FDLAsk>& Asks();
	TArray<const FDLAsk*> AsksFor(FName Talk);
	const TCHAR* AskLabel(EDLAsk Kind);
	const TArray<FDLLie>& Lies();
	const FDLLie* LieIn(FName Talk);
	const TArray<FDLClue>& Clues();
	const TArray<FDLCipher>& Ciphers();
	const TArray<FDLDeduction>& Deductions();
	const TArray<FDLTape>& Tapes();
	const TArray<FDLCast>& Cast();
	const TArray<FDLItem>& Items();
	const TArray<FDLSupply>& Supplies();
	const TArray<FVector2D>& Receivers();
	const TArray<FVector2D>& Patrols();
	TConstArrayView<FDLPlace> Places();
	TConstArrayView<FDLPlace> Cabs();
	TConstArrayView<FDLPlace> Districts();

	const FDLClue* Clue(FName Id);
	const FDLItem* Item(FName Id);
	const FDLTalk* TalkFor(FName With, int32 Chapter);
	const FDLPost* PostFor(const FDLCast& Who, int32 Chapter);
	const FDLDeduction* Deduce(FName A, FName B);

	// Letters move Shift places along the alphabet; everything else stays. Caesar(x, 0) is x.
	FString Caesar(const FString& Text, int32 Shift);

	// The shortest way along the streets, for the map's route line. Empty if From and To are the same spot.
	TArray<FVector2D> Route(const FVector2D& From, const FVector2D& To);

	// A police beat from the crossing nearest At: that crossing and the next one along a street. Which
	// street comes from Pick. The pavement is to one side; that is the caller's to choose.
	TArray<FVector2D> Beat(const FVector2D& At, int32 Pick);

	// The street map: every crossing, and for each one the crossings a street joins it to.
	TConstArrayView<FVector2f> RoadNodes();
	const TArray<TArray<int32>>& RoadLinks();
}
