#include "DLCar.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLSettings.h"
#include "DLTraffic.h"
#include "DLWorld.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

using DLVintage::WheelAt;
using DLVintage::HeadLamp;
using DLVintage::TailLamp;

ADLCar::ADLCar()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Mesh);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* W = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), i));
		W->SetupAttachment(Mesh);
		W->SetRelativeLocation(WheelAt[i]);
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels.Add(W);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Y = Side ? 1.f : -1.f;
		USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Side ? TEXT("HeadRight") : TEXT("HeadLeft"));
		L->SetupAttachment(Mesh);
		L->SetRelativeLocation(FVector(HeadLamp.X + 8.f, HeadLamp.Y * Y, HeadLamp.Z));
		L->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetLightColor(FLinearColor(1.f, 0.85f, 0.6f));
		L->SetAttenuationRadius(3500.f);
		L->SetInnerConeAngle(14.f);
		L->SetOuterConeAngle(30.f);
		L->SetCastShadows(false);
		(Side ? HeadRight : HeadLeft) = L;

		UPointLightComponent* T = CreateDefaultSubobject<UPointLightComponent>(Side ? TEXT("TailRight") : TEXT("TailLeft"));
		T->SetupAttachment(Mesh);
		T->SetRelativeLocation(FVector(TailLamp.X - 10.f, TailLamp.Y * Y, TailLamp.Z));
		T->SetIntensityUnits(ELightUnits::Candelas);
		T->SetIntensity(0.f);
		T->SetLightColor(FLinearColor(1.f, 0.08f, 0.04f));
		T->SetAttenuationRadius(450.f);
		T->SetCastShadows(false);
		(Side ? TailRight : TailLeft) = T;
	}
}

void ADLCar::BeginPlay()
{
	AActor::BeginPlay(); // the car keeps its own paint
	UStaticMesh* Shell = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageBody.SM_VintageBody"));
	UStaticMesh* Wheel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageWheel.SM_VintageWheel"));
	const bool bVintage = Shell != nullptr;
	if (!bVintage) // never an invisible car: fall back on the old street sedan (Vehicles not cooked?)
	{
		UE_LOG(LogTemp, Warning, TEXT("ADLCar: /Game/Vehicles is missing; using the street sedan"));
		Shell = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/City/SM_CarB.SM_CarB"));
	}
	Mesh->SetStaticMesh(Shell);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // the chase camera sits behind it, not inside it
	Mesh->SetVisibility(!bVintage);                              // the solid shell: Body is the one you see
	Body->SetStaticMesh(bVintage ? Shell : nullptr);
	for (UStaticMeshComponent* W : Wheels) W->SetStaticMesh(Wheel);
	const int32 Glass = Body->GetMaterialIndex(TEXT("Slot6"));
	if (Glass != INDEX_NONE) LampGlass = Body->CreateDynamicMaterialInstance(Glass);
	DisplayName = TEXT("your car");
	if (UDLAudio* Audio = UDLAudio::Get(this))
	{
		IdleSound = Audio->Attach(TEXT("SFX_EngineIdle"), Mesh);
		DriveSound = Audio->Attach(TEXT("SFX_EngineDrive"), Mesh);
	}
	Show(0.f, 0.f, 0.f, 0.f);
}

