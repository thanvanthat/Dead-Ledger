#include "DLGameMode.h"
#include "DLTail.h"
#include "DLCar.h"
#include "DLInterior.h"
#include "CabStand.h"
#include "Clue.h"
#include "Cop.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLHUD.h"
#include "DLIntro.h"
#include "DLPlayerController.h"
#include "DLSave.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "DLTraffic.h"
#include "DLWalker.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RadioReceiver.h"
#include "Suspect.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDeadLedger, Log, All);

ADLGameMode::ADLGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ADLCharacter::StaticClass();
	PlayerControllerClass = ADLPlayerController::StaticClass();
	HUDClass = ADLHUD::StaticClass();
}

static UDLAudio* Sound(const UObject* Context) { return UDLAudio::Get(Context); }

APawn* ADLGameMode::Detective() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? PC->GetPawn() : nullptr;
}

void ADLGameMode::GiveControl(bool bGive)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = Detective();
	if (!Pawn) return;
	if (bGive) Pawn->EnableInput(PC);
	else
	{
		Pawn->DisableInput(PC);
		if (Pawn->GetMovementComponent()) Pawn->GetMovementComponent()->StopMovementImmediately();
	}
}

// ---------------------------------------------------------------- start, save, reload

void ADLGameMode::StartPlay()
{
	for (const FDLItem& Item : DLStory::Items()) if (Item.Max == 1) Satchel.Add(Item.Id, 1, 1);
	Satchel.Add(TEXT("rounds"), 21, 49);
	Satchel.Add(TEXT("bandage"), 2, 5);
	Satchel.Add(TEXT("coffee"), 1, 5);

	Super::StartPlay();

	// The customize preview moves the camera while paused. Without this the renderer freezes its
	// temporal history on pause and TSR blends mismatched frames: the whole preview turns magenta.
	GetWorld()->bIsCameraMoveableWhenPaused = true;

	UDLSettings::Get().ApplyBrightness();
	Cinematic = GetWorld()->SpawnActor<ADLCinematic>();

	const bool bContinued = UGameplayStatics::HasOption(OptionsString, TEXT("continue")) && Restore();
	int32 Start = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("DLChapter="), Start)) Chapter = FMath::Clamp(Start, 1, DLStory::Chapters().Num()); // testing

	for (const FDLPlace& Stand : DLStory::Cabs())
	{
		ACabStand* Cab = GetWorld()->SpawnActor<ACabStand>(FVector(Stand.At, 0.f), FRotator::ZeroRotator);
		Cab->DisplayName = Stand.Name;
	}
	GetWorld()->SpawnActor<ADLTraffic>(); // after the cabs: it keeps clear of them
	for (int32 i = 0; i < ADLWalker::Count; ++i) // people on the pavements; each finds itself a corner near the camera
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ADLWalker>(FVector(0.f, 0.f, 50000.f + i * 300.f), FRotator::ZeroRotator, Params);
	}
	for (const FVector2D& At : DLStory::Receivers()) GetWorld()->SpawnActor<ARadioReceiver>(FVector(At, 60.f), FRotator::ZeroRotator);
	for (const FVector2D& At : DLStory::Patrols())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		// The posts are on the streets' middle lines; stand on the pavement corner instead, out of the traffic.
		// (North-east: the harbour is south of the waterfront road.)
		GetWorld()->SpawnActor<ACop>(FVector(At + FVector2D(560.f, 560.f), 110.f), FRotator::ZeroRotator, Params);
	}
	GetWorld()->SpawnActor<ADLBuildings>(); // every street door opens
	GetWorld()->SpawnActor<ADLCar>(FVector(-2600.f, -190.f, 0.f), FRotator::ZeroRotator); // Locke's car, outside Precinct 9
	Populate();

	if (bContinued || UGameplayStatics::HasOption(OptionsString, TEXT("skipmenu")))
	{
		BeginCase();
		return;
	}

	// Title screen: the camera circles Main Street, the detective waits at the start.
	Phase = EDLPhase::Title;
	Cinematic->Orbit();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Cinematic);
	GiveControl(false);
	if (UDLAudio* Audio = Sound(this)) Audio->SetMusic(EDLMusic::Menu);
}

