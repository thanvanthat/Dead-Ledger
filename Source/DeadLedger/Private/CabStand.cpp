#include "CabStand.h"
#include "DLGameMode.h"
#include "DLHUD.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"

ACabStand::ACabStand()
{
	RoofLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("RoofLamp"));
	RoofLamp->SetupAttachment(Mesh);
	RoofLamp->SetRelativeLocation(FVector(0.f, 0.f, 190.f));
	RoofLamp->SetIntensityUnits(ELightUnits::Candelas);
	RoofLamp->SetIntensity(25.f);
	RoofLamp->SetAttenuationRadius(600.f);
	RoofLamp->SetLightColor(FLinearColor(1.f, 0.7f, 0.1f));
	RoofLamp->SetCastShadows(false);
}

void ACabStand::BeginPlay()
{
	AActor::BeginPlay(); // not AInteractable's: the car keeps its own paint
	// A yellow cab: the 1930s sedan the city parks (Tools/City/park_vintage_cars.py), or the old sedan if it's missing.
	if (UStaticMesh* Cab = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageParked.SM_VintageParked")))
	{
		Mesh->SetStaticMesh(Cab);
		Mesh->SetMaterial(2, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vehicles/MI_Vintage_PaintTaxi.MI_Vintage_PaintTaxi")));
	}
	else Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/City/SM_CarA.SM_CarA")));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

FString ACabStand::GetPrompt() const
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	return GM && GM->Heat.IsWanted() ? TEXT("\"Not with the law on your tail, friend.\"") : TEXT("[E] Take a cab");
}

void ACabStand::Interact(ADLCharacter* By, bool bAccuse)
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	ADLHUD* Hud = PC ? PC->GetHUD<ADLHUD>() : nullptr;
	if (Hud && GM && !GM->Heat.IsWanted()) Hud->OpenCabs(DisplayName);
}
