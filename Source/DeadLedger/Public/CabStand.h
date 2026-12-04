#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "CabStand.generated.h"

// A waiting cab. Press E to be driven to any other stand, unless the police are after you.
UCLASS()
class DEADLEDGER_API ACabStand : public AInteractable
{
	GENERATED_BODY()

public:
	ACabStand();
	virtual FString GetPrompt() const override;
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<class UPointLightComponent> RoofLamp;
};