void ADLGameMode::StartNight()
{
	if (Phase != EDLPhase::Title) return;
	DeleteSave();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (UDLSettings::Get().Options.bSkipIntro || !PC)
	{
		BeginCase();
		return;
	}
	Phase = EDLPhase::Intro;
	Cinematic->PlayIntro(PC->GetPawn());
	PC->SetViewTarget(Cinematic);
	if (UDLAudio* Audio = Sound(this)) Audio->SetMusic(EDLMusic::Intro);
}

void ADLGameMode::BeginCase()
{
	const bool bFromIntro = Phase == EDLPhase::Intro;
	Phase = EDLPhase::Playing;
	GiveControl(true);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn()) PC->SetViewTargetWithBlend(Pawn, bFromIntro ? 1.2f : 0.f, VTBlend_EaseInOut, 2.f);
	}
	if (UDLAudio* Audio = Sound(this))
	{
		Audio->Hush(); // an opening cut short
		Audio->SetMusic(EDLMusic::Case);
	}
	ChapterCardUntil = GetWorld()->GetTimeSeconds() + 6.f;
	if (Chapter == 1) ShowMessage(TEXT("Dr. Ashby is waiting inside the Pier 9 warehouse. The yellow mark on the map is where the case goes next.\n"
		"V looks closer.   I opens your satchel.   Hold Tab for the wheel.   M is the map."), 14.f);
}

