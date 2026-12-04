#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DLPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;

enum class EDLMenuInput : uint8 { Up, Down, Left, Right, Accept, Back, TabPrev, TabNext, Click, Pause, Map, Satchel, ZoomIn, ZoomOut };

// Menu and system input. Gameplay input stays on ADLCharacter. Two mapping contexts, built in
// code like the character's: System (pause, map) is always on; Menu (navigate, accept, back,
// tabs, click) is added only while a menu or the opening is up, at a higher priority, so it
// swallows the same keys from gameplay. Every action here also fires while paused.
UCLASS()
class DEADLEDGER_API ADLPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADLPlayerController();
	virtual void PlayerTick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void OnInput(EDLMenuInput In);
	void Map(EDLMenuInput In, UInputMappingContext* Context, std::initializer_list<FKey> Keys);

	UPROPERTY() TObjectPtr<UInputMappingContext> SystemMap;
	UPROPERTY() TObjectPtr<UInputMappingContext> MenuMap;
	bool bMenuMode = false;
	float MenuKeysUntil = 0.f; // the menu keeps its keys a moment after closing
};
