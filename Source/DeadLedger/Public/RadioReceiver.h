#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "RadioReceiver.generated.h"

class UPointLightComponent;

// A dock radio box. Press E here while the Night Caller is on air to record the broadcast.
UCLASS()
class DEADLEDGER_API ARadioReceiver : public AInteractable
{
	GENERATED_BODY()

public:
	ARadioReceiver();

	virtual FString GetPrompt() const override;
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Case")
	TObjectPtr<UPointLightComponent> Lamp;
};
