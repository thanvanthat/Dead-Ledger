// People out at night: a few walkers on the pavements near the camera. They keep to the pavement (4.5 m from the
// street's middle: the kerb is at 3.8 m, the house fronts at 5 m), go round the corners, cross only on the zebras
// (5.6 m out from the crossing) and only when no car is coming, and step smartly out of the way of one that comes
// at them anyway. Nobody stands in the road. Like the traffic, one that gets far from the camera comes back on a
// corner out of sight; one that's boxed in where it can't be seen does the same.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DLTraffic.h"
#include "DLWalker.generated.h"

UCLASS()
class DEADLEDGER_API ADLWalker : public ACharacter
{
	GENERATED_BODY()

public:
	ADLWalker();
	virtual void Tick(float DeltaSeconds) override;

	static constexpr int32 Count = 14;
	static constexpr float Pavement = 450.f; // cm from the street's middle
	static constexpr float Zebra = 560.f;    // the crossing, cm out from the middle of the junction

	// Safe to start across from A to B at Pace cm/s with these cars about? No car at the crossing, and none that
	// would get there before we're over.
	static bool ClearToCross(const FVector2D& A, const FVector2D& B, TConstArrayView<FDLMover> Cars, float Pace);
	// A car about to run into someone standing at At: the way to step to get clear of it (zero: none).
	static FVector2D Dodge(const FVector2D& At, TConstArrayView<FDLMover> Cars);

protected:
	virtual void BeginPlay() override;

private:
	bool Place();
	void Next();                                         // at a corner: the next leg
	int32 Street(int32 From, const FVector2D& Way) const; // the crossing next along that way, or INDEX_NONE
	FVector2D Corner(int32 At, const FVector2D& Q) const;
	FVector2D Node(int32 i) const;

	TArray<FVector2D> Route;     // waypoints to the next corner
	bool bWaitAtFirst = false;   // Route[0] is the kerb: wait there for a gap before stepping off
	bool bInRoad = false;
	int32 Here = INDEX_NONE;     // the corner we're walking to: its crossing...
	FVector2D Quad = FVector2D(1.f, 1.f); // ...and which of its four corners
	int32 From = INDEX_NONE;     // where this leg started, to turn back to
	FVector2D FromQuad = FVector2D(1.f, 1.f);
	float Pace = 140.f, Stuck = 0.f, Waiting = 0.f, Stride = 0.f, FlinchAgain = 0.f, PlaceAgain = 0.f;
	float Around = 0.f, Side = 1.f; // stepping round something: for how long, and to which side
	TWeakObjectPtr<ADLTraffic> Traffic;
	FRandomStream Rng;
};
