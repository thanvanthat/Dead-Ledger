// Every street door in the city opens.
//
// The facade meshes paint their doors with MI_Door. ADLBuildings traces a short way ahead of the detective, and when
// it touches a door it moves its one ADLDoorway there, so the usual [E] prompt shows. Inside is a room made of boxes,
// built far above the city where the harbour fog is thin. The same door always gives the same room: the door's
// position is the seed. Its drawers, desks and cupboards can be searched once each: papers that fill in the city
// and the case around it, and now and then something for the satchel.
#pragma once

#include "CoreMinimal.h"
#include "Interactable.h"
#include "DLInterior.generated.h"

class UPointLightComponent;

enum class EDLRoom : uint8 { Home, Office, Shop, Bar, Store, Chapel, Locke }; // Locke: his own rooms, near Precinct 9

UCLASS()
class DEADLEDGER_API ADLDoorway : public AInteractable
{
	GENERATED_BODY()

public:
	bool bExit = false;
	virtual FString GetPrompt() const override;
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class DEADLEDGER_API ADLSearchSpot : public AInteractable
{
	GENERATED_BODY()

public:
	uint32 Key = 0;  // which room and which spot: searched once, for the whole night
	uint8 Use = 0;   // in Locke's rooms: 1 the bed, 2 the case board, 3 the desk drawer; 0 a place to search
	virtual FString GetPrompt() const override;
	virtual void Interact(ADLCharacter* By, bool bAccuse) override;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class DEADLEDGER_API ADLBuildings : public AActor
{
	GENERATED_BODY()

public:
	ADLBuildings();
	static ADLBuildings* Get(const UObject* WorldContext);
	static bool IsInside(const UObject* WorldContext);
	// Where Locke lives: the lodging house nearest Precinct 9. False until the city has been looked over.
	static bool Home(const UObject* WorldContext, FVector2D& Out);

	void Enter();
	void Leave();
	void Search(ADLSearchSpot* Place);
	bool Searched(uint32 Key) const { return Done.Contains(Key); }

	virtual void Tick(float DeltaSeconds) override;

	// Where the rooms are built: off the map, high enough that the height fog is nearly gone.
	static constexpr double RoomX = 60000.0;
	static constexpr double RoomY = -60000.0;
	static constexpr double RoomZ = 30000.0;

private:
	void Build();
	UStaticMeshComponent* Box(const FVector& Min, const FVector& Max, UMaterialInterface* Mat, bool bSolid = true);
	void Spot(const FVector& At, const TCHAR* What, uint8 Use = 0);
	void AtHome(ADLSearchSpot* Place);
	void FindHome();

	UPROPERTY() TObjectPtr<ADLDoorway> Door;   // the street door you're at, or the way back out
	UPROPERTY() TObjectPtr<AActor> Room;
	UPROPERTY() TArray<TObjectPtr<AActor>> Spots;
	UPROPERTY() TObjectPtr<UStaticMesh> Cube;

	// The door the detective is at (outside) or came in by (inside).
	FString Name;
	EDLRoom Kind = EDLRoom::Home;
	uint32 Seed = 0;
	FVector OutsideAt;
	float OutsideYaw = 0.f;
	bool bInside = false;
	float NextLook = 0.f;
	int32 SpotCount = 0;
	TSet<uint32> Done;
	FVector2D HomeAt = FVector2D::ZeroVector;
	bool bHomeFound = false, bHomeLooked = false;
};
