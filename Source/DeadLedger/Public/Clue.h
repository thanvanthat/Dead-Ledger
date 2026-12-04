#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "Clue.generated.h"

class UPointLightComponent;
class URotatingMovementComponent;

// Anything that can be picked up: a piece of evidence, or something for the satchel. Both glow.
UCLASS()
class DEADLEDGER_API AClue : public AInteractable
{
	GENERATED_BODY()

public:
	AClue();

	FName ClueId;              // evidence (DLStory::Clues), or
	int32 Supply = INDEX_NONE; // a supply (DLStory::Supplies)

	bool IsEvidence() const { return Supply == INDEX_NONE; }

	virtual FString GetPrompt() const override { return (IsEvidence() ? TEXT("[E] Examine ") : TEXT("[E] Take ")) + DisplayName; }
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Case")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere, Category = "Case")
	TObjectPtr<URotatingMovementComponent> Spin;
};