void ADLCar::Show(float Throttle, float Turn, float Yawing, float Dt)
{
	// The wheels roll with the road; the front pair show the lock the car is turning on.
	Spin = FMath::Fmod(Spin + FMath::RadiansToDegrees(Speed * Dt / WheelRadius), 360.f);
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		const FQuat Steer(FRotator(0.f, i < 2 ? SteerAngle : 0.f, 0.f));
		const FQuat Turned(FRotator(-Spin, 0.f, 0.f));
		const FQuat Side(FRotator(0.f, i % 2 ? 180.f : 0.f, 0.f)); // the right-hand wheels face out the other way
		Wheels[i]->SetRelativeRotation(Steer * Turned * Side);
	}

	// The body on its springs: squats when it pulls away, dives when it brakes, leans out of a turn.
	const float Accel = Dt > 0.f ? (Speed - LastSpeed) / Dt : 0.f;
	LastSpeed = Speed;
	Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(Accel * 0.0011f, -2.4f, 1.4f), Dt, 5.f);
	Roll = FMath::FInterpTo(Roll, FMath::Clamp(-Speed * FMath::DegreesToRadians(Yawing) * 0.0016f, -3.f, 3.f), Dt, 4.f);
	Body->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));

	// Lamps: lit while the engine runs, the tail lamps brighter on the brake.
	const bool bBraking = bDriven && ((Throttle < -0.1f && Speed > 30.f) || (Throttle > 0.1f && Speed < -30.f));
	if (LampGlass) LampGlass->SetScalarParameterValue(TEXT("Glow"), bDriven ? 4.f : 0.f);
	TailLeft->SetIntensity(bDriven ? (bBraking ? 60.f : 12.f) : 0.f);
	TailRight->SetIntensity(TailLeft->Intensity);
}
void ADLCar::Engine(float Throttle, float Dt)
{
	// Three gears: the revs climb, drop on the change and climb again.
	const float Ground = FMath::Abs(Speed);
	static const float GearTop[3] = { 700.f, 1500.f, TopSpeed };
	int32 Gear = 0;
	while (Gear < 2 && Ground > GearTop[Gear]) ++Gear;
	float Target = 650.f + Ground / GearTop[Gear] * 2600.f;
	Target = FMath::Max(Target, 650.f + 900.f * FMath::Abs(Throttle) * (Ground < 100.f ? 1.f : 0.f)); // blipping it standing still
	Running = FMath::FInterpConstantTo(Running, bDriven ? 1.f : 0.f, Dt, bDriven ? 2.f : 0.8f);
	Rpm = FMath::FInterpTo(FMath::Max(Rpm, 300.f), Target, Dt, 5.f) * (Running > 0.f ? 1.f : 0.f);
	Load = FMath::FInterpTo(Load, FMath::Abs(Throttle), Dt, 5.f);
	if (!IdleSound || !DriveSound) return;

	const float Gain = UDLSettings::Get().Bus(UDLSettings::Get().Options.SfxVolume) * Running;
	const float Idle = 1.f - FMath::Clamp((Rpm - 650.f) / 1000.f, 0.f, 1.f);
	const float Pull = FMath::Clamp((Rpm - 750.f) / 900.f + 0.35f * Load, 0.f, 1.f) * (0.6f + 0.4f * Load);
	IdleSound->SetVolumeMultiplier(Gain * 0.7f * Idle);
	IdleSound->SetPitchMultiplier(FMath::Clamp(Rpm / 650.f, 0.5f, 2.f));
	DriveSound->SetVolumeMultiplier(Gain * 0.9f * Pull);
	DriveSound->SetPitchMultiplier(FMath::Clamp(Rpm / 1800.f, 0.4f, 2.f));
}

void ADLCar::Interact(ADLCharacter* By, bool bAccuse)
{
	if (By && !bAccuse) By->EnterCar(this);
}

void ADLCar::SetDriven(bool bOn)
{
	bDriven = bOn;
	Input = FVector2D::ZeroVector;
	if (!bOn) Speed = 0.f;
	HeadLeft->SetIntensity(bOn ? 900.f : 0.f);
	HeadRight->SetIntensity(bOn ? 900.f : 0.f);
}

FVector ADLCar::SeatOutside() const
{
	// The driver's door, unless that side is a wall; then the other door.
	const FVector Left = GetActorLocation() - GetActorRightVector() * 190.f + FVector(0.f, 0.f, 100.f);
	const FVector Right = GetActorLocation() + GetActorRightVector() * 190.f + FVector(0.f, 0.f, 100.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLCarSeat), false, this);
	const FCollisionShape Person = FCollisionShape::MakeCapsule(36.f, 90.f);
	for (const FVector& At : { Left, Right })
		if (!GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, Person, Q)) return At;
	return GetActorLocation() + FVector(0.f, 0.f, 260.f); // boxed in: out through the roof
}

void ADLCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const FVector2D Held = bDriven ? Input : FVector2D::ZeroVector;
	Engine(Held.X, Dt);
	if (!bDriven) { Show(0.f, 0.f, 0.f, Dt); return; }

	// Throttle: a 1930s six pulls hard off the line and runs out of breath near the top (power-limited, so the
	// push falls with speed). Drum brakes, about 0.75 g. Let go and it rolls to a stop on the engine and the air.
	const float Throttle = FMath::Clamp(Input.X, -1.f, 1.f);
	const float Pace = FMath::Abs(Speed);
	const float Pull = FMath::Min(450.f, 400000.f / FMath::Max(Pace, 1.f)), Brakes = 750.f;
	const float Coast = 150.f + 2.5e-5f * Pace * Pace;
	if (Throttle > 0.f) Speed += (Speed < -1.f ? Brakes : Pull) * Throttle * Dt;
	else if (Throttle < 0.f) Speed += (Speed > 1.f ? Brakes : 350.f) * Throttle * Dt;
	else Speed = FMath::FInterpConstantTo(Speed, 0.f, Dt, Coast);
	Speed = FMath::Clamp(Speed, -Reverse, TopSpeed);

	// The front wheels turn at a steering-wheel pace (lock to lock in about two thirds of a second), and the car
	// turns about its rear axle on the circle that lock gives, no tighter than the tyres can hold.
	SteerAngle = FMath::FInterpConstantTo(SteerAngle, FMath::Clamp(Input.Y, -1.f, 1.f) * MaxSteer, Dt, 90.f);
	Input = FVector2D::ZeroVector; // fresh each frame from the move keys
	const float Turn = YawRate(Speed, SteerAngle);
	const FRotator Was = GetActorRotation();
	FRotator Rot = Was;
	Rot.Yaw += Turn * Dt;
	const FVector From = GetActorLocation();
	const FVector Rear = From - Was.Vector() * RearAxle;
	const FVector Heading = FRotator(0.f, Was.Yaw + Turn * Dt * 0.5f, 0.f).Vector(); // the way the axle rolls this step
	FVector To = Rear + Heading * Speed * Dt + Rot.Vector() * RearAxle;
	To.Z = From.Z;

	// Sweep the body there. A glancing blow scrapes along the wall and loses a little speed; the more head-on, the
	// more it loses, and straight on it stops with a small rebound.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLCar), false, this);
	if (APawn* Driver = UGameplayStatics::GetPlayerPawn(this, 0)) Q.AddIgnoredActor(Driver);
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(236.f, 96.f, 50.f));
	const FVector Lift(0.f, 0.f, 90.f); // above kerbs, below awnings
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, From + Lift, To + Lift, Rot.Quaternion(), ECC_Pawn, Box, Q))
	{
		const FVector Wall = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
		if (Hit.bStartPenetrating) { To = From + Wall * 5.f; Rot = Was; Speed *= -0.1f; }
		else
		{
			const FVector At = Hit.Location - Lift + Wall * 2.f;
			const FVector Along = FVector::VectorPlaneProject(To - At, Wall); // what's left of the move, along the wall
			const float HeadOn = FMath::Abs(FVector::DotProduct(Rot.Vector(), Wall));
			Crash(Hit, FMath::Abs(Speed) * HeadOn, Rot.Vector() * FMath::Sign(Speed));
			To = At;
			FHitResult Again;
			if (!GetWorld()->SweepSingleByChannel(Again, At + Lift, At + Along + Lift, Rot.Quaternion(), ECC_Pawn, Box, Q)) To = At + Along;
			Speed = HeadOn > 0.85f ? -0.1f * Speed : Speed * (1.f - HeadOn);
		}
	}

	// Sit on the ground: the road, or the pavement 12 cm up.
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByChannel(Ground, To + FVector(0.f, 0.f, 150.f), To - FVector(0.f, 0.f, 300.f), ECC_Visibility, Q)) To.Z = Ground.ImpactPoint.Z;
	SetActorLocationAndRotation(To, Rot);
	Show(Held.X, Held.Y, Turn, Dt);
}

namespace
{
	// A lamp's head moved (its post bent): the light goes with it.
	void MoveLamp(UWorld* World, const FVector& Was, const FVector& Now)
	{
		for (TActorIterator<ADLStreetLights> It(World); It; ++It) It->Moved(Was, Now);
		for (TActorIterator<APointLight> It(World); It; ++It) // the Pier District's own lamps
			if (FVector::Dist2D(It->GetActorLocation(), Was) < 60.f && FMath::Abs(It->GetActorLocation().Z - Was.Z) < 150.f) It->SetActorLocation(Now);
	}

