#include "RadioReceiver.h"
#include "DLGameMode.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"

ARadioReceiver::ARadioReceiver()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 1.2f));
	Color = FLinearColor(0.05f, 0.25f, 0.1f);
	DisplayName = TEXT("Radio receiver");

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Mesh);
	Lamp->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(10.f);
	Lamp->SetAttenuationRadius(300.f);
	Lamp->SetLightColor(FLinearColor(0.2f, 1.f, 0.3f));
	Lamp->SetCastShadows(false);
}

FString ARadioReceiver::GetPrompt() const
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !GM->IsOnAir()) return TEXT("Radio receiver - static only");
	return GM->HasRecordedCurrent() ? TEXT("Transmission recorded") : TEXT("[E] Record the transmission");
}

void ARadioReceiver::Interact(ADLCharacter* By, bool bAccuse)
{
	if (ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>()) GM->RecordBroadcast();
}