void ADLGameMode::Reload(const TCHAR* Options)
{
	const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

bool ADLGameMode::HasSave()
{
	const UDLSave* S = Cast<UDLSave>(UGameplayStatics::LoadGameFromSlot(UDLSave::Slot, 0));
	return S && S->SavedVersion == UDLSave::Version;
}

void ADLGameMode::DeleteSave() { UGameplayStatics::DeleteGameInSlot(UDLSave::Slot, 0); }

void ADLGameMode::Save() const
{
	const ADLCharacter* Who = Cast<ADLCharacter>(Detective());
	if (!Who || !IsCaseOpen() || Phase == EDLPhase::Title || Who->Health <= 0.f) return;
	UDLSave* S = NewObject<UDLSave>();
	S->SavedVersion = UDLSave::Version;
	S->Chapter = Chapter;
	S->Known = Known;
	S->Items = Satchel.Count;
	S->TakenSupplies = TakenSupplies.Array();
	S->Magazine = Who->Magazine;
	S->LastTape = LastTape;
	S->Health = FMath::Max(40.f, Who->Health);
	S->At = Who->GetActorLocation();
	S->Yaw = Who->GetControlRotation().Yaw;
	UGameplayStatics::AsyncSaveGameToSlot(S, UDLSave::Slot, 0);
}

bool ADLGameMode::Restore()
{
	const UDLSave* S = Cast<UDLSave>(UGameplayStatics::LoadGameFromSlot(UDLSave::Slot, 0));
	ADLCharacter* Who = Cast<ADLCharacter>(Detective());
	if (!S || S->SavedVersion != UDLSave::Version || !Who) return false;
	Chapter = FMath::Clamp(S->Chapter, 1, DLStory::Chapters().Num());
	Known = S->Known;
	Satchel.Count = S->Items;
	TakenSupplies.Append(S->TakenSupplies);
	Who->Magazine = S->Magazine;
	Who->Health = S->Health;
	LastTape = S->LastTape;
	Who->SetActorLocation(S->At, false, nullptr, ETeleportType::TeleportPhysics);
	Who->SetActorRotation(FRotator(0.f, S->Yaw, 0.f));
	if (AController* C = Who->GetController()) C->SetControlRotation(FRotator(0.f, S->Yaw, 0.f));

	// What each thing proves is in the story, not in the save.
	for (const FName& Id : Known)
	{
		if (const FDLClue* C = DLStory::Clue(Id)) Case.Collect(Id, C->Against, C->Weight);
		for (const FDLDeduction& D : DLStory::Deductions()) if (D.Id == Id) Case.Collect(Id, D.Against, D.Weight);
		for (const FDLTape& T : DLStory::Tapes()) if (T.Id == Id) Case.Collect(Id, T.Against, T.Weight);
	}
	Learn(NAME_None); // the save may have been made just before a chapter turned
	return true;
}

// ---------------------------------------------------------------- chapters

FString ADLGameMode::ChapterTitle() const { return DLStory::Chapters()[Chapter - 1].Title; }
FString ADLGameMode::Objective() const { return DLStory::Chapters()[Chapter - 1].Objective; }
FVector2D ADLGameMode::ObjectiveAt() const { return DLStory::Chapters()[Chapter - 1].At; }

void ADLGameMode::Populate()
{
	UWorld* World = GetWorld();
	TSet<FName> Here;
	TSet<int32> SuppliesHere;
	for (TActorIterator<AClue> It(World); It; ++It)
	{
		if (It->IsEvidence()) Here.Add(It->ClueId); else SuppliesHere.Add(It->Supply);
	}
	auto Lay = [World](FName Id, int32 Supply, const FVector2D& At)
	{
		const FTransform Where(FVector(At, Supply == INDEX_NONE ? 85.f : 45.f));
		AClue* Clue = World->SpawnActorDeferred<AClue>(AClue::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Clue->ClueId = Id;
		Clue->Supply = Supply;
		Clue->FinishSpawning(Where);
	};
	for (const FDLClue& C : DLStory::Clues())
	{
		if (!C.bSaid && C.Chapter <= Chapter && !Knows(C.Id) && !Here.Contains(C.Id)) Lay(C.Id, INDEX_NONE, C.At);
	}
	for (int32 i = 0; i < DLStory::Supplies().Num(); ++i)
	{
		if (!TakenSupplies.Contains(i) && !SuppliesHere.Contains(i)) Lay(NAME_None, i, DLStory::Supplies()[i].At);
	}

	// People move between chapters, always behind a cutscene.
	for (TActorIterator<ADLMark> It(World); It; ++It) It->Destroy(); // a tail ends with its chapter
	for (const FDLCast& Who : DLStory::Cast())
	{
		ASuspect* Actor = nullptr;
		for (TActorIterator<ASuspect> It(World); It; ++It) if (It->SuspectId == Who.Id) Actor = *It;
		const FDLPost* Post = DLStory::PostFor(Who, Chapter);
		if (!Post)
		{
			if (Actor) Actor->Destroy();
			continue;
		}
		const FTransform Where(FRotator(0.f, Post->Yaw, 0.f), FVector(Post->At, 92.f));
		if (Actor) Actor->SetActorLocationAndRotation(Where.GetLocation(), Where.GetRotation());
		if (Actor) { Actor->SetActorHiddenInGame(false); Actor->SetActorEnableCollision(true); } // back from a tail
		else
		{
			Actor = World->SpawnActorDeferred<ASuspect>(ASuspect::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Actor->SuspectId = Who.Id;
			Actor->DisplayName = Who.Name;
			Actor->Color = Who.Coat;
			Actor->bFemale = Who.bFemale;
			Actor->FinishSpawning(Where);
		}
		Actor->StandOnGround();
	}
}

void ADLGameMode::Learn(FName Id, FName Against, int32 Weight)
{
	if (Id != NAME_None)
	{
		if (Knows(Id)) return;
		Known.Add(Id);
		if (Against != NAME_None) Case.Collect(Id, Against, Weight);
		UE_LOG(LogDeadLedger, Log, TEXT("Learned %s"), *Id.ToString());
	}
	const FDLChapter& Now = DLStory::Chapters()[Chapter - 1];
	const bool bDone = Now.Needs.Num() > 0 && !Now.Needs.ContainsByPredicate([this](FName N) { return !Knows(N); });
	const UDLAudio* Audio = Sound(this);
	if (bDone && AdvanceIn < 0.f) AdvanceIn = FMath::Max(5.f, Audio ? Audio->SpeechLeft() + 1.5f : 0.f); // time to read and hear what you found
	if (Id != NAME_None) Save();
}

void ADLGameMode::AdvanceChapter()
{
	if (Chapter >= DLStory::Chapters().Num()) return;
	++Chapter;
	Phase = EDLPhase::Scene;
	MessageUntil = 0.f;
	GiveControl(false);
	Populate();
	const FDLChapter& Now = DLStory::Chapters()[Chapter - 1];
	Cinematic->PlayScene(Now);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Cinematic);
	if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Broadcast"));
	UE_LOG(LogDeadLedger, Log, TEXT("%s"), Now.Title);
}

void ADLGameMode::EndScene()
{
	if (Phase != EDLPhase::Scene) return;
	Phase = EDLPhase::Playing;
	GiveControl(true);
	Cinematic->Orbit();
	if (UDLAudio* Audio = Sound(this)) Audio->Hush();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(PC->GetPawn());
	ChapterCardUntil = GetWorld()->GetTimeSeconds() + 6.f;
	if (Chapter == 5)
		ShowMessage(TEXT("The Courier's early edition is on every corner: THE AUDITOR WAS ONE OF OURS, SAYS LT. COLE.\n"
			"Every cop has your face now. Don't let one look at you for long."), 9.f);
	if (Chapter == 6)
	{
		Heat.Add(FHeat::Max);
		if (UDLAudio* Audio = Sound(this)) Audio->Say(TEXT("dispatch"));
		ShowMessage(TEXT("Your radio crackles: \"All units, the detective is armed and unstable. Bring the detective in.\"\n"
			"Lose them first. No cab will stop for you until you do."), 9.f);
	}
	Learn(NAME_None); // you may already have everything this chapter asks for
	Save();
}

// ---------------------------------------------------------------- the night

void ADLGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Phase == EDLPhase::Intro && Cinematic && Cinematic->GetTime() >= ADLCinematic::IntroLength) BeginCase();
	if (Phase == EDLPhase::Scene && Cinematic && Cinematic->GetTime() >= Cinematic->GetSceneLength()) EndScene();
	if (IsPlaying())
	{
		Heat.Tick(DeltaSeconds, bSeenThisFrame, /*bRecognised*/ Chapter >= 5); // from chapter 5 your face is in the paper

		// The Night Caller, from chapter 3.
		if (IsOnAir())
		{
			AirLeft -= DeltaSeconds;
			if (AirLeft <= 0.f)
			{
				OnAir = INDEX_NONE;
				NextAir = Knows(DLStory::Tapes()[0].Id) ? 75.f : 15.f; // the story waits for the first one
			}
		}
		else if ((NextAir -= DeltaSeconds) <= 0.f)
		{
			NextAir = 5.f;
			TArray<int32> Needs;
			TArray<bool> Got;
			for (const FDLTape& T : DLStory::Tapes()) { Needs.Add(T.Chapter); Got.Add(Knows(T.Id)); }
			OnAir = Got[0] ? NextTape(Needs, Got, Chapter, LastTape) : Chapter >= Needs[0] ? 0 : INDEX_NONE;
			if (IsOnAir())
			{
				LastTape = OnAir;
				AirLeft = DLStory::TapeLength;
				if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Broadcast"));
				ShowMessage(TEXT("Static floods the harbour band: 91.4 MHz. The Night Caller is on.\nGet to a radio box before it cuts out."), 6.f);
			}
		}

		if (AdvanceIn >= 0.f && (AdvanceIn -= DeltaSeconds) < 0.f)
		{
			AdvanceIn = -1.f;
			AdvanceChapter();
		}
	}
	bSeenLastFrame = bSeenThisFrame;
	bSeenThisFrame = false;
}

