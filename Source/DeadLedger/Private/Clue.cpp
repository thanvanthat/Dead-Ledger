#include "Clue.h"
#include "DLGameMode.h"
#include "DLStory.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

AClue::AClue()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Cube.Object);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Mesh);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetAttenuationRadius(350.f);
	Glow->SetCastShadows(false);

	Spin = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Spin"));
	Spin->RotationRate = FRotator(0.f, 60.f, 0.f);
}

void AClue::BeginPlay()
{
	if (IsEvidence())
	{
		const FDLClue* Def = DLStory::Clue(ClueId);
		DisplayName = Def ? Def->Name : TEXT("?");
		Color = FLinearColor(0.9f, 0.75f, 0.35f);
		const bool bPaper = Def && (Def->Icon == 9 || Def->Icon == 11); // cards and papers are flat
		SetActorScale3D(bPaper ? FVector(0.26f, 0.19f, 0.015f) : FVector(0.16f));
	}
	else
	{
		const FDLSupply& Def = DLStory::Supplies()[Supply];
		const FDLItem* Item = DLStory::Item(Def.Item);
		DisplayName = FString::Printf(TEXT("%s%s"), Item->Name, Def.Count > 1 ? *FString::Printf(TEXT(" (%d)"), Def.Count) : TEXT(""));
		Color = FLinearColor(0.25f, 0.4f, 0.5f);
		SetActorScale3D(FVector(0.26f, 0.2f, 0.14f));
	}
	Glow->SetIntensity(IsEvidence() ? 15.f : 5.f);
	Glow->SetLightColor(Color);
	Super::BeginPlay();
}

void AClue::Interact(ADLCharacter* By, bool bAccuse)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !GM->IsPlaying()) return;
	if (IsEvidence()) GM->CollectClue(ClueId);
	else if (!GM->TakeSupply(Supply)) return; // no room: leave it
	Destroy();
}
