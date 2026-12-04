// The city outside the Pier District: many copies of few meshes, and the lights that go with them.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DLWorld.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UPointLightComponent;

// Every copy of one mesh in the city (Tools/City/dress_district.py fills it; the actor tag names the mesh).
UCLASS()
class DEADLEDGER_API ADLInstances : public AActor
{
	GENERATED_BODY()

public:
	ADLInstances();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "City")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Copies;
};

// 770 street lamps would be far too many lights, so a dozen real ones follow the camera to the nearest lamps.
UCLASS()
class DEADLEDGER_API ADLStreetLights : public AActor
{
	GENERATED_BODY()

public:
	ADLStreetLights();
	virtual void Tick(float DeltaSeconds) override;
	void Moved(const FVector& From, const FVector& To); // a lamp head knocked from From to To (a bent post)

protected:
	virtual void BeginPlay() override;

	static constexpr float Candelas = 60.f;

	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FVector> Lamps;
	TArray<int32> LitBy;       // per light: which lamp, or INDEX_NONE
};

// The lighthouse's turning beam.
UCLASS()
class DEADLEDGER_API ADLBeam : public AActor
{
	GENERATED_BODY()

public:
	ADLBeam();
};