bool ADLGameMode::HasRecordedCurrent() const { return IsOnAir() && Knows(DLStory::Tapes()[OnAir].Id); }

void ADLGameMode::RecordBroadcast()
{
	if (!IsPlaying() || !IsOnAir() || HasRecordedCurrent()) return;
	const FDLTape& Tape = DLStory::Tapes()[OnAir];
	float Seconds = 0.f;
	if (UDLAudio* Audio = Sound(this))
	{
		Audio->Ui(TEXT("SFX_Record"));
		Seconds = Audio->Say(Tape.Id.ToString());
	}
	ShowMessage(FString::Printf(TEXT("RECORDED: %s\n%s"), Tape.Name, Tape.Text), FMath::Max(14.f, Seconds + 2.f));
	Learn(Tape.Id, Tape.Against, Tape.Weight);
}

void ADLGameMode::ShowMessage(const FString& Text, float Seconds)
{
	Message = Text;
	MessageUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

// ---------------------------------------------------------------- evidence and the satchel

void ADLGameMode::CollectClue(FName Id)
{
	const FDLClue* C = DLStory::Clue(Id);
	if (!IsPlaying() || !C || Knows(Id)) return;
	if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Clue"));
	ShowMessage(FString::Printf(TEXT("EVIDENCE: %s\n%s"), C->Name, C->Text), 10.f);
	Learn(Id, C->Against, C->Weight);
}

bool ADLGameMode::TakeSupply(int32 Index)
{
	const FDLSupply& Def = DLStory::Supplies()[Index];
	const FDLItem* Item = DLStory::Item(Def.Item);
	if (Satchel.Add(Def.Item, Def.Count, Item->Max) == 0)
	{
		ShowMessage(FString::Printf(TEXT("You can't carry any more: %s."), Item->Name), 3.f);
		return false;
	}
	TakenSupplies.Add(Index);
	if (UDLAudio* Audio = Sound(this)) Audio->Ui(TEXT("UI_Accept"));
	ShowMessage(FString::Printf(TEXT("%s  (%d)\n%s"), Item->Name, Satchel.Num(Def.Item), Item->Text), 4.f);
	Save();
	return true;
}

bool ADLGameMode::SolveCipher(FName Card, int32 Shift)
{
	for (const FDLCipher& C : DLStory::Ciphers())
	{
		if (C.Card != Card || Knows(C.Id) || Shift != C.Shift) continue;
		if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Clue"));
		ShowMessage(FString::Printf(TEXT("DECODED\n%s"), C.Plain), 10.f);
		Learn(C.Id);
		return true;
	}
	return false;
}

bool ADLGameMode::Deduce(FName A, FName B)
{
	const FDLDeduction* D = DLStory::Deduce(A, B);
	if (!D || Knows(D->Id) || !Knows(A) || !Knows(B)) return false;
	if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Clue"));
	ShowMessage(FString::Printf(TEXT("DEDUCTION: %s\n%s"), D->Name, D->Text), 10.f);
	Learn(D->Id, D->Against, D->Weight);
	return true;
}

bool ADLGameMode::UseItem(FName Id)
{
	ADLCharacter* Who = Cast<ADLCharacter>(Detective());
	if (!Who || !IsPlaying() || Satchel.Num(Id) == 0) return false;
	auto Say = [this](const TCHAR* Text) { ShowMessage(Text, 3.f); return false; };
	if (Id == TEXT("pistol")) Who->SetArmed(true);
	else if (Id == TEXT("fists")) Who->SetArmed(false);
	else if (Id == TEXT("lantern")) Who->ToggleTorch();
	else if (Id == TEXT("lens")) Who->UseLens();
	else if (Id == TEXT("bandage"))
	{
		if (Who->Health >= 100.f) return Say(TEXT("You aren't hurt."));
		Satchel.Take(Id);
		Who->Health = FMath::Min(100.f, Who->Health + 50.f);
		Who->Consume();
	}
	else if (Id == TEXT("coffee"))
	{
		Satchel.Take(Id);
		Who->Boost(30.f);
		Who->Consume();
	}
	else if (Id == TEXT("notes"))
	{
		if (Heat.Value < 1.f) return Say(TEXT("Nobody is looking for you. Keep your money."));
		if (bSeenLastFrame) return Say(TEXT("Not while a cop is watching."));
		Satchel.Take(Id);
		Heat.Add(-35.f);
		ShowMessage(TEXT("A folded note changes hands. Somebody remembers you going the other way."), 4.f);
	}
	else return false;
	if (UDLAudio* Audio = Sound(this)) Audio->Ui(TEXT("UI_Accept"));
	return true;
}

void ADLGameMode::Ride(const FVector2D& To, const FString& Name)
{
	APawn* Pawn = Detective();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!IsPlaying() || !Pawn || Heat.IsWanted()) return;
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black, false, false);
	// Out on the pavement side of the cab.
	Pawn->SetActorLocation(FVector(To.X, To.Y - 320.f, 130.f), false, nullptr, ETeleportType::TeleportPhysics);
	Pawn->SetActorRotation(FRotator::ZeroRotator); // looking along the street, so the camera isn't in a wall
	PC->SetControlRotation(FRotator(-5.f, 0.f, 0.f));
	ShowMessage(Name, 4.f);
	Save();
}

