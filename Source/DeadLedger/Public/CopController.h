#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CopController.generated.h"

// The Auditor has the whole city on alert, so every officer has a duty: a third stand guard on a street
// corner, the rest walk a beat along one street, at a walk, stopping at each end to look around. When
// you are wanted they run: chase on sight, search the last known position, sweep the area.
// Then they go back to their duty. ponytail: a hand-written FSM in Tick; move to a Behavior Tree / StateTree once
// cops need cover, flanking or radio calls (see the unreal-behavior-trees skill).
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

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	void GoTo(const FVector& Target);
	void PickPatrolTarget();
	void OnDuty(APawn* Me, float DeltaSeconds);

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
