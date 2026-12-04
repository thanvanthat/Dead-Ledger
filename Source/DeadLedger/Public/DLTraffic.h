// The city's traffic: 1930s sedans (the same model as the detective's car) driving the streets on the right, rounding
// the corners, pulling out round parked cars when the other lane is clear, waiting when it isn't, and stopping for
// people and for each other. Your car is solid to them: they brake for it (seen as wide as it stands across their
// way), ease over in their lane to keep clear of it, pull round it when it's parked, sound the horn when it holds
// them up or comes at them down their lane, and stop dead when you hit one. Only the streets near the camera have
// any: a car that gets too far off comes back on a street a hundred metres or more away.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DLTraffic.generated.h"

class UAudioComponent;

// A turn at a crossing, as the rear axle drives it: from Start round a circle about Centre, Sweep radians (+ is toward
// the car's right), to End. A car turns about its rear axle, so with the axle on the circle the body swings as a real one does.
struct FDLTurn
{
	FVector2D Start = FVector2D::ZeroVector, Centre = FVector2D::ZeroVector, D = FVector2D(1.f, 0.f);
	float Sweep = 0.f, Radius = 1e6f;
	float Into = 0.f;    // cm along the street in where the turn starts
	float Out = 0.f;     // cm along the street out where it ends
	float OutLat = 0.f;  // cm right of that street's middle, where it ends
	FVector2D At(float T) const { return Centre + (Start - Centre).GetRotated(FMath::RadiansToDegrees(Sweep * T)); }
	FVector2D Dir(float T) const { return D.GetRotated(FMath::RadiansToDegrees(Sweep * T)); }
	float Length() const { return FMath::Abs(Sweep) * Radius; }
};

USTRUCT()
struct FDLTrafficCar
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels; // FL, FR, RL, RR
	UPROPERTY() TObjectPtr<UAudioComponent> Sound;

	int32 A = 0, B = 0, C = 0;        // driving from crossing A to B, then on to C
	float S = 0.f;                    // cm along A->B
	bool bCorner = false;             // rounding the corner at B
	FDLTurn Turn;                     // the way round it
	float T = 0.f;                    // how far round, 0..1
	float Lat = 0.f;                  // cm right of the street's middle
	bool bPassing = false;            // out in the other lane, round a parked car
	float Speed = 0.f, Spin = 0.f, Steer = 0.f, Yaw = 0.f;
	float Waited = 0.f, Ghost = 0.f;  // stuck behind another car for so long, and the time left ignoring cars
	float Blocked = 0.f;              // stopped for your car so long
	float Horn = 0.f;                 // seconds before it will sound the horn again
	float Stunned = 0.f;              // seconds left sitting where your car hit it
	FVector2D Pos = FVector2D::ZeroVector, Dir = FVector2D(1.f, 0.f);
	float Z = 0.f;
};

// Something on the road that people on foot have to mind: where its middle is and its velocity (cm, cm/s).
struct FDLMover { FVector2D Pos, Vel; };

UCLASS()
class DEADLEDGER_API ADLTraffic : public AActor
{
	GENERATED_BODY()

public:
	ADLTraffic();
	virtual void Tick(float DeltaSeconds) override;

	static constexpr int32 Count = 18;
	static constexpr float Lane = 160.f;     // cm right of the middle: the right-hand lane
	static constexpr float Pass = -10.f;     // round a parked car
	static constexpr float Squeeze = 240.f;  // in at the kerb, to let a passing car by (clear of the lamp posts at 390)
	static constexpr float Cruise = 1000.f;  // cm/s, 36 km/h
	static constexpr float Kerb = 380.f;     // the narrowest street's kerb, cm from its middle (the city's are 7.6 m)
	static constexpr float HalfWidth = 103.f; // the car, mirrors and all
	static constexpr float Clear = 40.f;     // kept between the car and a kerb corner
	static constexpr float RearAxle = 147.9f; // behind the middle of the car
	static constexpr float Radius = 600.f;   // the rear axle's circle round a corner: 27 degrees of lock on a 3.07 m wheelbase
	static constexpr float Grip = 350.f;     // cm/s/s sideways the tyres hold, so round a bend of radius R: sqrt(Grip * R)

	// The way round the crossing at B, from the street A-B into B-C, for a rear axle In cm right of the middle. A sharp
	// turn to the right starts nearer the middle, so the car's inside clears the kerb corner by Clear.
	static FDLTurn MakeTurn(const FVector2D& A, const FVector2D& B, const FVector2D& C, float In);
	// Where across the street to be, going into that turn.
	static float TurnLane(const FVector2D& A, const FVector2D& B, const FVector2D& C);

	// Every car on the road, ours and yours.
	void Movers(TArray<FDLMover>& Out) const;
	// Your car hit Hit (one of ours?) at Impact cm/s: that car stops dead for a moment and leans on its horn.
	void Bump(const UPrimitiveComponent* Hit, float Impact);

protected:
	virtual void BeginPlay() override;

private:
	void Place(FDLTrafficCar& Car, bool bNear);
	void Enter(FDLTrafficCar& Car, int32 From, int32 To, float S);
	void Drive(FDLTrafficCar& Car, float Dt);
	void Pose(FDLTrafficCar& Car, float Dt);
	void Honk(FDLTrafficCar& Car);
	FVector2D Node(int32 i) const { return FVector2D(Nodes[i]); }
	FVector2D Camera() const;

	UPROPERTY() TArray<FDLTrafficCar> Cars;
	TArray<FVector2f> Nodes;
	TArray<TArray<int32>> Links;            // the streets, less the dead ends
	TArray<FVector2D> Parked;               // parked cars and cabs
	TArray<TWeakObjectPtr<AActor>> Others;  // the detective's car
	FRandomStream Rng;
};
