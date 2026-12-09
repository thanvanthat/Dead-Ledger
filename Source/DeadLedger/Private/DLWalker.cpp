#include "DLWalker.h"
#include "AIController.h"
#include "DLAudio.h"
#include "DLMannequin.h"
#include "DLStory.h"
#include "DLStyle.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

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
	// Out of the way until there's a corner for us near the camera.
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->SetMovementMode(MOVE_None);
}

FVector2D ADLWalker::Node(int32 i) const { return FVector2D(DLStory::RoadNodes()[i]); }

FVector2D ADLWalker::Corner(int32 Of, const FVector2D& Q) const { return Node(Of) + Q * Pavement; }

int32 ADLWalker::Street(int32 Of, const FVector2D& Way) const
{
	// Only the city's square grid has pavements laid out like this (not the shore road, nor the causeway).
	for (const int32 Other : DLStory::RoadLinks()[Of])
		if (((Node(Other) - Node(Of)).GetSafeNormal() | Way) > 0.999f) return Other;
	return INDEX_NONE;
}

bool ADLWalker::Place()
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) return false;
	const FVector2D Eye(Cam->GetCameraLocation()), Look = FVector2D(Cam->GetCameraRotation().Vector()).GetSafeNormal();
	const int32 Nodes = DLStory::RoadNodes().Num();
	const FCollisionShape Body = FCollisionShape::MakeCapsule(40.f, 92.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLWalker), false, this);
	for (int32 Try = 0; Try < 80; ++Try)
	{
		const int32 N = Rng.RandHelper(Nodes);
		const FVector2D Qd(Rng.FRand() < 0.5f ? -1.f : 1.f, Rng.FRand() < 0.5f ? -1.f : 1.f);
		if (Street(N, FVector2D(Qd.X, 0.f)) == INDEX_NONE && Street(N, FVector2D(0.f, Qd.Y)) == INDEX_NONE) continue; // no pavement there
		const FVector2D P = Corner(N, Qd);
		const float Off = FVector2D::Distance(P, Eye);
		if (Off < 2500.f || Off > 7000.f) continue;
		if (Try < 50 && ((P - Eye).GetSafeNormal() | Look) > 0.3f) continue; // out of sight if we can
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
		bWaitAtFirst = bInRoad = false;
		Stuck = Waiting = 0.f;
		return true;
	}
	return false;
}

void ADLWalker::Next()
{
	// Round the block: on along this pavement, round the corner onto the other one, or over either street on its
	// zebra. Never straight back the way we came, unless there's nothing else.
	struct FLeg { TArray<FVector2D> Way; int32 To; FVector2D Q; bool bCross; };
	TArray<FLeg, TInlineAllocator<4>> Legs;
	const FVector2D P = Node(Here), Q = Quad;
	if (const int32 M = Street(Here, FVector2D(Q.X, 0.f)); M != INDEX_NONE)
	{
		Legs.Add({ { Corner(M, FVector2D(-Q.X, Q.Y)) }, M, FVector2D(-Q.X, Q.Y), false });                                   // along
		Legs.Add({ { P + FVector2D(Q.X * Zebra, Q.Y * Pavement), P + FVector2D(Q.X * Zebra, -Q.Y * Pavement), Corner(Here, FVector2D(Q.X, -Q.Y)) }, Here, FVector2D(Q.X, -Q.Y), true }); // over it
	}
	if (const int32 M = Street(Here, FVector2D(0.f, Q.Y)); M != INDEX_NONE)
	{
		Legs.Add({ { Corner(M, FVector2D(Q.X, -Q.Y)) }, M, FVector2D(Q.X, -Q.Y), false });
		Legs.Add({ { P + FVector2D(Q.X * Pavement, Q.Y * Zebra), P + FVector2D(-Q.X * Pavement, Q.Y * Zebra), Corner(Here, FVector2D(-Q.X, Q.Y)) }, Here, FVector2D(-Q.X, Q.Y), true });
	}
	if (Legs.Num() > 1) Legs.RemoveAll([&](const FLeg& L) { return L.To == From && L.Q == FromQuad; });
	if (Legs.IsEmpty()) { PlaceAgain = 0.f; Here = INDEX_NONE; return; } // off the grid: start again elsewhere
	const FLeg& Pick = Legs[Rng.RandHelper(Legs.Num())];
	From = Here;
	FromQuad = Quad;
	Here = Pick.To;
	Quad = Pick.Q;
	Route = Pick.Way;
	bWaitAtFirst = Pick.bCross;
	Waiting = 0.f;
}

void ADLWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector2D Me(GetActorLocation());
	if (Here == INDEX_NONE || !Cam || FVector2D::Distance(Me, FVector2D(Cam->GetCameraLocation())) > 9000.f)
	{
		if (Now < PlaceAgain) return;
		PlaceAgain = Now + 0.5f;
		if (!Place())
		{
			Here = INDEX_NONE;
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
			GetCharacterMovement()->SetMovementMode(MOVE_None);
		}
		return;
	}
	if (!Traffic.IsValid()) for (TActorIterator<ADLTraffic> It(GetWorld()); It; ++It) Traffic = *It;
	TArray<FDLMover> Cars;
	if (Traffic.IsValid()) Traffic->Movers(Cars);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Footsteps(this, Stride, DeltaSeconds);

	// A car coming at us: out of its way, smartly, with a start.
	if (const FVector2D Away = Dodge(Me, Cars); !Away.IsZero())
	{
		Move->MaxWalkSpeed = 450.f;
		AddMovementInput(FVector(Away, 0.f));
		if (Now > FlinchAgain) { FlinchAgain = Now + 3.f; DLMannequin::Flinch(GetMesh()); }
		return;
	}
	Move->MaxWalkSpeed = bInRoad ? Pace * 1.4f : Pace; // brisk over the road

	if (Route.IsEmpty()) { Next(); if (Route.IsEmpty()) return; }
	if (FVector2D::Distance(Me, Route[0]) < 45.f)
	{
		if (bWaitAtFirst)
		{
			// At the kerb: look both ways, and go only when it's clear. Given up on after a while (a car parked
			// over the zebra): back to the corner to choose again.
			const FVector2D Over = (Route[1] - Route[0]).GetSafeNormal();
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Over.Y, Over.X)), 0.f), DeltaSeconds, 180.f));
			if (!ClearToCross(Route[0], Route[1], Cars, Pace * 1.4f))
			{
				if ((Waiting += DeltaSeconds) > 12.f) { Here = From; Quad = FromQuad; Route = { Corner(Here, Quad) }; bWaitAtFirst = false; }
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
	Stuck = GetVelocity().SizeSquared2D() < FMath::Square(20.f) ? Stuck + DeltaSeconds : 0.f;
	if (Stuck > 0.4f && Around <= 0.f) { Around = 0.9f; Side = -Side; } // a wall that side? then the other
	// Boxed in for good: where nobody's looking, start again on another corner.
	if (Stuck > 4.f)
	{
		UE_LOG(LogTemp, Log, TEXT("%s boxed in at %s%s"), *GetName(), *Me.ToString(), bInRoad ? TEXT(" (in the road)") : TEXT(""));
		Stuck = 0.f;
		if (!WasRecentlyRendered(1.f)) { Here = INDEX_NONE; PlaceAgain = 0.f; }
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
		if (Along < 0.f || Along > 300.f + Speed * 1.2f || FMath::Abs(Side) > 260.f) continue; // passed, far off, or wide of it
		return FVector2D(-Way.Y, Way.X) * (Side >= 0.f ? 1.f : -1.f);           // straight out, the side we're already on
	}
	return FVector2D::ZeroVector;
}
