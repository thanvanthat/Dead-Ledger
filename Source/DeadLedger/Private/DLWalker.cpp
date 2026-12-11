#include "DLWalker.h"
#include "AIController.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLMannequin.h"
#include "DLStory.h"
#include "DLStyle.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// The last fright in the street (one world at a time is all the game runs).
	struct FAlarmNote { TWeakObjectPtr<UWorld> World; FVector2D At = FVector2D::ZeroVector; float Reach = 0.f; double Time = -1.0; } GAlarm;

	FVector2D NodeAt(int32 i) { return FVector2D(DLStory::RoadNodes()[i]); }
	int32 QuadIndex(const FVector2D& Q) { return (Q.X > 0.f ? 1 : 0) + (Q.Y > 0.f ? 2 : 0); }
	FVector2D QuadOf(int32 i) { return FVector2D(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f); }

	// The crossing next along that way from a node, or INDEX_NONE. Only the city's square grid has pavements laid out
	// like this (not the shore road, nor the causeway).
	int32 StreetFrom(int32 Of, const FVector2D& Way)
	{
		for (const int32 Other : DLStory::RoadLinks()[Of])
			if (((NodeAt(Other) - NodeAt(Of)).GetSafeNormal() | Way) > 0.999f) return Other;
		return INDEX_NONE;
	}

	float LegCost(const FVector2D& Start, const ADLWalker::FLeg& L)
	{
		float Cost = L.bCross ? 800.f : 0.f; // stay on this side unless the way needs the other
		FVector2D P = Start;
		for (const FVector2D& W : L.Way) { Cost += FVector2D::Distance(P, W); P = W; }
		return Cost;
	}

	// Shortest ways round the pavements from one corner to all the others. State = node * 4 + quad.
	void Reach(int32 Node, const FVector2D& Quad, TArray<float>& Dist, TArray<int32>& Prev)
	{
		const int32 N = DLStory::RoadNodes().Num() * 4;
		Dist.Init(TNumericLimits<float>::Max(), N);
		Prev.Init(INDEX_NONE, N);
		TArray<bool> Done;
		Done.Init(false, N);
		Dist[Node * 4 + QuadIndex(Quad)] = 0.f;
		// ponytail: O(n^2) Dijkstra over a few hundred corners, run once per walk; a heap if the city grows a lot.
		for (;;)
		{
			int32 S = INDEX_NONE;
			for (int32 i = 0; i < N; ++i)
				if (!Done[i] && Dist[i] < TNumericLimits<float>::Max() && (S == INDEX_NONE || Dist[i] < Dist[S])) S = i;
			if (S == INDEX_NONE) return;
			Done[S] = true;
			const FVector2D Start = ADLWalker::CornerAt(S / 4, QuadOf(S % 4));
			for (const ADLWalker::FLeg& L : ADLWalker::LegsFrom(S / 4, QuadOf(S % 4)))
			{
				const int32 T = L.To * 4 + QuadIndex(L.Q);
				const float D = Dist[S] + LegCost(Start, L);
				if (D < Dist[T]) { Dist[T] = D; Prev[T] = S; }
			}
		}
	}

	TArray<ADLWalker::FLeg> Rebuild(const TArray<int32>& Prev, int32 Target)
	{
		TArray<int32> States;
		for (int32 S = Target; S != INDEX_NONE; S = Prev[S]) States.Insert(S, 0);
		TArray<ADLWalker::FLeg> Out;
		for (int32 i = 1; i < States.Num(); ++i)
			for (const ADLWalker::FLeg& L : ADLWalker::LegsFrom(States[i - 1] / 4, QuadOf(States[i - 1] % 4)))
				if (L.To * 4 + QuadIndex(L.Q) == States[i]) { Out.Add(L); break; }
		return Out;
	}
}

