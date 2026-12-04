#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DLSave.generated.h"

// The night so far. One slot, written by itself at every find and every chapter.
UCLASS()
class DEADLEDGER_API UDLSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* Slot = TEXT("DeadLedgerCase");
	static constexpr int32 Version = 2;

	UPROPERTY() int32 SavedVersion = 0;
	UPROPERTY() int32 Chapter = 1;
	UPROPERTY() TArray<FName> Known;          // in the order they were learned
	UPROPERTY() TMap<FName, int32> Items;
	UPROPERTY() TArray<int32> TakenSupplies;
	UPROPERTY() int32 Magazine = 7;
	UPROPERTY() int32 LastTape = -1;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
};