// ---------------------------------------------------------------- conversations

void ADLGameMode::StartTalk(ASuspect* With)
{
	const FDLTalk* Next = With ? DLStory::TalkFor(With->SuspectId, Chapter) : nullptr;
	const FDLTalk* Lie = With ? CatchableLie(With->SuspectId) : nullptr;
	if (Lie) Next = Lie; // a lie Locke can break comes first, even past a shut mouth
	if (!IsPlaying() || !Next) return;
	if (!Lie && Knows(*FString::Printf(TEXT("shut_%s_%d"), *With->SuspectId.ToString(), Chapter))) // asked the wrong way this chapter
	{
		ShowMessage(FString::Printf(TEXT("%s has nothing more to say to you for now."), *With->DisplayName), 4.f);
		return;
	}
	if (Knows(Next->Id)) // said already: just the last thing they said
	{
		for (int32 i = Next->Lines.Num() - 1; i >= 0; --i)
		{
			if (FName(Next->Lines[i].Who) != With->SuspectId) continue;
			const float Seconds = SayLine(FString::Printf(TEXT("%s_%d"), *Next->Id.ToString(), i), With->SuspectId, Next->Lines[i].Text);
			With->Speak(Seconds);
			ShowMessage(FString::Printf(TEXT("%s: \"%s\""), *With->DisplayName, Next->Lines[i].Text), FMath::Max(5.f, Seconds + 1.f));
			break;
		}
		return;
	}
	Talk = Next;
	TalkWith = With;
	TalkLine = 0;
	Asked = nullptr;
	bChoosing = false;
	Spoken.Reset();
	for (int32 i = 0; i < Next->Lines.Num(); ++i) Spoken.Add({ Next->Lines[i].Who, Next->Lines[i].Text, FString::Printf(TEXT("%s_%d"), *Next->Id.ToString(), i) });
	Phase = EDLPhase::Talk;
	MessageUntil = 0.f;
	GiveControl(false);
	if (APawn* Pawn = Detective())
	{
		const FRotator Face(0.f, (With->GetActorLocation() - Pawn->GetActorLocation()).Rotation().Yaw, 0.f);
		Pawn->SetActorRotation(Face);
		With->SetActorRotation(FRotator(0.f, Face.Yaw + 180.f, 0.f));
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Cinematic);
	PlayLine();
}