ADLWalker::ADLWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AAIController::StaticClass(); // something to take the move input
	AutoPossessAI = EAutoPossessAI::Spawned;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxWalkSpeed = Pace;
	Move->bUseRVOAvoidance = true; // step round each other
	Move->AvoidanceConsiderationRadius = 300.f;
	DLMannequin::SetupBody(GetMesh(), DLMannequin::EOutfit::CoatBroad, 92.f);
	GetMesh()->bDisableClothSimulation = true; // the coat tails swing on the people you talk to, not on a street full of walkers
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void ADLWalker::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(GetTypeHash(GetFName()));
	Pace = Rng.FRandRange(115.f, 165.f);
	// Working men and men in overcoats, in the dull colours of the day, all in the one flat cap.
	// ponytail: one head for every walker (the docker's); more heads when there are more to choose from.
	if (Rng.FRand() < 0.4f)
		if (USkeletalMesh* Jacket = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/People/SK_WorkJacket.SK_WorkJacket"))) GetMesh()->SetSkeletalMeshAsset(Jacket);
	static const FLinearColor Cloth[] = { { 0.03f, 0.028f, 0.025f }, { 0.05f, 0.04f, 0.03f }, { 0.025f, 0.03f, 0.04f }, { 0.045f, 0.02f, 0.018f }, { 0.06f, 0.06f, 0.055f } };
	DLPaint(GetMesh(), Cloth[Rng.RandHelper(UE_ARRAY_COUNT(Cloth))], TEXT("Paint Tint"));
	if (UStaticMesh* Head = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/People/SM_Head_Docker.SM_Head_Docker")))
	{
		UStaticMeshComponent* H = NewObject<UStaticMeshComponent>(this, TEXT("Head"));
		H->SetStaticMesh(Head);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetupAttachment(GetMesh(), TEXT("head"));
		H->RegisterComponent();
	}
	Hide(); // out of the way until there's a corner for us near the camera
}

FVector2D ADLWalker::CornerAt(int32 Of, const FVector2D& Q) { return NodeAt(Of) + Q * Pavement; }

TArray<ADLWalker::FLeg> ADLWalker::LegsFrom(int32 Here, const FVector2D& Q)
{
	// On along this pavement to the next corner, or over either street on its zebra to the corner opposite.
	TArray<FLeg> Legs;
	const FVector2D P = NodeAt(Here);
	if (const int32 M = StreetFrom(Here, FVector2D(Q.X, 0.f)); M != INDEX_NONE)
	{
		Legs.Add({ { CornerAt(M, FVector2D(-Q.X, Q.Y)) }, M, FVector2D(-Q.X, Q.Y), false });
		Legs.Add({ { P + FVector2D(Q.X * Zebra, Q.Y * Pavement), P + FVector2D(Q.X * Zebra, -Q.Y * Pavement), CornerAt(Here, FVector2D(Q.X, -Q.Y)) }, Here, FVector2D(Q.X, -Q.Y), true });
	}
	if (const int32 M = StreetFrom(Here, FVector2D(0.f, Q.Y)); M != INDEX_NONE)
	{
		Legs.Add({ { CornerAt(M, FVector2D(Q.X, -Q.Y)) }, M, FVector2D(Q.X, -Q.Y), false });
		Legs.Add({ { P + FVector2D(Q.X * Pavement, Q.Y * Zebra), P + FVector2D(-Q.X * Pavement, Q.Y * Zebra), CornerAt(Here, FVector2D(-Q.X, Q.Y)) }, Here, FVector2D(-Q.X, Q.Y), true });
	}
	return Legs;
}

TArray<ADLWalker::FLeg> ADLWalker::Path(int32 Node, const FVector2D& Quad, int32 ToNode, const FVector2D& ToQuad)
{
	TArray<float> Dist;
	TArray<int32> Prev;
	Reach(Node, Quad, Dist, Prev);
	const int32 T = ToNode * 4 + QuadIndex(ToQuad);
	return Dist.IsValidIndex(T) && Dist[T] < TNumericLimits<float>::Max() ? Rebuild(Prev, T) : TArray<FLeg>();
}

void ADLWalker::Alarm(const UObject* WorldContext, const FVector& At, float Reach)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (World) GAlarm = { World, FVector2D(At), Reach, World->GetTimeSeconds() };
}

