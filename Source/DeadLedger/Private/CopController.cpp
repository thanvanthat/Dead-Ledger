#include "CopController.h"
#include "Bullet.h"
#include "Cop.h"
#include "DLAudio.h"
#include "DLGameMode.h"
#include "DLMannequin.h"
#include "DLStory.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCop, Log, All);

// Detour crowd (Recast's steering, built into Unreal): cops on the same pavement step round each other instead of
// queueing nose to back.
ACopController::ACopController(const FObjectInitializer& Init)
	: Super(Init.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	PrimaryActorTick.bCanEverTick = true;
}

void ACopController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	Home = InPawn->GetActorLocation();
	PickPatrolTarget();

	// The duty: a corner or a beat, on the pavement beside the crossing this officer was posted to.
	const uint32 Seed = GetTypeHash(InPawn->GetFName());
	const TArray<FVector2D> Street = DLStory::Beat(FVector2D(Home), int32(Seed >> 3));
	const FVector2D Along = Street.Num() > 1 ? (Street[1] - Street[0]).GetSafeNormal() : FVector2D(1.f, 0.f);
	const FVector2D Side = FVector2D(-Along.Y, Along.X) * ((Seed & 1) ? 1.f : -1.f) * 700.f;
	bGuard = Street.Num() < 2 || Seed % 3 == 0;
	const FVector2D Look = bGuard ? -Side : Along;
	Facing = FMath::RadiansToDegrees(FMath::Atan2(Look.Y, Look.X)); // a guard faces the street
	Kerb = Side;
	bBeatOnGround = false;
	Beat.Reset();
	// Each end 7 m back from the crossing: right beside one, 7 m out to the side is the middle of the cross street.
	for (int32 i = 0; i < (bGuard ? 1 : Street.Num()); ++i) Beat.Add(FVector(Street[i] + Side + Along * (i == 0 ? 700.f : -700.f), Home.Z));
	LookYaw = Facing;
}

void ACopController::OnDuty(APawn* Me, float DeltaSeconds)
{
	if (UCharacterMovementComponent* Move = Cast<ACharacter>(Me) ? Cast<ACharacter>(Me)->GetCharacterMovement() : nullptr) Move->MaxWalkSpeed = 150.f;
	if (!bBeatOnGround)
	{
		// The pavement can be water on a pier: pull each point in toward the street's middle until it is walkable.
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		FNavLocation On;
		if (Nav && Nav->ProjectPointToNavigation(Me->GetActorLocation(), On, FVector(200.f, 200.f, 300.f)))
		{
			bBeatOnGround = true;
			for (FVector& P : Beat)
			{
				const FVector Middle(FVector2D(P) - Kerb, P.Z);
				for (float T = 0.f; T <= 1.f; T += 0.25f)
					if (Nav->ProjectPointToNavigation(FMath::Lerp(P, Middle, T), On, FVector(60.f, 60.f, 300.f))) { P = On.Location; break; }
			}
		}
	}
	const FVector& Goal = Beat[FMath::Min(Leg, Beat.Num() - 1)];
	if (Linger <= 0.f && FVector::Dist2D(Me->GetActorLocation(), Goal) > 250.f) // the path stops ~1.6 m short, so "there" is generous
	{
		// Can't get there (a fence, a closed yard)? Then this spot is the post.
		Stuck = Me->GetVelocity().SizeSquared2D() < 60.f * 60.f ? /* walking into a rail */ Stuck + DeltaSeconds : 0.f;
		if (Stuck < 3.f) { GoTo(Goal); return; }
		Beat[FMath::Min(Leg, Beat.Num() - 1)] = Me->GetActorLocation();
	}
	Stuck = 0.f;
	// There: stand and look up and down the street, then walk back.
	StopMovement();
	if (Linger <= 0.f && !bGuard) Linger = FMath::FRandRange(5.f, 9.f);
	if ((NextLook -= DeltaSeconds) <= 0.f)
	{
		NextLook = FMath::FRandRange(2.5f, 5.f);
		LookYaw = Facing + (bGuard ? FMath::FRandRange(-50.f, 50.f) : (Leg ? 0.f : 180.f) + FMath::FRandRange(-70.f, 70.f));
	}
	Me->SetActorRotation(FMath::RInterpConstantTo(Me->GetActorRotation(), FRotator(0.f, LookYaw, 0.f), DeltaSeconds, 90.f));
	if (!bGuard && (Linger -= DeltaSeconds) <= 0.f)
	{
		Linger = 0.f;
		Leg = 1 - Leg;
	}
}