const FDLTalk* ADLGameMode::CatchableLie(FName Who) const
{
	for (const FDLLie& L : DLStory::Lies())
	{
		const FDLTalk* K = DLStory::Talks().FindByPredicate([&L](const FDLTalk& X) { return X.Id == L.Talk; });
		const TArray<const FDLAsk*> Catch = DLStory::AsksFor(L.Talk);
		if (K && K->With == Who && Catch.Num() && !Knows(L.Talk) && Knows(Catch[0]->Shows)
			&& L.Heard.ContainsByPredicate([this](FName H) { return Knows(H); })) return K;
	}
	return nullptr;
}

float ADLGameMode::SayLine(const FString& Key, FName Who, const TCHAR* Text) const
{
	// Locke has two voices, one for each body you can pick.
	const bool bSlim = Who == TEXT("locke") && UDLSettings::Get().Options.BodyType == 1;
	UDLAudio* Audio = Sound(this);
	const float Seconds = Audio ? Audio->Say(bSlim ? Key + TEXT("_slim") : Key) : 0.f;
	return Seconds > 0.f ? Seconds : FMath::Clamp(FCString::Strlen(Text) / 15.f, 1.5f, 9.f); // about speaking speed
}

void ADLGameMode::PlayLine()
{
	const FSpoken& L = Spoken[TalkLine];
	const bool bLocke = FName(L.Who) == TEXT("locke");
	ADLCharacter* Who = Cast<ADLCharacter>(Detective());
	if (!Who || !TalkWith.IsValid()) return;
	const float Seconds = SayLine(L.Key, FName(L.Who), L.Text);
	if (bLocke) Who->Speak(Seconds);
	else TalkWith->Speak(Seconds);
	Cinematic->FrameTalk(bLocke ? (AActor*)Who : TalkWith.Get(), bLocke ? TalkWith.Get() : (AActor*)Who);
}

void ADLGameMode::NextLine()
{
	if (Phase != EDLPhase::Talk || bChoosing) return;
	if (Talk && TalkWith.IsValid() && ++TalkLine < Spoken.Num())
	{
		PlayLine();
		return;
	}
	if (Talk && TalkWith.IsValid() && !Asked && DLStory::AsksFor(Talk->Id).Num() > 0)
	{
		bChoosing = true;
		Choice = -1;
		MoveChoice(1); // the first one Locke can say
		return;
	}
	FinishTalk();
}

