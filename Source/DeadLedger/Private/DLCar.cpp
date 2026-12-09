#include "DLCar.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLJolt.h"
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
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* D = CreateDefaultSubobject<UStaticMeshComponent>(i ? TEXT("DoorRight") : TEXT("DoorLeft"));
		D->SetupAttachment(Body);
		D->SetRelativeLocation(DLVintage::Hinge[i]);
		D->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Doors.Add(D);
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
	UStaticMesh* Seen = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageShell.SM_VintageShell")); // doors cut out
	UStaticMesh* DoorMesh[2] = { LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageDoorL.SM_VintageDoorL")),
		LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageDoorR.SM_VintageDoorR")) };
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
	const bool bDoors = bVintage && Seen && DoorMesh[0] && DoorMesh[1];
	Body->SetStaticMesh(bVintage ? (bDoors ? Seen : Shell) : nullptr);
	for (int32 i = 0; i < 2; ++i) Doors[i]->SetStaticMesh(bDoors ? DoorMesh[i] : nullptr);
	for (UStaticMeshComponent* W : Wheels) W->SetStaticMesh(Wheel);
	const int32 Glass = Body->GetMaterialIndex(TEXT("Slot6"));
	if (Glass != INDEX_NONE) LampGlass = Body->CreateDynamicMaterialInstance(Glass);
	DisplayName = TEXT("your car");
	if (UDLJolt* Jolt = UDLJolt::Get(this)) Jolt->AddCar(this);
	if (UDLAudio* Audio = UDLAudio::Get(this))
	{
		IdleSound = Audio->Attach(TEXT("SFX_EngineIdle"), Mesh);
		DriveSound = Audio->Attach(TEXT("SFX_EngineDrive"), Mesh);
	}
	Show(0.f, nullptr, 0.f);
}

void ADLCar::Show(float Throttle, const float* WheelDrop, float Dt)
{
	// The wheels roll with the road, hang on their springs, and the front pair show the lock.
	Spin = FMath::Fmod(Spin + FMath::RadiansToDegrees(Speed * Dt / WheelRadius), 360.f);
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		const FQuat Steer(FRotator(0.f, i < 2 ? SteerAngle : 0.f, 0.f));
		const FQuat Turned(FRotator(-Spin, 0.f, 0.f));
		const FQuat Side(FRotator(0.f, i % 2 ? 180.f : 0.f, 0.f)); // the right-hand wheels face out the other way
		Wheels[i]->SetRelativeLocationAndRotation(WheelAt[i] - FVector(0.f, 0.f, WheelDrop ? FMath::Clamp(WheelDrop[i], -15.f, 25.f) : 0.f), Steer * Turned * Side);
	}

	// Lamps: lit while the engine runs, the tail lamps brighter on the brake.
	const bool bBraking = bDriven && ((Throttle < -0.1f && Speed > 30.f) || (Throttle > 0.1f && Speed < -30.f));
	if (LampGlass) LampGlass->SetScalarParameterValue(TEXT("Glow"), bDriven ? 4.f : 0.f);
	TailLeft->SetIntensity(bDriven ? (bBraking ? 60.f : 12.f) : 0.f);
	TailRight->SetIntensity(TailLeft->Intensity);
}

void ADLCar::Engine(float Throttle, float JoltRpm, float Dt)
{
	// Jolt's revs (it changes gear), and a blip when you rev it standing still.
	float Target = FMath::Max(JoltRpm, 650.f);
	Target = FMath::Max(Target, 650.f + 900.f * FMath::Abs(Throttle) * (FMath::Abs(Speed) < 100.f ? 1.f : 0.f));
	Running = FMath::FInterpConstantTo(Running, bDriven ? 1.f : 0.f, Dt, bDriven ? 2.f : 0.8f);
	Rpm = FMath::FInterpTo(FMath::Max(Rpm, 300.f), Target, Dt, 8.f) * (Running > 0.f ? 1.f : 0.f);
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

int32 ADLCar::DoorSide() const
{
	// The driver's door, unless that side is a wall or another car; then the other door.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLCarDoor), false, this);
	const FCollisionShape Person = FCollisionShape::MakeCapsule(36.f, 90.f);
	for (int32 Side = 0; Side < 2; ++Side)
		if (!GetWorld()->OverlapBlockingTestByChannel(DoorSpot(Side).GetLocation() + FVector(0.f, 0.f, 100.f), FQuat::Identity, ECC_Pawn, Person, Q)) return Side;
	return INDEX_NONE;
}

FTransform ADLCar::DoorSpot(int32 Side) const
{
	// Just behind the door as it swings out (it is 109 cm long and opens 65 degrees), facing in, in reach of the handle.
	const float Y = Side ? 1.f : -1.f;
	const FVector Local(-90.f, Y * 135.f, 0.f);
	return FTransform(FRotator(0.f, GetActorRotation().Yaw + (Side ? -90.f : 90.f), 0.f), GetActorTransform().TransformPosition(Local));
}

void ADLCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	UDLJolt* Jolt = UDLJolt::Get(this);
	FDLJoltCarState State;
	const bool bJolt = Jolt && Jolt->CarState(State);
	Speed = bJolt ? State.Forward : 0.f;
	const FVector2D Held = bDriven ? Input : FVector2D::ZeroVector;
	Input = FVector2D::ZeroVector; // fresh each frame from the move keys

	// Back on the throttle while rolling forward (or the other way round) is the brake; standing still it's reverse.
	float Throttle = FMath::Clamp(Held.X, -1.f, 1.f), Brake = 0.f;
	if ((Throttle < 0.f && Speed > 100.f) || (Throttle > 0.f && Speed < -100.f)) { Brake = FMath::Abs(Throttle); Throttle = 0.f; }
	// The front wheels turn at a steering-wheel pace: lock to lock in about two thirds of a second.
	SteerAngle = FMath::FInterpConstantTo(SteerAngle, FMath::Clamp(Held.Y, -1.f, 1.f) * MaxSteer, Dt, 90.f);
	if (Jolt) Jolt->DriveCar(Throttle, SteerAngle / MaxSteer, Brake, bDriven ? 0.f : 1.f);

	Engine(Held.X, bJolt && bDriven ? State.Rpm : 0.f, Dt);
	for (int32 i = 0; i < 2; ++i) // a door swings out on its hinge, 65 degrees, in about half a second
	{
		DoorOpen[i] = FMath::FInterpConstantTo(DoorOpen[i], DoorWant[i], Dt, 2.2f);
		const float Ease = FMath::InterpEaseInOut(0.f, 1.f, DoorOpen[i], 2.f);
		Doors[i]->SetRelativeRotation(FRotator(0.f, (i ? -65.f : 65.f) * Ease, 0.f));
	}
	Show(Held.X, bJolt ? State.WheelDrop : nullptr, Dt);
	if (!Jolt) return;
	for (const FDLJoltCrash& C : Jolt->TakeCrashes())
	{
		FHitResult Hit;
		Hit.Component = C.Other;
		Hit.Item = C.Item;
		Hit.HitObjectHandle = FActorInstanceHandle(C.Other.IsValid() ? C.Other->GetOwner() : nullptr);
		Hit.ImpactPoint = Hit.Location = C.Point;
		Hit.ImpactNormal = Hit.Normal = C.Normal;
		Crash(Hit, C.Impact, -C.Normal);
	}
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
	else if (Impact > 250.f)
	{
		BendPost(GetWorld(), Hit, Way, Impact);
		if (UDLJolt* Jolt = UDLJolt::Get(this)) Jolt->Restream(Hit.GetComponent(), Hit.Item); // Jolt's post bends too
	}
}
