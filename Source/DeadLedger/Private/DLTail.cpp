#include "DLTail.h"
#include "AIController.h"
#include "DLAudio.h"
#include "DLCar.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLMannequin.h"
#include "DLStory.h"
#include "DLStyle.h"
#include "DLTraffic.h"
#include "DLWalker.h"
#include "EngineUtils.h"
#include "Suspect.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// The pavement corner nearest P (one with a way on from it).
	void NearestCorner(const FVector2D& P, int32& Node, FVector2D& Quad)
	{
		float Best = TNumericLimits<float>::Max();
		for (int32 i = 0; i < DLStory::RoadNodes().Num(); ++i)
			for (const FVector2D Q : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
			{
				const float D = FVector2D::DistSquared(P, ADLWalker::CornerAt(i, Q));
				if (D < Best && !ADLWalker::LegsFrom(i, Q).IsEmpty()) { Best = D; Node = i; Quad = Q; }
			}
	}
}

ADLMark::ADLMark()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::Spawned;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxWalkSpeed = Pace;
	Move->bUseRVOAvoidance = true;
	DLMannequin::SetupBody(GetMesh(), DLMannequin::EOutfit::CoatBroad, 92.f);
}

float ADLMark::Notice(float Dist, float Facing, bool bLookingBack, bool bHurrying, int32 Crowd, bool bInCar)
{
	if (!bInCar && Dist < 200.f) return bHurrying ? 0.8f : 0.25f; // on his heels: he hears you
	if (Dist > 3000.f || Facing < (bLookingBack ? 0.17f : 0.5f)) return 0.f; // out of his sight (looking back: a wide sweep)
	float Rate = FMath::GetMappedRangeValueClamped(FVector2f(300.f, 3000.f), FVector2f(0.6f, 0.05f), Dist);
	if (bLookingBack) Rate *= 1.5f;
	if (bHurrying) Rate *= 2.f;
	if (bInCar) Rate *= 0.4f;
	return Rate / (1.f + Crowd); // one face among many
}

ADLMark* ADLMark::Active(const UWorld* World)
{
	for (TActorIterator<ADLMark> It(World); It; ++It)
		if (It->State != EState::Gone) return *It;
	return nullptr;
}

ADLMark* ADLMark::Start(UWorld* World, FName Who, const FVector& At, const FVector2D& To, FName Clue)
{
	const FDLCast* Role = DLStory::Cast().FindByPredicate([Who](const FDLCast& C) { return C.Id == Who; });
	if (!World || !Role || Active(World)) return nullptr;
	int32 FromNode = 0, ToNode = 0;
	FVector2D FromQ, ToQ;
	NearestCorner(FVector2D(At), FromNode, FromQ);
	NearestCorner(To, ToNode, ToQ);
	const TArray<ADLWalker::FLeg> Legs = ADLWalker::Path(FromNode, FromQ, ToNode, ToQ);
	if (Legs.IsEmpty()) { UE_LOG(LogTemp, Warning, TEXT("No way on foot for %s to tail"), *Who.ToString()); return nullptr; }

	const FTransform Where(FRotator::ZeroRotator, At);
	ADLMark* Mark = World->SpawnActorDeferred<ADLMark>(ADLMark::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Mark->Who = Who;
	Mark->Clue = Clue;
	Mark->Name = Role->Name;
	Mark->Way = { ADLWalker::CornerAt(FromNode, FromQ) };
	Mark->CrossFrom = { false };
	for (const ADLWalker::FLeg& L : Legs)
		for (int32 i = 0; i < L.Way.Num(); ++i) { Mark->Way.Add(L.Way[i]); Mark->CrossFrom.Add(L.bCross && i == 0); }
	Mark->NextLook = 8.f;
	Mark->FinishSpawning(Where);
	DLPaint(Mark->GetMesh(), Role->Coat * 0.3f, TEXT("Paint Tint"));
	FString Head = Who.ToString();
	Head[0] = FChar::ToUpper(Head[0]);
	DLMannequin::WearHead(Mark->GetMesh(), Head);
	// The one standing at his post steps out of the scene while this one walks.
	for (TActorIterator<ASuspect> It(World); It; ++It)
		if (It->SuspectId == Who) { It->SetActorHiddenInGame(true); It->SetActorEnableCollision(false); }
	return Mark;
}

void ADLMark::Finish(bool bWon)
{
	State = EState::Gone;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetLifeSpan(1.f);
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM) return;
	if (bWon)
	{
		const FDLClue* C = DLStory::Clue(Clue);
		if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Stinger(TEXT("STG_Clue"));
		if (C) GM->ShowMessage(FString::Printf(TEXT("NOTED: %s\n%s"), C->Name, C->Text), 10.f);
		GM->Learn(Clue, C ? C->Against : NAME_None, C ? C->Weight : 0);
		return; // he's indoors for the rest of the chapter
	}
	GM->ShowMessage(Wary >= 1.f ? FString::Printf(TEXT("%s made you, and he's gone. Talk to him again and he may lead you there yet."), *Name)
		: FString::Printf(TEXT("You've lost %s. Talk to him again and try once more."), *Name), 7.f);
	for (TActorIterator<ASuspect> It(GetWorld()); It; ++It)
		if (It->SuspectId == Who) { It->SetActorHiddenInGame(false); It->SetActorEnableCollision(true); } // back at his post
}