TArray<FDLChoice> ADLGameMode::Choices() const
{
	TArray<FDLChoice> Out;
	if (!Talk) return Out;
	for (const FDLAsk* A : DLStory::AsksFor(Talk->Id))
	{
		const bool bOpen = A->Shows.IsNone() || Knows(A->Shows);
		const FDLClue* Shown = DLStory::Clue(A->Shows);
		const FString Text = bOpen ? FString(A->Say) : FString::Printf(TEXT("(you'd need: %s)"), Shown ? Shown->Name : TEXT("evidence"));
		const FString Label = DLStory::AskLabel(A->Kind);
		Out.Add({ Label.IsEmpty() ? Text : Label + TEXT(":  ") + Text, bOpen });
	}
	return Out;
}

void ADLGameMode::MoveChoice(int32 By)
{
	const TArray<FDLChoice> All = Choices();
	for (int32 Step = 0; Step < All.Num(); ++Step)
	{
		Choice = ((Choice + By) % All.Num() + All.Num()) % All.Num();
		if (All[Choice].bOpen) return;
	}
}

void ADLGameMode::Choose()
{
	if (!bChoosing || !Talk || !TalkWith.IsValid()) return;
	const TArray<const FDLAsk*> Options = DLStory::AsksFor(Talk->Id);
	if (!Options.IsValidIndex(Choice) || !Choices()[Choice].bOpen) return;
	bChoosing = false;
	Asked = Options[Choice];
	const FString Key = FString::Printf(TEXT("%s_ask%d"), *Talk->Id.ToString(), Choice);
	Spoken.Reset();
	Spoken.Add({ TEXT("locke"), Asked->Say, Key + TEXT("_0") });
	for (int32 i = 0; i < Asked->Reply.Num(); ++i) Spoken.Add({ Asked->Reply[i].Who, Asked->Reply[i].Text, FString::Printf(TEXT("%s_%d"), *Key, i + 1) });
	TalkLine = 0;
	PlayLine();
}

void ADLGameMode::FinishTalk()
{
	Phase = EDLPhase::Playing;
	GiveControl(true);
	Cinematic->Orbit();
	if (UDLAudio* Audio = Sound(this)) Audio->Hush();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(PC->GetPawn());
	const FDLTalk* Done = Talk;
	const FDLAsk* A = Asked;
	const ASuspect* With = TalkWith.Get();
	Talk = nullptr;
	Asked = nullptr;
	bChoosing = false;
	if (!Done) return;
	if (With && With->SuspectId == TEXT("ashby") && Chapter == 2 && !Knows(TEXT("ashby_tail")))
	{
		// He tips his hat and goes. Follow him without being seen and Locke finds out where.
		if (ADLMark::Start(GetWorld(), With->SuspectId, With->GetActorLocation(), FVector2D(-10000.f, 8500.f), TEXT("ashby_tail")))
			ShowMessage(TEXT("Ashby tips his hat and walks off into the dark.\nTAIL HIM: keep your distance, stay among people, and don't be in his sight when he looks back."), 10.f);
	}
	if (A) Learn(*FString::Printf(TEXT("%s_%d"), *Done->Id.ToString(), DLStory::AsksFor(Done->Id).IndexOfByKey(A))); // the story remembers what Locke said
	if (With && DLStory::LieIn(Done->Id)) Known.Remove(*FString::Printf(TEXT("shut_%s_%d"), *With->SuspectId.ToString(), Chapter)); // caught out, they talk again
	if (A && A->Gives == TEXT("confess"))
	{
		Learn(Done->Id);
		EndCase(true, Ending(true));
		return;
	}
	if (const FDLClue* Slip = A ? DLStory::Clue(A->Gives) : nullptr)
	{
		if (UDLAudio* Audio = Sound(this)) Audio->Stinger(TEXT("STG_Clue"));
		ShowMessage(FString::Printf(TEXT("NOTED: %s\n%s"), Slip->Name, Slip->Text), 10.f);
		Learn(Slip->Id, Slip->Against, Slip->Weight);
	}
	else if (A && A->bShut && With)
	{
		Learn(*FString::Printf(TEXT("shut_%s_%d"), *With->SuspectId.ToString(), Chapter));
		ShowMessage(FString::Printf(TEXT("Wrong way in. %s has nothing more to say to you for now."), *With->DisplayName), 6.f);
	}
	if (Done->Id == TEXT("talk_ashby_7"))
		ShowMessage(TEXT("Arrest Dr. Ashby (F), or use the gun and balance the book.\nAn arrest needs three pieces of evidence. Two clues together can make one: open your satchel (I)."), 14.f);
	Learn(Done->Id);
}

