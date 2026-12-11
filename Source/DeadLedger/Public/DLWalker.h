// People out at night: walkers on the pavements near the camera. Each one is going somewhere: a corner a few blocks
// off, by the shortest way round the pavements (4.5 m from the street's middle: the kerb is at 3.8 m, the house
// fronts at 5 m), over the zebras (5.6 m out from the crossing) only where the way needs it and only when no car is
// coming. On the way some stop at a window; at the end they wait a while (arms folded, a smoke) before setting off
// again. Some come in twos and stand talking first. A shot nearby, or Locke's gun pointed their way, and they run,
// then crouch where they are; barge into one and he staggers and turns to look. Nobody stands in the road. Like
// the traffic, one that gets far from the camera comes back on a corner out of sight.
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
	// A gunshot (or anything as frightening) at At: everyone within Reach runs from it. Bullet.cpp calls it.
	static void Alarm(const UObject* WorldContext, const FVector& At, float Reach = 3500.f);

	// The way round the pavements: from corner (Node, Quad) to corner (ToNode, ToQuad), as legs of waypoints. Empty
	// if there's no way. Corners are DLStory::RoadNodes() + Quad * Pavement; each leg ends on a corner.
	struct FLeg { TArray<FVector2D> Way; int32 To; FVector2D Q; bool bCross; };
	static TArray<FLeg> Path(int32 Node, const FVector2D& Quad, int32 ToNode, const FVector2D& ToQuad);
	static FVector2D CornerAt(int32 Node, const FVector2D& Quad);
	static TArray<FLeg> LegsFrom(int32 Node, const FVector2D& Quad); // the four ways on from a corner (fewer at the edge)

	enum class EDoing : uint8 { Walk, Linger, Chat, Flee, Cower };
	EDoing GetDoing() const { return Doing; }

protected:
	virtual void BeginPlay() override;

private:
	bool Place(const FVector2D* Beside = nullptr, ADLWalker* Partner = nullptr);
	void Plan();                 // somewhere to go, and the way there
	void Do(EDoing What, float Seconds, const FVector2D& FaceTo);
	void Hide();

	TArray<FLeg> Legs;           // the rest of the way, after this leg
	TArray<FVector2D> Route;     // waypoints to the end of this leg
	bool bWaitAtFirst = false;   // Route[0] is the kerb: wait there for a gap before stepping off
	bool bInRoad = false;
	int32 Here = INDEX_NONE;     // the corner we're walking to: its crossing...
	FVector2D Quad = FVector2D(1.f, 1.f); // ...and which of its four corners
	int32 From = INDEX_NONE;
	FVector2D FromQuad = FVector2D(1.f, 1.f);
	float Pace = 140.f, Stuck = 0.f, Waiting = 0.f, Stride = 0.f, FlinchAgain = 0.f, PlaceAgain = 0.f;
	float Around = 0.f, Side = 1.f; // stepping round something: for how long, and to which side
	EDoing Doing = EDoing::Walk;
	float DoFor = 0.f;           // seconds left of lingering, talking, running or crouching
	FVector2D Face = FVector2D::ZeroVector, FleeFrom = FVector2D::ZeroVector;
	double Heard = -1.0;         // the last alarm we've reacted to (its time)
	float StopAt = -1.f;         // this leg: stop at a window this far (cm) along it; < 0 none
	FVector2D LegStart = FVector2D::ZeroVector;
	FVector2D LastAt = FVector2D::ZeroVector; // where we were last frame: speed over the ground (a wall can leave the velocity up)
	TWeakObjectPtr<ADLTraffic> Traffic;
	FRandomStream Rng;
};