void ADLWalker::Hide()
{
	Here = INDEX_NONE;
	PlaceAgain = 0.f;
	Doing = EDoing::Walk;
	if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(GetMesh()->GetAnimInstance())) Anim->Stop();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->SetMovementMode(MOVE_None);
}

bool ADLWalker::Place(const FVector2D* Beside, ADLWalker* Partner)
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) return false;
	const FVector2D Eye(Cam->GetCameraLocation()), Look = FVector2D(Cam->GetCameraRotation().Vector()).GetSafeNormal();
	const int32 Nodes = DLStory::RoadNodes().Num();
	const FCollisionShape Body = FCollisionShape::MakeCapsule(40.f, 92.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLWalker), false, this);
	for (int32 Try = 0; Try < (Beside ? 8 : 80); ++Try)
	{
		int32 N;
		FVector2D Qd, P;
		if (Beside) // next to the one we're talking to, a step along the pavement
		{
			N = Partner->Here;
			Qd = Partner->Quad;
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			P = *Beside + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 110.f;
		}
		else
		{
			N = Rng.RandHelper(Nodes);
			Qd = FVector2D(Rng.FRand() < 0.5f ? -1.f : 1.f, Rng.FRand() < 0.5f ? -1.f : 1.f);
			if (LegsFrom(N, Qd).IsEmpty()) continue; // no pavement there
			P = CornerAt(N, Qd);
			const float Off = FVector2D::Distance(P, Eye);
			if (Off < 2500.f || Off > 7000.f) continue;
			if (Try < 50 && ((P - Eye).GetSafeNormal() | Look) > 0.3f) continue; // out of sight if we can
		}
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, FVector(P, 250.f), FVector(P, -300.f), ECC_Visibility, Q)) continue;
		const FVector Stand(P, Ground.ImpactPoint.Z + 94.f);
		if (GetWorld()->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, Body, Q)) continue; // a lamp, a bin, a wall
		SetActorLocation(Stand, false, nullptr, ETeleportType::ResetPhysics);
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Here = From = N;
		Quad = FromQuad = Qd;
		Route.Reset();
		Legs.Reset();
		bWaitAtFirst = bInRoad = false;
		Stuck = Waiting = 0.f;
		StopAt = -1.f;
		Heard = GAlarm.Time; // an old fright isn't ours
		if (Partner) { Do(EDoing::Chat, Partner->DoFor, *Beside); return true; }
		// A quarter of the time, someone to talk to first: the next walker who isn't out yet.
		if (Rng.FRand() < 0.25f)
			for (TActorIterator<ADLWalker> It(GetWorld()); It; ++It)
				if (*It != this && It->Here == INDEX_NONE)
				{
					DoFor = Rng.FRandRange(8.f, 20.f);
					const FVector2D Me(Stand);
					if (It->Place(&Me, this)) { Do(EDoing::Chat, DoFor, FVector2D(It->GetActorLocation())); return true; }
					break;
				}
		Plan();
		return true;
	}
	return false;
}

void ADLWalker::Plan()
{
	// Somewhere 30 to 110 m off round the pavements, by the shortest way. One leg at a time, from Here.
	TArray<float> Dist;
	TArray<int32> Prev;
	Reach(Here, Quad, Dist, Prev);
	TArray<int32> Ends;
	for (int32 S = 0; S < Dist.Num(); ++S)
		if (Dist[S] > 3000.f && Dist[S] < 11000.f) Ends.Add(S);
	Legs = Ends.IsEmpty() ? TArray<FLeg>() : Rebuild(Prev, Ends[Rng.RandHelper(Ends.Num())]);
	Route.Reset();
	if (Legs.IsEmpty()) { Hide(); return; } // off the grid: start again elsewhere
}