void ACopController::PickPatrolTarget()
{
	// Wander to any reachable spot near the post.
	PatrolTimeLeft = 10.f;
	FNavLocation NavPoint;
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Nav && Nav->GetRandomReachablePointInRadius(Home, 3000.f, NavPoint))
	{
		PatrolTarget = NavPoint.Location;
		return;
	}
	PatrolTarget = Home; // the walkable map around here isn't ready yet
	PatrolTimeLeft = 2.f;
}

void ACopController::GoTo(const FVector& Target, float Accept)
{
	// Uses the navmesh when the level has one; otherwise walks straight at the target.
	// ponytail: straight-line fallback snags on corners. Add a Nav Mesh Bounds Volume in a real map.
	if (MoveToLocation(Target, Accept) == EPathFollowingRequestResult::Failed)
	{
		if (APawn* Me = GetPawn()) Me->AddMovementInput((Target - Me->GetActorLocation()).GetSafeNormal2D());
	}
	else if (!bLoggedNav)
	{
		bLoggedNav = true;
		UE_LOG(LogCop, Log, TEXT("%s is pathing on the navmesh"), *GetNameSafe(GetPawn()));
	}
}

void ACopController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APawn* Me = GetPawn();
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	ACop* Cop = Cast<ACop>(Me);
	if (!Me || !GM || (Cop && Cop->IsDead())) return;
	const AActor* AimTarget = nullptr; // set below only while standing and shooting
	ON_SCOPE_EXIT { if (Cop) Cop->AimAt(AimTarget); };
	if (!Player || !GM->IsCaseOpen()) { StopMovement(); return; }
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Footsteps(Cop, Stride, DeltaSeconds);

	FireCooldown -= DeltaSeconds;
	const FVector ToPlayer = Player->GetActorLocation() - Me->GetActorLocation();
	const float Dist = ToPlayer.Size();

	// A cop nobody can see stands still and costs nothing.
	const bool bFar = Dist > 13000.f;
	if (Cop && bFar != bAsleep)
	{
		bAsleep = bFar;
		SetActorTickInterval(bFar ? 0.5f : 0.f);
		Cop->SetAsleep(bFar);
	}
	if (bFar) { StopMovement(); return; }

	const bool bInCone = Dist < 600.f || FVector::DotProduct(Me->GetActorForwardVector(), ToPlayer.GetSafeNormal()) > 0.25f;
	// Patrols walk the streets behind the title screen too, but only notice you once the case is on.
	const bool bSees = GM->IsPlaying() && Dist < SightRange && bInCone && LineOfSightTo(Player);
	if (bSees) GM->ReportSeen();

	if (!GM->Heat.IsWanted() || !GM->IsPlaying())
	{
		bHasLastKnown = false;
		Fight = EFight::None;
		Replan = 0.f;
		OnDuty(Me, DeltaSeconds);
		return;
	}
	if (Cop) Cop->GetCharacterMovement()->MaxWalkSpeed = 420.f; // wanted: they run

	if (bSees)
	{
		if (!bHasLastKnown)
		{
			if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Bark(TEXT("cop_stop"), 4, Me->GetActorLocation());
		}
		LastKnown = Player->GetActorLocation();
		bHasLastKnown = true;
		Unseen = 0.f;
	}
	else Unseen += DeltaSeconds;

	if (bHasLastKnown && Unseen < (Fight == EFight::None ? 5.f : 9.f)) // in the fight: from cover (which hides you too), or flanking to it
	{
		Engage(Me, Player, bSees, DeltaSeconds, AimTarget);
		if (AimTarget && Dist < FireRange && FireCooldown <= 0.f)
		{
			FireCooldown = FireInterval;
			const bool bHit = FMath::FRand() < HitChance;
			const FVector Aim = Player->GetActorLocation() + (bHit ? FVector::ZeroVector : FMath::VRand() * 150.f);
			const FVector Muzzle = Cop ? Cop->GetMuzzle() : Me->GetActorLocation();
			ABullet::Fire(Me, Muzzle, Aim, Damage, FireRange * 2.f);
			if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Sfx(TEXT("SFX_Gunshot"), Muzzle, 0.85f, /*bFar*/ true);
			if (Cop) DLMannequin::Shoot(Cop->GetMesh());
		}
	}
	else if (bHasLastKnown)
	{
		Fight = EFight::None;
		Replan = 0.f;
		GoTo(LastKnown);
		if (FVector::Dist2D(Me->GetActorLocation(), LastKnown) < 200.f) // lost them
		{
			bHasLastKnown = false;
			if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Bark(TEXT("cop_lost"), 3, Me->GetActorLocation());
		}
	}
	else
	{
		GoTo(PatrolTarget); // keep sweeping the streets while the heat is on
		if (FVector::Dist2D(Me->GetActorLocation(), PatrolTarget) < 200.f) PickPatrolTarget();
	}
}

