#include "CopController.h"
#include "Bullet.h"
#include "Cop.h"
#include "DLAudio.h"
#include "DLGameMode.h"
#include "DLMannequin.h"
#include "DLStory.h"
#include "GameFramework/CharacterMovementComponent.h"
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

void ACopController::GoTo(const FVector& Target)
{
	// Uses the navmesh when the level has one; otherwise walks straight at the target.
	// ponytail: straight-line fallback snags on corners. Add a Nav Mesh Bounds Volume in a real map.
	if (MoveToLocation(Target, 120.f) == EPathFollowingRequestResult::Failed)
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
		if (Dist > FireRange * 0.6f)
		{
			GoTo(LastKnown);
		}
		else
		{
			StopMovement();
			AimTarget = Player; // feet planted, pistol up
		}

		if (Dist < FireRange && FireCooldown <= 0.f)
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