void ADLWalker::Do(EDoing What, float Seconds, const FVector2D& FaceTo)
{
	Doing = What;
	DoFor = Seconds;
	Face = FaceTo;
	UDLAnimInstance* Anim = Cast<UDLAnimInstance>(GetMesh()->GetAnimInstance());
	if (!Anim) return;
	switch (What)
	{
	case EDoing::Linger: Anim->Play(Rng.FRand() < 0.35f ? Anim->Actions.Consume : Anim->Actions.Wait, false, Seconds); break; // a smoke, or arms folded
	case EDoing::Chat: Anim->Play(Anim->Actions.Talk, false, Seconds); break;
	case EDoing::Cower: Anim->Play(Anim->Actions.Cower, false, Seconds); break;
	default: Anim->Stop(); break;
	}
}

void ADLWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector2D Me(GetActorLocation());
	const float Moved = FVector2D::Distance(Me, LastAt) / FMath::Max(DeltaSeconds, 1.e-3f);
	LastAt = Me;
	if (Here == INDEX_NONE || !Cam || FVector2D::Distance(Me, FVector2D(Cam->GetCameraLocation())) > 9000.f)
	{
		if (Now < PlaceAgain) return;
		PlaceAgain = Now + 0.5f;
		if (Here != INDEX_NONE || !Place()) { Hide(); PlaceAgain = Now + 0.5f; }
		return;
	}
	if (!Traffic.IsValid()) for (TActorIterator<ADLTraffic> It(GetWorld()); It; ++It) Traffic = *It;
	TArray<FDLMover> Cars;
	if (Traffic.IsValid()) Traffic->Movers(Cars);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Footsteps(this, Stride, DeltaSeconds);

	// Frights: a shot nearby, or Locke's gun on us. Run from it.
	const ADLCharacter* Locke = Cast<ADLCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Doing != EDoing::Flee)
	{
		bool bScared = false;
		if (GAlarm.World == GetWorld() && GAlarm.Time > Heard)
		{
			Heard = GAlarm.Time;
			if (FVector2D::Distance(Me, GAlarm.At) < GAlarm.Reach) { bScared = true; FleeFrom = GAlarm.At; }
		}
		if (Locke && Locke->IsAiming() && !Locke->GetCar())
		{
			const FVector To = GetActorLocation() - Locke->GetActorLocation();
			const FVector Aim = Locke->GetControlRotation().Vector();
			if (To.Size() < 1500.f && (To.GetSafeNormal() | Aim) > 0.96f) { bScared = true; FleeFrom = FVector2D(Locke->GetActorLocation()); }
		}
		if (bScared)
		{
			Do(EDoing::Flee, Rng.FRandRange(3.f, 5.f), FVector2D::ZeroVector);
			DLMannequin::Flinch(GetMesh());
		}
	}

	// A car coming at us: out of its way, smartly, with a start. Halfway over the road, run the rest of the way.
	const FVector2D Away = Dodge(Me, Cars);
	if (!Away.IsZero() && Now > FlinchAgain) { FlinchAgain = Now + 3.f; DLMannequin::Flinch(GetMesh()); }
	if (!Away.IsZero() && !bInRoad)
	{
		Move->MaxWalkSpeed = 450.f;
		AddMovementInput(FVector(Away, 0.f));
		return;
	}

	// Barged into: stagger, stop, and look at him.
	if (Locke && Doing != EDoing::Flee && Doing != EDoing::Cower && Now > FlinchAgain && !Locke->GetCar()
		&& FVector::Dist2D(Locke->GetActorLocation(), GetActorLocation()) < 90.f && Locke->GetVelocity().Size2D() > 250.f)
	{
		FlinchAgain = Now + 3.f;
		DLMannequin::Flinch(GetMesh());
		Do(EDoing::Linger, 1.4f, FVector2D(Locke->GetActorLocation()));
		if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(GetMesh()->GetAnimInstance())) Anim->Play(Anim->Actions.HitChest, true); // not the arms folded
	}

	auto Turn = [&](const FVector2D& To)
	{
		const FVector2D D = To - Me;
		if (D.SizeSquared() > 1.f) SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0.f), DeltaSeconds, 240.f));
	};

	switch (Doing)
	{
	case EDoing::Linger:
	case EDoing::Chat:
	case EDoing::Cower:
		Turn(Face);
		if ((DoFor -= DeltaSeconds) > 0.f) return;
		if (Doing == EDoing::Cower && !WasRecentlyRendered(1.f)) { Hide(); return; } // gone home; back as someone else
		Do(EDoing::Walk, 0.f, FVector2D::ZeroVector);
		if (Route.IsEmpty() && Legs.IsEmpty()) Plan();
		return;
	case EDoing::Flee:
	{
		Move->MaxWalkSpeed = 480.f;
		FVector2D Run = (Me - FleeFrom).GetSafeNormal();
		if (Run.IsZero()) Run = FVector2D(GetActorForwardVector()).GetSafeNormal();
		if (Around > 0.f) { Around -= DeltaSeconds; Run = (Run * 0.3f + FVector2D(-Run.Y, Run.X) * Side).GetSafeNormal(); }
		AddMovementInput(FVector(Run, 0.f));
		Stuck = Moved < 40.f ? Stuck + DeltaSeconds : 0.f;
		if (Stuck > 0.3f && Around <= 0.f) { Around = 1.f; Side = -Side; }
		if ((DoFor -= DeltaSeconds) > 0.f) return;
		// Run out: crouch where he is if it was close, then back to his corner when it's quiet.
		Route = { CornerAt(Here, Quad) };
		bWaitAtFirst = bInRoad = false;
		if (FVector2D::Distance(Me, FleeFrom) < 2500.f) Do(EDoing::Cower, Rng.FRandRange(3.f, 6.f), FleeFrom);
		else Do(EDoing::Walk, 0.f, FVector2D::ZeroVector);
		return;
	}
	default:
		break;
	}

	Move->MaxWalkSpeed = bInRoad ? Pace * (Away.IsZero() ? 1.4f : 2.8f) : Pace; // brisk over the road
	if (Route.IsEmpty())
	{
		if (Legs.IsEmpty()) // there: wait a while on the corner, looking out at the street
		{
			Do(EDoing::Linger, Rng.FRandRange(5.f, 14.f), CornerAt(Here, Quad) - Quad * 300.f);
			return;
		}
		const FLeg L = Legs[0];
		Legs.RemoveAt(0);
		From = Here;
		FromQuad = Quad;
		Here = L.To;
		Quad = L.Q;
		Route = L.Way;
		bWaitAtFirst = L.bCross;
		Waiting = 0.f;
		LegStart = Me;
		const float Long = FVector2D::Distance(Me, Route.Last());
		StopAt = !L.bCross && Long > 2500.f && Rng.FRand() < 0.22f ? Long * Rng.FRandRange(0.3f, 0.7f) : -1.f; // a window on the way
	}
	if (StopAt >= 0.f && !bInRoad && FVector2D::Distance(Me, LegStart) >= StopAt)
	{
		// The house fronts are on the side away from the street's middle: the corner we left is that side of its node.
		StopAt = -1.f;
		const FVector2D Along = (Route.Last() - LegStart).GetSafeNormal(), Across(-Along.Y, Along.X);
		const float Out = ((CornerAt(From, FromQuad) - NodeAt(From)) | Across) > 0.f ? 1.f : -1.f;
		Do(EDoing::Linger, Rng.FRandRange(4.f, 8.f), Me + Across * Out * 200.f);
		return;
	}
	if (FVector2D::Distance(Me, Route[0]) < 45.f)
	{
		if (bWaitAtFirst)
		{
			// At the kerb: look both ways, and go only when it's clear. Given up on after a while (a car parked
			// over the zebra): back to the corner, and a new plan from there.
			Turn(Route[1]);
			if (!ClearToCross(Route[0], Route[1], Cars, Pace * 1.4f))
			{
				if ((Waiting += DeltaSeconds) > 12.f) { Here = From; Quad = FromQuad; Route = { CornerAt(Here, Quad) }; Legs.Reset(); bWaitAtFirst = false; }
				return;
			}
			bWaitAtFirst = false;
			bInRoad = true;
		}
		else if (bInRoad && Route.Num() <= 2) bInRoad = false; // over: on the far kerb
		Route.RemoveAt(0);
		Stuck = 0.f;
		return;
	}
	// Something in the way (a lamp post square on the line, a bin): step round it, one side then the other.
	FVector2D Way = (Route[0] - Me).GetSafeNormal();
	if (Around > 0.f) { Around -= DeltaSeconds; Way = (Way * 0.3f + FVector2D(-Way.Y, Way.X) * Side).GetSafeNormal(); }
	AddMovementInput(FVector(Way, 0.f));
	Stuck = Moved < 20.f ? Stuck + DeltaSeconds : 0.f;
	if (Stuck > 0.4f && Around <= 0.f) { Around = 0.9f; Side = -Side; } // a wall that side? then the other
	// Boxed in for good: where nobody's looking, start again on another corner.
	if (Stuck > 4.f)
	{
		UE_LOG(LogTemp, Log, TEXT("%s boxed in at %s%s"), *GetName(), *Me.ToString(), bInRoad ? TEXT(" (in the road)") : TEXT(""));
		Stuck = 0.f;
		if (!WasRecentlyRendered(1.f)) Hide();
		else if (!bInRoad && !bWaitAtFirst && Route.Num() > 1) Route.RemoveAt(0); // try for the next point instead
	}
}