// ---------------------------------------------------------------- the fight

float ACopController::PickRole(const APawn* Player)
{
	// Everyone in this fight, nearest first. The nearest pins you down from where they are; the rest fan out to
	// either side of that line, wider the further down the list.
	const FVector At = Player->GetActorLocation();
	TArray<const ACopController*> Squad;
	for (TActorIterator<ACopController> It(GetWorld()); It; ++It)
	{
		const ACop* Other = Cast<ACop>(It->GetPawn());
		if (It->bHasLastKnown && It->Unseen < 5.f && Other && !Other->IsDead() && FVector::Dist2D(Other->GetActorLocation(), At) < 6000.f) Squad.Add(*It);
	}
	Squad.Sort([&At](const ACopController& A, const ACopController& B)
		{ return FVector::DistSquared2D(A.GetPawn()->GetActorLocation(), At) < FVector::DistSquared2D(B.GetPawn()->GetActorLocation(), At); });
	const int32 Rank = FMath::Max(Squad.IndexOfByKey(this), 0);
	const FVector Lead = (Squad.Num() ? Squad[0]->GetPawn() : GetPawn())->GetActorLocation() - At;
	const float LeadYaw = FMath::RadiansToDegrees(FMath::Atan2(Lead.Y, Lead.X));
	Flank = Rank == 0 ? 0 : (Rank % 2 ? 1 : -1);
	return LeadYaw + Flank * (60.f + 30.f * ((Rank - 1) / 2)); // 60 degrees out, then 90, then 120
}

bool ACopController::FindCover(const FVector& Threat, float Bearing, float Spread, FVector& OutCover, FVector& OutPeek) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const APawn* Me = GetPawn();
	if (!Me) return false;
	// On the navmesh; with none (a bare test world), on whatever ground is there.
	auto Walkable = [this, Nav](const FVector& P, float Reach, FVector& Out)
	{
		FNavLocation On;
		if (Nav && Nav->GetDefaultNavDataInstance()) { const bool bOk = Nav->ProjectPointToNavigation(P, On, FVector(Reach, Reach, 300.f)); Out = On.Location; return bOk; }
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0.f, 0.f, 300.f), P - FVector(0.f, 0.f, 300.f), FCollisionObjectQueryParams(ECC_WorldStatic))) return false;
		Out = Hit.ImpactPoint;
		return Hit.ImpactNormal.Z > 0.7f;
	};
	const FVector Eye = Threat + FVector(0.f, 0.f, 60.f); // Threat is a capsule's middle
	// Seen or not as the game judges it (LineOfSightTo: the Visibility channel), not counting the two of you.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLCover), false, Me);
	Q.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	auto Hidden = [&](const FVector& From) { return GetWorld()->LineTraceTestByChannel(From, Eye, ECC_Visibility, Q); };
	float Best = TNumericLimits<float>::Max();
	for (const float Range : { 650.f, 800.f, 950.f, 1100.f, 1250.f, 1400.f, 1550.f }) // 1.5 m apart: cover is often a car or a corner
	{
		for (int32 Step = -3; Step <= 3; ++Step)
		{
			const FVector Try = Threat + FRotator(0.f, Bearing + Step * Spread / 3.f, 0.f).Vector() * Range;
			FVector On;
			if (!Walkable(Try, 150.f, On)) continue;
			if (FMath::PointDistToSegment(Threat * FVector(1, 1, 0), Me->GetActorLocation() * FVector(1, 1, 0), On * FVector(1, 1, 0)) < 400.f) continue; // not past you to get there
			const FVector Body = On + FVector(0.f, 0.f, 90.f);
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Body, Eye, ECC_Visibility, Q) || Hit.Distance > 250.f) continue; // in the open, or not up against anything
			// Out to shoot: a step either side, round the corner or past the car.
			const FVector Across = FVector::CrossProduct((Eye - Body).GetSafeNormal2D(), FVector::UpVector);
			bool bPeek = false;
			FVector Peek = FVector::ZeroVector;
			for (const float Out : { 130.f, -130.f, 230.f, -230.f })
			{
				FVector P;
				if (Walkable(On + Across * Out, 50.f, P) && !Hidden(P + FVector(0.f, 0.f, 155.f))) // his eyes: 92 to the capsule's middle, 64 above
				{
					Peek = P;
					bPeek = true;
					break;
				}
			}
			if (!bPeek) continue;
			const float Score = FVector::Dist2D(Me->GetActorLocation(), On) + FMath::Abs(Step) * 200.f; // close by, and on the bearing
			if (Score < Best)
			{
				Best = Score;
				OutCover = On;
				OutPeek = Peek;
			}
		}
	}
	return Best < TNumericLimits<float>::Max();
}

