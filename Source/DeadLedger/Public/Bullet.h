#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Bullet.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

// A bullet you can see: leaves the muzzle, flies to what it hits, and does the damage there.
// Fast enough to feel like a gun, slow enough to see (and, from a distance, to dodge).
UCLASS()
class DEADLEDGER_API ABullet : public AActor
{
	GENERATED_BODY()

public:
	ABullet();
	virtual void Tick(float DeltaSeconds) override;

	// Shooter fires from Muzzle toward Target. Also makes the muzzle flash.
	static void Fire(APawn* Shooter, const FVector& Muzzle, const FVector& Target, float Damage, float Range);

private:
	void Flash(float Size, float Seconds); // turns this actor into a short-lived burst of light
	void Hit(const FHitResult& What);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

	float Speed = 9000.f, Damage = 0.f, Left = 0.f;
};