FString ADLGameMode::TalkSpeaker() const
{
	if (!Talk || !Spoken.IsValidIndex(TalkLine)) return FString();
	const FName Who(Spoken[TalkLine].Who);
	const FDLCast* C = DLStory::Cast().FindByPredicate([Who](const FDLCast& X) { return X.Id == Who; });
	return C ? C->Name : TEXT("Rowan Locke");
}

FString ADLGameMode::TalkText() const
{
	return Talk && Spoken.IsValidIndex(TalkLine) ? Spoken[TalkLine].Text : FString();
}

// ---------------------------------------------------------------- endings

void ADLGameMode::Accuse(FName SuspectId, const FString& Name)
{
	if (!IsPlaying()) return;
	switch (Case.Accuse(SuspectId, KillerId))
	{
	case EAccuseResult::NeedMoreEvidence:
		if (UDLAudio* Audio = Sound(this)) Audio->Say(TEXT("nothing_") + SuspectId.ToString());
		ShowMessage(FString::Printf(TEXT("%s smiles. \"You've got nothing, Detective.\"\n(Not enough evidence for an arrest.)"), *Name));
		break;
	case EAccuseResult::Wrong:
		EndCase(false, FString::Printf(TEXT("You arrested %s.\nAt dawn a white card comes to your door, ruled twice in red. The seventh account is closed."), *Name));
		break;
	case EAccuseResult::Solved:
		EndCase(true, Ending(false));
		break;
	}
}

FString ADLGameMode::Ending(bool bConfessed) const
{
	// What Locke told Inez on Gaslight Row comes back at the prison gate.
	const int32 Answer = Knows(TEXT("talk_inez_3_0")) ? 0 : Knows(TEXT("talk_inez_3_1")) ? 1 : 2;
	if (bConfessed)
	{
		static const TCHAR* Inez[] = { TEXT("Every Sunday after that, Inez writes to Locke in prison."), TEXT("Inez sends Locke one letter. It says thank you, and nothing else."), TEXT("Inez never writes. Locke doesn't blame her.") };
		return FString::Printf(TEXT("At seven Rowan Locke walks into Precinct 9 and writes it out longhand: the nineteen hours, the confession, the name under Tomas's. With Cole's tape it is enough.\n"
			"Tomas Reyes walks out on a Sunday. %s\n"
			"Dr. Julian Ashby is never charged. The cards stop coming. Somewhere a book has its last page filled in, in a neat hand."), Inez[Answer]);
	}
	static const TCHAR* Inez[] = { TEXT("She crosses the road to shake Locke's hand."), TEXT("She looks at Locke a long time, and says nothing."), TEXT("She doesn't look at Locke at all.") };
	return FString::Printf(TEXT("Dr. Julian Ashby is led away in irons, with the last page of the book still blank.\n"
		"He talks. He has always wanted somebody to read it. Tomas Reyes walks out on a Sunday, and his sister is at the gate. %s\n"
		"At the hearing Rowan Locke is asked whose name is under Tomas's on the confession. \"Mine,\" says Locke, and begins to pay."), Inez[Answer]);
}

void ADLGameMode::EndCase(bool bSolved, const FString& Reason)
{
	if (!IsPlaying()) return;
	State = bSolved ? ECaseState::Solved : ECaseState::Failed;
	EndReason = Reason;
	UE_LOG(LogDeadLedger, Log, TEXT("%s: %s"), bSolved ? TEXT("Solved") : TEXT("Failed"), *Reason);

	APawn* Pawn = Detective();
	if (UDLAudio* Audio = Sound(this))
	{
		Audio->Hush();
		Audio->SetMusic(EDLMusic::None);
		Audio->Stinger(bSolved ? TEXT("STG_Solved") : TEXT("STG_Failed"));
		if (bSolved && Pawn) Audio->Sfx(TEXT("SFX_Cuffs"), Pawn->GetActorLocation());
	}
	GiveControl(false);

	FTimerHandle Restart;
	GetWorldTimerManager().SetTimer(Restart, FTimerDelegate::CreateWeakLambda(this, [this, bSolved]
	{
		if (bSolved) DeleteSave();
		Reload(bSolved ? TEXT("") : HasSave() ? TEXT("continue") : TEXT("skipmenu")); // a failed case goes back to the last thing you found
	}), bSolved ? 20.f : 8.f, false);
}
