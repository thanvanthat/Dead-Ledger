// Tailing: someone in the story walks off across the city and Locke follows without being seen. The mark walks the
// pavements to a door, looking back over his shoulder now and then. Each second Locke is in his sight he grows
// warier: more if Locke is close, hurrying or pointing a gun, less if Locke is one face in a crowd or behind a
// windscreen. Wary enough and he bolts; fall too far behind and he's gone. Reach the door with him and Locke
// learns where he went.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DLTail.generated.h"

UCLASS()
class DEADLEDGER_API ADLMark : public ACharacter
{
	GENERATED_BODY()

public:
	ADLMark();
	virtual void Tick(float DeltaSeconds) override;

	// Send Who (a cast id) walking from At to the door nearest To; on getting there unseen, Locke learns Clue.
	static ADLMark* Start(UWorld* World, FName Who, const FVector& At, const FVector2D& To, FName Clue);
	static ADLMark* Active(const UWorld* World);

	// How fast (per second) the mark grows wary of Locke. Facing: his look against the way to Locke (1: straight
	// at him). Crowd: other people within a few steps of Locke.
	static float Notice(float Dist, float Facing, bool bLookingBack, bool bHurrying, int32 Crowd, bool bInCar);

	static constexpr float LoseAt = 4500.f;  // further than this from him...
	static constexpr float LoseAfter = 10.f; // ...for this long, and he's gone

	FName Who, Clue;
	FString Name;
	float Wary = 0.f;   // 0..1: 1 and he's made you
	float Behind = 0.f; // seconds Locke has been too far back
	bool bLookingBack = false;

private:
	void Finish(bool bWon);

	TArray<FVector2D> Way;
	float Pace = 150.f, NextLook = 0.f, LookFor = 0.f, Stuck = 0.f, Around = 0.f, Side = 1.f, Waiting = 0.f;
	FVector2D LastAt = FVector2D::ZeroVector;
	TArray<bool> CrossFrom;   // Way[i] is a kerb: wait for a gap before stepping off
	enum class EState : uint8 { Walking, Bolting, Gone } State = EState::Walking;
};