	// A lamp post hit hard bends over at its foot, away from the car, up to 40 degrees: one of the city's instanced
	// lamps, or a post in the Pier District (a thin, tall engine cube). Anything else is too solid to give.
	void BendPost(UWorld* World, const FHitResult& Hit, const FVector& Way, float Impact)
	{
		UPrimitiveComponent* C = Hit.GetComponent();
		if (!C) return;
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Way.GetSafeNormal2D()).GetSafeNormal(); // tips the top along Way
		const float Add = FMath::DegreesToRadians(FMath::Clamp(Impact / 40.f, 6.f, 30.f));
		auto Tilt = [&](FTransform& T, const FVector& Foot)
		{
			const float Now = FMath::Acos(FMath::Clamp(T.GetRotation().GetUpVector().Z, -1.f, 1.f));
			const float By = FMath::Min(Add, FMath::DegreesToRadians(40.f) - Now);
			if (By <= 0.01f || Axis.IsNearlyZero()) return false; // already over as far as it goes
			const FQuat Q(Axis, By);
			T.SetRotation(Q * T.GetRotation());
			T.SetLocation(Foot + Q.RotateVector(T.GetLocation() - Foot));
			return true;
		};
		if (UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(C); Ism && Hit.Item != INDEX_NONE && Ism->GetOwner()->ActorHasTag(TEXT("Lamp")))
		{
			FTransform T;
			Ism->GetInstanceTransform(Hit.Item, T, true);
			const FVector Foot = T.GetLocation(), Was = Foot + T.GetRotation().GetUpVector() * 470.f;
			if (!Tilt(T, Foot)) return;
			Ism->UpdateInstanceTransform(Hit.Item, T, true, true, true);
			MoveLamp(World, Was, Foot + T.GetRotation().GetUpVector() * 470.f);
		}
		else if (const UStaticMeshComponent* Smc = Cast<UStaticMeshComponent>(C); Smc && Cast<AStaticMeshActor>(C->GetOwner()) && Smc->GetStaticMesh()
			&& Smc->GetStaticMesh()->GetName() == TEXT("Cube") && C->GetComponentScale().X < 0.4f && C->GetComponentScale().Y < 0.4f && C->GetComponentScale().Z > 3.f)
		{
			FTransform T = C->GetComponentTransform();
			const FVector Up = T.GetRotation().GetUpVector(), Foot = T.GetLocation() - Up * 50.f * T.GetScale3D().Z, Was = Foot + Up * 480.f;
			if (!Tilt(T, Foot)) return;
			C->SetMobility(EComponentMobility::Movable);
			C->SetWorldTransform(T, false, nullptr, ETeleportType::TeleportPhysics);
			C->RecreatePhysicsState();
			MoveLamp(World, Was, Foot + T.GetRotation().GetUpVector() * 480.f);
		}
	}
}

void ADLCar::Crash(const FHitResult& Hit, float Impact, const FVector& Way)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// A person isn't a crash: the car just stops short (they flinch away; violence stays off screen).
	if (Impact < 120.f || Now - LastCrash < 0.4f || Cast<APawn>(Hit.GetActor())) return; // a nudge, or still grinding along a wall
	LastCrash = Now;
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Sfx(TEXT("SFX_Crunch"), Hit.ImpactPoint, FMath::Clamp(Impact / 1200.f, 0.2f, 1.f));
	if (ADLCharacter* Driver = Cast<ADLCharacter>(UGameplayStatics::GetPlayerPawn(this, 0))) Driver->Jolt(FMath::Clamp(Impact / 1500.f, 0.15f, 1.f));
	if (ADLTraffic* Traffic = Cast<ADLTraffic>(Hit.GetActor())) Traffic->Bump(Hit.GetComponent(), Impact);
	else if (Impact > 250.f) BendPost(GetWorld(), Hit, Way, Impact);
}

float ADLCar::YawRate(float Speed, float Steer)
{
	float Rate = Speed * FMath::Tan(FMath::DegreesToRadians(Steer)) / Wheelbase; // radians a second
	const float Most = Grip / FMath::Max(FMath::Abs(Speed), 1.f);              // sideways pull v * rate held to Grip
	return FMath::RadiansToDegrees(FMath::Clamp(Rate, -Most, Most));
}