void ACopController::Engage(APawn* Me, const APawn* Player, bool bSees, float DeltaSeconds, const AActor*& AimTarget)
{
	// Re-plan only when on the move: never pulled out of cover before he's had his look. (Replan is 0 on a fresh fight.)
	Replan -= DeltaSeconds;
	if (Replan <= 0.f && (Fight == EFight::None || Fight == EFight::ToCover))
	{
		Replan = FMath::FRandRange(2.5f, 3.5f);
		const float Bearing = PickRole(Player);
		FVector NewCover, NewPeek;
		if (FindCover(LastKnown, Bearing, Flank ? 30.f : 60.f, NewCover, NewPeek))
		{
			if (Fight == EFight::None || FVector::Dist2D(NewCover, Cover) > 150.f) { Fight = EFight::ToCover; FightTime = 0.f; } // a better spot: move
			Cover = NewCover;
			PeekAt = NewPeek;
		}
		else
		{
			// Nowhere to hide: still come at you from the side, not down the middle.
			Fight = EFight::None;
			Cover = LastKnown + FRotator(0.f, Bearing, 0.f).Vector() * FireRange * 0.55f;
		}
	}

	const FVector Here = Me->GetActorLocation();
	auto Face = [&] { Me->SetActorRotation(FMath::RInterpConstantTo(Me->GetActorRotation(), FRotator(0.f, (LastKnown - Here).Rotation().Yaw, 0.f), DeltaSeconds, 360.f)); };
	switch (Fight)
	{
	case EFight::ToCover:
		GoTo(Cover, 20.f);
		FightTime = Me->GetVelocity().Size2D() < 30.f ? FightTime + DeltaSeconds : 0.f; // standing still a second: as close as he'll get
		if (FVector::Dist2D(Here, Cover) < 90.f || FightTime > 1.f) { Fight = EFight::InCover; FightTime = FMath::FRandRange(1.f, 2.2f); }
		return;
	case EFight::InCover:
		StopMovement();
		Face();
		if ((FightTime -= DeltaSeconds) <= 0.f) { Fight = EFight::Peek; FightTime = FMath::FRandRange(2.2f, 3.f); } // a second to step out, then a look
		return;
	case EFight::Peek:
		FightTime -= DeltaSeconds; // out there only so long, even if he can't quite reach the spot
		if (!bSees && FVector::Dist2D(Here, PeekAt) > 60.f) GoTo(PeekAt, 20.f); // stepping out (seeing you is far enough)
		else
		{
			StopMovement();
			Face(); // he walked out sideways: turn to look, or you're never in his eyeline
			if (bSees) AimTarget = Player;
		}
		if (FightTime <= 0.f) { Fight = EFight::ToCover; Replan = FMath::Min(Replan, 0.5f); } // back in; maybe somewhere better
		return;
	default:
		if (FVector::Dist2D(Here, LastKnown) > FireRange * 0.6f || FVector::Dist2D(Here, Cover) > 200.f) GoTo(Cover);
		else { StopMovement(); Face(); if (bSees) AimTarget = Player; }
	}
}