bool ADLWalker::ClearToCross(const FVector2D& A, const FVector2D& B, TConstArrayView<FDLMover> Cars, float Pace)
{
	const float Time = FVector2D::Distance(A, B) / FMath::Max(Pace, 1.f) + 1.5f; // across, and a margin
	const FVector2D Mid = (A + B) * 0.5f;
	for (const FDLMover& Car : Cars)
	{
		const FVector2D Rel = Mid - Car.Pos;
		if (Rel.SizeSquared() < FMath::Square(900.f)) return false; // one right at the crossing, moving or not
		const float Speed = Car.Vel.Size();
		if (Speed < 50.f) continue;
		const FVector2D Way = Car.Vel / Speed;
		const float Along = Rel | Way, Miss = FMath::Abs(Way ^ Rel);
		if (Along > 0.f && Miss < 700.f && Along / Speed < Time) return false; // it gets here before we're over
	}
	return true;
}

FVector2D ADLWalker::Dodge(const FVector2D& At, TConstArrayView<FDLMover> Cars)
{
	for (const FDLMover& Car : Cars)
	{
		const float Speed = Car.Vel.Size();
		if (Speed < 150.f) continue;
		const FVector2D Way = Car.Vel / Speed, Rel = At - Car.Pos;
		const float Along = Rel | Way, Side = Way ^ Rel;                      // ahead of its middle; across, + to its left
		if (Along < 0.f || Along > 300.f + Speed * 1.2f || FMath::Abs(Side) > 180.f) continue; // passed, far off, or wide of it (half the car and a body: not someone on the pavement)
		return FVector2D(-Way.Y, Way.X) * (Side >= 0.f ? 1.f : -1.f);           // straight out, the side we're already on
	}
	return FVector2D::ZeroVector;
}
