#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "Suspect.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;

// Someone in the story. Who they are and what they say is in DLStory.cpp.
UCLASS()
class DEADLEDGER_API ASuspect : public AInteractable
{
	GENERATED_BODY()

public:
	ASuspect();

	UPROPERTY(EditAnywhere, Category = "Case")
	FName SuspectId;

	// The slim body.
	UPROPERTY(EditAnywhere, Category = "Look")
	bool bFemale = false;

	void Speak(float Seconds); // mouth and hands, for as long as the line takes
	void StandOnGround();

	virtual FString GetPrompt() const override
	{
		return FString::Printf(TEXT("[E] Talk to %s     [F] Arrest"), *DisplayName);
	}
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(EditAnywhere, Category = "Look")
	TObjectPtr<USkeletalMesh> MaleMesh;

	UPROPERTY(EditAnywhere, Category = "Look")
	TObjectPtr<USkeletalMesh> FemaleMesh;

	UPROPERTY(EditAnywhere, Category = "Look")
	TObjectPtr<USkeletalMesh> WorkMesh;

	// How each suspect stands when nobody is asking, by SuspectId.
	UPROPERTY(EditAnywhere, Category = "Look")
	TMap<FName, TObjectPtr<UAnimSequence>> Idles;
};
