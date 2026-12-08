// Jolt Physics (Source/Jolt, MIT) for the things that should move like real objects: Locke's car, loose street props
// and the fall of a downed cop. Unreal still owns walking, traces and everything else.
//
// One Jolt world per game world, stepped at 60 Hz after the actors tick, in metres (1 m = 100 cm; same axes as
// Unreal, so rotations carry over unchanged). The street is streamed in around whatever Jolt is moving: anything
// within 50 m that blocks pawns becomes a static Jolt body, built from its simple collision or, failing that, its
// collision mesh. People and traffic are mirrored in as kinematic bodies, so they push props and stop the car.
// Jolt's types stay in DLJolt.cpp; nothing here includes them.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/PimplPtr.h"
#include "DLJolt.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FDLJoltWorld;

// What the car's Jolt body and wheels did this step.
struct FDLJoltCarState
{
	FTransform Body;             // the actor's transform (cm)
	float Forward = 0.f;         // cm/s along the car's nose
	float Rpm = 0.f;
	float WheelSpin[4] = {};     // degrees, FL FR RL RR
	float WheelSteer[4] = {};    // degrees
	float WheelDrop[4] = {};     // cm the wheel hangs below its rest height (springs)
};

// The car hit Other (a static or mirrored body) at Impact cm/s.
struct FDLJoltCrash { TWeakObjectPtr<UPrimitiveComponent> Other; int32 Item = INDEX_NONE; FVector Point, Normal; float Impact = 0.f; };

UCLASS()
class DEADLEDGER_API UDLJolt : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UDLJolt();
	virtual ~UDLJolt() override;
	static UDLJolt* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDLJolt, STATGROUP_Tickables); }

	// The car: a 1500 kg body on four sprung wheels, rear-wheel drive, three forward gears. Its actor follows it.
	void AddCar(AActor* Car);
	void DriveCar(float Throttle, float Steer, float Brake, float HandBrake); // -1..1, -1..1, 0..1, 0..1
	bool CarState(FDLJoltCarState& Out) const;
	void TeleportCar(const FTransform& To);
	TArray<FDLJoltCrash> TakeCrashes();
	void Restream(const UPrimitiveComponent* Static, int32 Item); // it moved: build its Jolt body again

	// Street props that can be knocked about: a bin or a stack of barrels, by mesh name. Spawned in place of the
	// instance or actor they were, and put back once they've settled out of sight.
	// A hit on Prop (Item: its instance, if instanced) knocks it loose if it's a bin or barrels, then pushes it.
	bool Shove(UPrimitiveComponent* Prop, int32 Item, const FVector& Point, const FVector& Impulse); // kg cm/s
	int32 LooseProps() const;
	UFUNCTION(BlueprintCallable, Category = "Dead Ledger", meta = (WorldContext = "Ctx")) static int32 LoosePropsIn(const UObject* Ctx) { const UDLJolt* J = Get(Ctx); return J ? J->LooseProps() : 0; }

	// A downed cop falls under gravity: eleven capsules from pelvis to calves, with joints, starting from the pose
	// they had and moving the way they were hit. Their anim instance shows it until the body is gone.
	void Ragdoll(USkeletalMeshComponent* Mesh, const FVector& Push); // cm/s

	// For tests: step the world by hand, and drop a box onto whatever is below.
	void StepForTest(float Seconds);
	FVector DropBoxForTest(const FVector& At, float Seconds);

private:
	TPimplPtr<FDLJoltWorld> W;
};
