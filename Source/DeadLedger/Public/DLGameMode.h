#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CaseFile.h"
#include "DLGameMode.generated.h"

class ADLCinematic;
class ASuspect;
struct FDLTalk;
struct FDLAsk;

struct FDLChoice { FString Text; bool bOpen; }; // one of Locke's choices in a talk; shut: he lacks the evidence

enum class ECaseState : uint8 { Playing, Solved, Failed };

// Title -> the opening -> playing, with a short scene at the start of each chapter and close-ups while talking.
// Reloading with ?skipmenu starts the case again; ?continue picks up the saved night.
enum class EDLPhase : uint8 { Title, Intro, Playing, Scene, Talk };

// Runs the case: evidence, chapters, heat, the one arrest, win/lose. The story itself is in DLStory.cpp.
// Single-player, so the HUD reads it directly.
UCLASS()
class DEADLEDGER_API ADLGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADLGameMode();

	UPROPERTY(EditAnywhere, Category = "Case")
	FName KillerId = TEXT("ashby");

	FCaseFile Case;
	FHeat Heat;
	FSatchel Satchel;
	TArray<FName> Known;     // clues, tapes, ciphers, deductions and conversations, in the order they came
	TSet<int32> TakenSupplies;

	ECaseState State = ECaseState::Playing;
	FString EndReason;
	FString Message;
	float MessageUntil = 0.f;

	int32 Chapter = 1;
	float ChapterCardUntil = 0.f;
	FString ChapterTitle() const;
	FString Objective() const;
	FVector2D ObjectiveAt() const;
	bool Knows(FName Id) const { return Known.Contains(Id); }
	void Learn(FName Id, FName Against = NAME_None, int32 Weight = 0);

	// The Night Caller: Victor's tapes over a hijacked radio, recorded at an ARadioReceiver.
	bool IsOnAir() const { return OnAir != INDEX_NONE; }
	bool HasRecordedCurrent() const;
	float AirTimeLeft() const { return AirLeft; }
	void RecordBroadcast();

	EDLPhase Phase = EDLPhase::Title;

	UPROPERTY()
	TObjectPtr<ADLCinematic> Cinematic;

	void StartNight();             // "Begin the case": the opening, or straight in if it's skipped
	void BeginCase();              // the opening ended or was skipped
	void EndScene();               // a chapter's opening shot ended or was skipped
	void Reload(const TCHAR* Options); // "" title, "skipmenu" from the start, "continue" from the save

	bool IsCaseOpen() const { return State == ECaseState::Playing; }
	bool IsPlaying() const { return IsCaseOpen() && Phase == EDLPhase::Playing; }
	void CollectClue(FName Id);
	bool TakeSupply(int32 Index);
	bool SolveCipher(FName Card, int32 Shift); // true once the letters make sense
	bool Deduce(FName A, FName B);
	bool UseItem(FName Id);
	void Ride(const FVector2D& To, const FString& Name);
	void Accuse(FName SuspectId, const FString& Name);
	void AddHeat(float Amount) { Heat.Add(Amount); }
	void ReportSeen() { bSeenThisFrame = true; }
	void ShowMessage(const FString& Text, float Seconds = 6.f);
	void EndCase(bool bSolved, const FString& Reason);

	// Conversations. After the lines, Locke chooses how to go on (DLStory::Asks).
	void StartTalk(ASuspect* With);
	const struct FDLTalk* CatchableLie(FName Who) const; // the lie talk Locke can break with Who now, if any
	void NextLine();
	FString TalkSpeaker() const;
	FString TalkText() const;
	bool IsChoosing() const { return bChoosing; }
	TArray<FDLChoice> Choices() const;
	int32 Choice = 0;
	void MoveChoice(int32 By);
	void Choose();
	FString Ending(bool bConfessed) const; // the arrest or the confession, with what Locke told Inez

	static bool HasSave();
	static void DeleteSave();
	void Save() const;

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Populate();               // whoever and whatever this chapter adds to the city
	void AdvanceChapter();
	float SayLine(const FString& Key, FName Who, const TCHAR* Text) const; // its length
	void PlayLine();
	void FinishTalk();
	bool Restore();
	void GiveControl(bool bGive);
	APawn* Detective() const;

	const FDLTalk* Talk = nullptr;
	const FDLAsk* Asked = nullptr;  // what Locke chose, once he has
	bool bChoosing = false;
	struct FSpoken { const TCHAR* Who; const TCHAR* Text; FString Key; };
	TArray<FSpoken> Spoken;          // playing now: the talk's lines, then Locke's choice and the reply
	int32 TalkLine = 0;
	TWeakObjectPtr<ASuspect> TalkWith;

	bool bSeenThisFrame = false, bSeenLastFrame = false;
	float AdvanceIn = -1.f;        // seconds until the next chapter, once this one is done
	float AirLeft = 0.f, NextAir = 8.f;
	int32 OnAir = INDEX_NONE, LastTape = INDEX_NONE;
};
