#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CopController.generated.h"

// The Auditor has the whole city on alert, so every officer has a duty: a third stand guard on a street
// corner, the rest walk a beat along one street, at a walk, stopping at each end to look around. When
// you are wanted they fight as a squad: the nearest officer pins you from cover in front, the others flank wide
// to either side and take cover there. From cover each one steps out to shoot, then back in. Lost from sight,
// they search your last known position, then sweep the area. Then they go back to their duty.
// ponytail: explicit states in C++, not a StateTree asset: an asset would need authoring in the editor for the
// same five states. Move to StateTree when designers need to change the behaviour without code.
UCLASS()
class DEADLEDGER_API ACopController : public AAIController
{
	GENERATED_BODY()

public:
	ACopController(const FObjectInitializer& Init);

	UPROPERTY(EditAnywhere, Category = "Cop")
	float SightRange = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Cop")
	float FireRange = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Cop")
	float FireInterval = 1.1f;

	UPROPERTY(EditAnywhere, Category = "Cop")
	float HitChance = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Cop")
	float Damage = 12.f;

	virtual void Tick(float DeltaSeconds) override;

	// A spot near Bearing (degrees, from the threat out) that Threat can't see, with a step to the side that can.
	// Spread: how far either side of Bearing to look. Public for the tests.
	bool FindCover(const FVector& Threat, float Bearing, float Spread, FVector& OutCover, FVector& OutPeek) const;

	enum class EFight : uint8 { None, ToCover, InCover, Peek };
	EFight GetFight() const { return Fight; }
	int32 GetFlank() const { return Flank; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	void GoTo(const FVector& Target, float Accept = 120.f);
	void PickPatrolTarget();
	void OnDuty(APawn* Me, float DeltaSeconds);
	void Engage(APawn* Me, const APawn* Player, bool bSees, float DeltaSeconds, const AActor*& AimTarget);
	float PickRole(const APawn* Player); // sets Flank; returns the bearing to take up, degrees from the player

	EFight Fight = EFight::None;
	int32 Flank = 0;             // 0 pins you down from the front; -1 / +1 flank left / right
	FVector Cover = FVector::ZeroVector, PeekAt = FVector::ZeroVector;
	float FightTime = 0.f;       // seconds left in cover, or out shooting
	float Replan = 0.f;
	float Unseen = 0.f;          // seconds since they last saw you

	FVector Home = FVector::ZeroVector;
	FVector PatrolTarget = FVector::ZeroVector;
	TArray<FVector> Beat;      // where the duty is: one point for a guard, two ends for a beat
	FVector2D Kerb = FVector2D::ZeroVector; // from the street's middle out to the pavement
	bool bBeatOnGround = false;
	float Stuck = 0.f;
	float Facing = 0.f;        // the way the street runs (yaw)
	bool bGuard = false;
	int32 Leg = 0;             // which end of the beat is next
	float Linger = 0.f;        // seconds left looking around at this end
	float LookYaw = 0.f, NextLook = 0.f;
	bool bLoggedNav = false;
	FVector LastKnown = FVector::ZeroVector;
	bool bHasLastKnown = false;
	bool bAsleep = false;
	float FireCooldown = 0.f;
	float PatrolTimeLeft = 0.f;
	float Stride = 0.f; // footsteps
};
