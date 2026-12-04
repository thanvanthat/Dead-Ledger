#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Cop.generated.h"

class UAnimSequence;
class UStaticMeshComponent;

// A beat cop on the killer's payroll. Patrols until the heat is up, then hunts the detective.
UCLASS()
class DEADLEDGER_API ACop : public ACharacter
{
	GENERATED_BODY()

public:
	ACop();

	UPROPERTY(EditAnywhere, Category = "Cop")
	float Health = 100.f;

	bool IsDead() const { return Health <= 0.f; }

	// Plant feet and raise the pistol at Target (nullptr = holster and walk).
	void AimAt(const AActor* Target);

	FVector GetMuzzle() const;
	void SetAsleep(bool bAsleep); // too far away for anyone to see

protected:
	virtual void BeginPlay() override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

	UPROPERTY(VisibleAnywhere, Category = "Cop")
	TObjectPtr<UStaticMeshComponent> Pistol;

	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimSequence> DeathAnim;
};