void ADLMark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	const ADLCharacter* Locke = Cast<ADLCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (State == EState::Gone || !Locke || (GM && !GM->IsPlaying())) return;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector2D Me(GetActorLocation());
	const float Moved = FVector2D::Distance(Me, LastAt) / FMath::Max(DeltaSeconds, 1.e-3f);
	LastAt = Me;
	const ADLCar* Car = Locke->GetCar();
	const FVector Him = Car ? Car->GetActorLocation() : Locke->GetActorLocation();
	const float Dist = FVector2D::Distance(Me, FVector2D(Him));

	if (Way.IsEmpty()) { Finish(State == EState::Walking); return; } // at the door: in he goes
	if (State == EState::Walking)
	{
		// Every so often he stops and looks back the way he came.
		if (LookFor > 0.f)
		{
			LookFor -= DeltaSeconds;
			const FVector2D Back = Me - Way[0];
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Back.Y, Back.X)), 0.f), DeltaSeconds, 220.f));
		}
		else if ((NextLook -= DeltaSeconds) <= 0.f)
		{
			LookFor = 2.5f;
			NextLook = FMath::FRandRange(11.f, 19.f);
		}
		bLookingBack = LookFor > 0.f;

		// Does he see Locke?
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DLMark), false, this);
		Q.AddIgnoredActor(Locke);
		if (Car) Q.AddIgnoredActor(Car);
		const bool bClear = !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0, 0, 60), Him + FVector(0, 0, 60), ECC_Visibility, Q);
		int32 Crowd = 0;
		for (TActorIterator<ADLWalker> It(GetWorld()); It; ++It)
			if (!It->IsHidden() && FVector::Dist2D(It->GetActorLocation(), Him) < 300.f) ++Crowd;
		const float Facing = FVector2D(GetActorForwardVector()).GetSafeNormal() | (FVector2D(Him) - Me).GetSafeNormal();
		const bool bHurrying = Locke->IsAiming() || (!Car && Locke->GetVelocity().Size2D() > 320.f) || (Car && Car->GetVelocity().Size2D() > 1200.f);
		const float Rate = bClear || Dist < 200.f ? Notice(Dist, Facing, bLookingBack, bHurrying, Crowd, Car != nullptr) : 0.f;
		Wary = FMath::Clamp(Wary + (Rate > 0.f ? Rate : -0.05f) * DeltaSeconds, 0.f, 1.f);
		Behind = Dist > LoseAt ? Behind + DeltaSeconds : 0.f;
		if (Behind > LoseAfter) { Finish(false); return; }
		if (Wary >= 1.f)
		{
			State = EState::Bolting;
			LookFor = 0.f;
			bLookingBack = false;
			NextLook = 7.f; // bolting for this long
			DLMannequin::Flinch(GetMesh());
			if (GM) GM->ShowMessage(FString::Printf(TEXT("%s has seen you. He's running."), *Name), 4.f);
		}
		if (bLookingBack) return;
	}
	else if ((NextLook -= DeltaSeconds) <= 0.f && (!WasRecentlyRendered(0.5f) || NextLook < -6.f)) { Finish(false); return; }

	// On along his way: over the road only when it's clear, round whatever's in the way.
	Move->MaxWalkSpeed = State == EState::Bolting ? 430.f : Pace;
	if (FVector2D::Distance(Me, Way[0]) < 45.f)
	{
		if (CrossFrom[0] && Way.Num() > 1 && State == EState::Walking)
		{
			TArray<FDLMover> Cars;
			for (TActorIterator<ADLTraffic> It(GetWorld()); It; ++It) It->Movers(Cars);
			if (!ADLWalker::ClearToCross(Way[0], Way[1], Cars, Pace * 1.4f) && (Waiting += DeltaSeconds) < 10.f) return;
		}
		Waiting = 0.f;
		Way.RemoveAt(0);
		CrossFrom.RemoveAt(0);
		return;
	}
	FVector2D Dir = (Way[0] - Me).GetSafeNormal();
	if (Around > 0.f) { Around -= DeltaSeconds; Dir = (Dir * 0.3f + FVector2D(-Dir.Y, Dir.X) * Side).GetSafeNormal(); }
	AddMovementInput(FVector(Dir, 0.f));
	Stuck = Moved < 20.f ? Stuck + DeltaSeconds : 0.f;
	if (Stuck > 0.4f && Around <= 0.f) { Around = 0.9f; Side = -Side; }
	if (Stuck > 5.f && !WasRecentlyRendered(1.f)) { SetActorLocation(FVector(Way[0], GetActorLocation().Z)); Stuck = 0.f; } // wedged where nobody's looking
}
