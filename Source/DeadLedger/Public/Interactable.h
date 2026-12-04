#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.generated.h"

class ADLCharacter;
class UStaticMeshComponent;

// Anything the detective can walk up to and press E (or F) on.
UCLASS(Abstract)
class DEADLEDGER_API AInteractable : public AActor
{
	GENERATED_BODY()

public:
	AInteractable();

	UPROPERTY(EditAnywhere, Category = "Case")
	FString DisplayName;

	UPROPERTY(EditAnywhere, Category = "Case")
	FLinearColor Color = FLinearColor::White;

	virtual FString GetPrompt() const { return TEXT("[E] ") + DisplayName; }
	virtual void Interact(ADLCharacter* By, bool bAccuse) {}

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Case")
	TObjectPtr<UStaticMeshComponent> Mesh;
};
