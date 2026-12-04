#include "DLWorld.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

ADLInstances::ADLInstances()
{
	Copies = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Copies"));
	Copies->SetMobility(EComponentMobility::Static);
	RootComponent = Copies;
}

ADLStreetLights::ADLStreetLights()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 i = 0; i < 12; ++i)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), i));
		L->SetupAttachment(RootComponent);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(2200.f);
		L->SetLightColor(FLinearColor(1.f, 0.55f, 0.25f));
		L->SetCastShadows(false);
		Lights.Add(L);
	}
}

void ADLStreetLights::BeginPlay()
{
	Super::BeginPlay();
	LitBy.Init(INDEX_NONE, Lights.Num());
	for (TActorIterator<ADLInstances> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("Lamp"))) continue;
		for (int32 i = 0; i < It->Copies->GetInstanceCount(); ++i)
		{
			FTransform At;
			It->Copies->GetInstanceTransform(i, At, true);
			Lamps.Add(At.GetLocation() + FVector(0.f, 0.f, 470.f));
		}
	}
}

void ADLStreetLights::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam || Lamps.IsEmpty()) return;
	const FVector Eye = Cam->GetCameraLocation() + Cam->GetCameraRotation().Vector() * 900.f; // a little ahead, where you look

	TArray<TPair<float, int32>, TInlineAllocator<16>> Near;
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		const float D = FVector::DistSquared(Lamps[i], Eye);
		if (Near.Num() <= Lights.Num() || D < Near.Last().Key)
		{
			Near.Add({ D, i });
			for (int32 k = Near.Num() - 1; k > 0 && Near[k].Key < Near[k - 1].Key; --k) Near.Swap(k, k - 1);
			if (Near.Num() > Lights.Num() + 1) Near.Pop(EAllowShrinking::No);
		}
	}
	const float Edge = FMath::Sqrt(Near.Last().Key); // the first lamp that gets no light: the others fade out before it

	// Keep a lamp on the light it already has; move only lights whose lamp dropped out.
	for (int32& Lit : LitBy)
	{
		if (!Near.ContainsByPredicate([Lit](const auto& N) { return N.Value == Lit; })) Lit = INDEX_NONE;
	}
	for (int32 k = 0; k < FMath::Min(Near.Num(), Lights.Num()); ++k)
	{
		int32 Slot = LitBy.Find(Near[k].Value);
		if (Slot == INDEX_NONE)
		{
			Slot = LitBy.Find(INDEX_NONE);
			if (Slot == INDEX_NONE) continue;
			LitBy[Slot] = Near[k].Value;
			Lights[Slot]->SetWorldLocation(Lamps[Near[k].Value]);
		}
		const float Fade = FMath::Clamp((Edge - FMath::Sqrt(Near[k].Key)) / 900.f, 0.f, 1.f);
		Lights[Slot]->SetIntensity(Candelas * Fade);
	}
	for (int32 s = 0; s < LitBy.Num(); ++s) if (LitBy[s] == INDEX_NONE) Lights[s]->SetIntensity(0.f);
}

void ADLStreetLights::Moved(const FVector& From, const FVector& To)
{
	for (int32 i = 0; i < Lamps.Num(); ++i)
		if (FVector::DistSquared(Lamps[i], From) < FMath::Square(100.f))
		{
			Lamps[i] = To;
			if (const int32 Slot = LitBy.Find(i); Slot != INDEX_NONE) Lights[Slot]->SetWorldLocation(To);
		}
}

ADLBeam::ADLBeam()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		USpotLightComponent* Spot = CreateDefaultSubobject<USpotLightComponent>(Side ? TEXT("BeamB") : TEXT("BeamA"));
		Spot->SetupAttachment(RootComponent);
		Spot->SetRelativeRotation(FRotator(-4.f, Side * 180.f, 0.f));
		Spot->SetIntensityUnits(ELightUnits::Candelas);
		Spot->SetIntensity(9000.f);
		Spot->SetLightColor(FLinearColor(1.f, 0.9f, 0.7f));
		Spot->SetAttenuationRadius(16000.f);
		Spot->SetInnerConeAngle(3.f);
		Spot->SetOuterConeAngle(6.f);
		Spot->SetVolumetricScatteringIntensity(6.f);
		Spot->SetCastShadows(false);
	}
	URotatingMovementComponent* Spin = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Spin"));
	Spin->RotationRate = FRotator(0.f, 22.f, 0.f);
}
