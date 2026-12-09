// Locke's own car, parked outside Precinct 9. E gets in and out; W/S drive and brake, A/D steer, the mouse looks round.
//
// The detective isn't swapped for another pawn (the HUD, the police and the story all follow the detective): he
// walks to the door, opens it, sits in behind the wheel and pulls it shut, and rides there while his move input
// steers the car. Getting out is the same the other way round (ADLCharacter::EnterCar / LeaveCar). Jolt drives it (UDLJolt): a
// 1500 kg body on four sprung wheels, a 1930s six through three gears to the back axle, drum brakes. It pitches,
// rolls, skids and bounces off walls on its own. A real hit crunches (louder the harder), shakes the camera, stops a
// traffic car dead and bends a lamp post over.
//
// The model is "1930s vintage car" by NimZeWarhog (Fab, CC-BY), split by Tools/City/build_vintage_car.py into a
// body, its two front doors and one wheel. The root mesh is the whole body, the collision for Unreal (people,
// traces), and stays hidden; what you see is the body with its doors cut out and a plain cabin behind them
// (SM_VintageShell), the doors on their hinges, and four wheels that roll with the road, ride the springs and steer.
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
	inline const FVector Hinge[2] = { FVector(22.6f, -66.8f, 0.f), FVector(22.6f, 66.8f, 0.f) }; // left (driver's), right
	// The driver's mesh origin in the car, for UAL_Driving_Loop: his hips 92 cm up on the bench, hands on the wheel.
	inline const FVector Seat(-53.f, -30.f, 36.f);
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
	// The doors: 0 the driver's (left), 1 the right. DoorSide is one he can stand at (driver's first), or -1 if the
	// car is boxed in on both sides. DoorSpot is where he stands to open it, on the ground, facing the car.
	int32 DoorSide() const;
	FTransform DoorSpot(int32 Side) const;
	void SetDoor(int32 Side, bool bOpen) { DoorWant[Side] = bOpen ? 1.f : 0.f; }
	USceneComponent* Cabin() const { return Body; } // what the driver rides on: it pitches and rolls with the springs

	static constexpr float TopSpeed = 2400.f;  // cm/s, about 86 km/h
	static constexpr float Reverse = 700.f;
	static constexpr float WheelRadius = 44.8f;
	static constexpr float Wheelbase = 306.9f; // axle to axle
	static constexpr float RearAxle = 147.9f;  // behind the middle of the car: the point a car turns about
	static constexpr float MaxSteer = 30.f;    // degrees of lock on the front wheels

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Car") TArray<TObjectPtr<UStaticMeshComponent>> Wheels; // FL, FR, RL, RR
	UPROPERTY(VisibleAnywhere, Category = "Car") TArray<TObjectPtr<UStaticMeshComponent>> Doors;  // left, right
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<USpotLightComponent> HeadLeft;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<USpotLightComponent> HeadRight;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UPointLightComponent> TailLeft;
	UPROPERTY(VisibleAnywhere, Category = "Car") TObjectPtr<UPointLightComponent> TailRight;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LampGlass;
	UPROPERTY() TObjectPtr<UAudioComponent> IdleSound;   // a straight six, from Tools/make_engine.py
	UPROPERTY() TObjectPtr<UAudioComponent> DriveSound;

private:
	void Engine(float Throttle, float JoltRpm, float Dt);
	void Show(float Throttle, const float* WheelDrop, float Dt); // wheels and lamps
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
	float DoorOpen[2] = {}, DoorWant[2] = {}; // 0 shut .. 1 open
};
