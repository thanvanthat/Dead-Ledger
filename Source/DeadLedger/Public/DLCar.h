// Locke's own car, parked outside Precinct 9. E gets in and out; W/S drive and brake, A/D steer, the mouse looks round.
//
// The detective isn't swapped for another pawn (the HUD, the police and the story all follow the detective), so
// while driving he rides hidden inside it and his move input steers the car instead. The car is kinematic but
// drives like one: the front wheels turn at a steering-wheel pace, the car turns about its rear axle on the circle
// that lock gives, runs wide when the tyres can't hold the turn, pulls like a 1930s six and brakes on drums. It
// sweeps a box ahead of itself: a glancing blow scrapes along a wall, a head-on one stops it. A real hit crunches
// (louder the harder), shakes the camera, stops a traffic car dead and bends a lamp post over. It sits on whatever
// ground is under it.
//
// The model is "1930s vintage car" by NimZeWarhog (Fab, CC-BY), split by Tools/City/build_vintage_car.py into a
// body and one wheel. The root mesh is the body's collision and stays hidden; what you see is a second copy of the
// body that leans on the springs (nose up when you accelerate, down when you brake, out in a turn) and four wheels
// that roll with the road, the front pair turning with the steering.
#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "DLCar.generated.h"

// From Tools/City/build_vintage_car.py (vintage_car.json): hubs, lamps, in cm from the middle of the car on the ground.
// The traffic (DLTraffic) builds its cars from the same parts.
namespace DLVintage
{
	inline const FVector WheelAt[4] = { FVector(159.f, -83.9f, 44.4f), FVector(159.f, 83.9f, 44.4f), FVector(-147.9f, -83.9f, 44.4f), FVector(-147.9f, 83.9f, 44.4f) };
	inline const FVector HeadLamp(206.f, 54.f, 101.f), TailLamp(-192.f, 82.f, 94.f);
}

class UAudioComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USpotLightComponent;

UCLASS()
class DEADLEDGER_API ADLCar : public AInteractable
{
	GENERATED_BODY()

public:
	ADLCar();

	virtual FString GetPrompt() const override { return TEXT("[E] Drive your car"); }
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;
	virtual void Tick(float DeltaSeconds) override;

	void Steer(float Throttle, float Turn) { Input = FVector2D(Throttle, Turn); }
	void SetDriven(bool bOn);
	float GetSpeed() const { return Speed; }
	FVector SeatOutside() const; // the pavement side, where the detective gets out

	static constexpr float TopSpeed = 2400.f;  // cm/s, about 86 km/h
	static constexpr float Reverse = 700.f;
	static constexpr float WheelRadius = 44.8f;
	static constexpr float Wheelbase = 306.9f; // axle to axle
	static constexpr float RearAxle = 147.9f;  // behind the middle of the car: the point a car turns about
	static constexpr float MaxSteer = 30.f;    // degrees of lock on the front wheels
	static constexpr float Grip = 700.f;       // cm/s/s sideways the tyres hold (0.7 g); past it the car runs wide

	// Degrees a second the car turns at Speed with the front wheels at Steer degrees: a bicycle model (the rear axle
	// rolls round a circle of radius Wheelbase / tan(Steer)), held to what the tyres can grip.
	static float YawRate(float Speed, float Steer);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Car") TArray<TObjectPtr<UStaticMeshComponent>> Wheels; // FL, FR, RL, RR
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<USpotLightComponent> HeadLeft;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<USpotLightComponent> HeadRight;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UPointLightComponent> TailLeft;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UPointLightComponent> TailRight;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LampGlass;
	UPROPERTY() TObjectPtr<UAudioComponent> IdleSound;   // a straight six, from Tools/make_engine.py
	UPROPERTY() TObjectPtr<UAudioComponent> DriveSound;

private:
	void Engine(float Throttle, float Dt);
	void Show(float Throttle, float Turn, float Yawing, float Dt); // wheels, springs and lamps
	void Crash(const FHitResult& Hit, float Impact, const FVector& Way); // Impact: cm/s into what was hit
	float LastCrash = -10.f;

	FVector2D Input = FVector2D::ZeroVector;
	float Speed = 0.f;
	bool bDriven = false;
	float Rpm = 0.f;      // 0 when the engine is off
	float Load = 0.f;     // how hard it's working, 0..1
	float Running = 0.f;  // fades the engine in on the key, out when you get out
	float Spin = 0.f;     // how far the wheels have turned, degrees
	float SteerAngle = 0.f;
	float Pitch = 0.f, Roll = 0.f;
	float LastSpeed = 0.f;
};
