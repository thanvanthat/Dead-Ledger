#include "DLTraffic.h"
#include "DLCar.h"
#include "DLWalker.h"
#include "DLJolt.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerTrafficTest, "DeadLedger.Traffic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// A car going north into a crossing of two 7.6 m streets: does every part of it stay on the asphalt (with room to
// spare at the kerbs), on a circle it can actually steer, joining both streets smoothly?
bool FDeadLedgerTrafficTest::RunTest(const FString& Parameters)
{
	const FVector2D A(0.f, -6000.f), B(0.f, 0.f);
	const float Front = 235.f + ADLTraffic::RearAxle, Back = 235.f - ADLTraffic::RearAxle; // bumpers from the rear axle
	const float Edge = ADLTraffic::Kerb - 20.f; // asphalt, less a margin
	for (const FVector2D& C : { FVector2D(-6000.f, 0.f), FVector2D(6000.f, 0.f), FVector2D(0.f, 6000.f) }) // right, left, on
	{
		const FString Way = C.X < 0.f ? TEXT("right") : C.X > 0.f ? TEXT("left") : TEXT("straight on");
		const FDLTurn T = ADLTraffic::MakeTurn(A, B, C, ADLTraffic::TurnLane(A, B, C));
		if (T.Sweep != 0.f)
			TestTrue(Way + TEXT(": no tighter than 30 degrees of lock"), FMath::Atan(307.f / T.Radius) <= FMath::DegreesToRadians(30.f));
		TestTrue(Way + TEXT(": leaves the street in its own half"), T.OutLat > 0.f && T.OutLat <= ADLTraffic::Lane);
		TestTrue(Way + TEXT(": starts along the street in"), T.Dir(0.f).Equals(FVector2D(0.f, 1.f), 1e-3));
		TestTrue(Way + TEXT(": ends along the street out"), T.Dir(1.f).Equals((C - B).GetSafeNormal(), 1e-3));
		bool bOn = true;
		for (int32 k = 0; k <= 40 && bOn; ++k)
		{
			const FVector2D Axle = T.At(k / 40.f), F = T.Dir(k / 40.f), S(-F.Y, F.X);
			for (float u = -Back; u <= Front && bOn; u += 10.f)
				for (float v : { -ADLTraffic::HalfWidth, ADLTraffic::HalfWidth })
				{
					const FVector2D P = Axle + F * u + S * v; // the car's outline, down both sides and ...
					bOn &= FMath::Abs(P.X) <= Edge || FMath::Abs(P.Y) <= Edge;
				}
			for (float v = -ADLTraffic::HalfWidth; v <= ADLTraffic::HalfWidth && bOn; v += 10.f)
				for (float u : { -Back, Front }) // ... across both ends
				{
					const FVector2D P = Axle + F * u + S * v;
					bOn &= FMath::Abs(P.X) <= Edge || FMath::Abs(P.Y) <= Edge;
				}
		}
		TestTrue(Way + TEXT(": the whole car stays on the road"), bOn);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerCarTest, "DeadLedger.Car",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Locke's car in Jolt, on a 100 m slab: it settles on its springs, pulls away along its nose, turns right when
// steered right, stops on the brakes, and a box dropped beside it lands on the slab.
bool FDeadLedgerCarTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };

	AStaticMeshActor* Slab = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Slab->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Slab->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	Slab->SetActorScale3D(FVector(100.f, 100.f, 1.f)); // top at z = 0
	ADLCar* Car = World->SpawnActor<ADLCar>(FVector(0.f, 0.f, 20.f), FRotator::ZeroRotator);
	UDLJolt* Jolt = UDLJolt::Get(World);
	if (!TestNotNull(TEXT("a Jolt world"), Jolt) || !TestNotNull(TEXT("the car"), Car)) return false;

	Jolt->AddCar(Car); // (BeginPlay does this in a played world)
	FDLJoltCarState S;
	Jolt->StepForTest(2.f);
	TestTrue(TEXT("has a Jolt body"), Jolt->CarState(S));
	TestTrue(FString::Printf(TEXT("settles on its wheels (z %.1f cm)"), S.Body.GetLocation().Z), FMath::Abs(S.Body.GetLocation().Z) < 25.f);
	TestTrue(TEXT("stands still"), FMath::Abs(S.Forward) < 20.f);

	for (int32 i = 0; i < 180; ++i) { Jolt->DriveCar(1.f, 0.f, 0.f, 0.f); Jolt->StepForTest(1.f / 60.f); }
	Jolt->CarState(S);
	TestTrue(FString::Printf(TEXT("pulls away (%.0f cm/s after 3 s)"), S.Forward), S.Forward > 800.f && S.Forward < ADLCar::TopSpeed + 300.f);
	TestTrue(TEXT("along its nose"), S.Body.GetLocation().X > 500.f && FMath::Abs(S.Body.GetLocation().Y) < 100.f);
	TestTrue(TEXT("the engine revs"), S.Rpm > 1000.f);

	const float Yaw = S.Body.Rotator().Yaw;
	for (int32 i = 0; i < 90; ++i) { Jolt->DriveCar(0.4f, 1.f, 0.f, 0.f); Jolt->StepForTest(1.f / 60.f); }
	Jolt->CarState(S);
	TestTrue(FString::Printf(TEXT("steered right, turns right (yaw %.0f -> %.0f)"), Yaw, S.Body.Rotator().Yaw), FMath::FindDeltaAngleDegrees(Yaw, S.Body.Rotator().Yaw) > 20.f);
	TestTrue(TEXT("stays upright"), S.Body.GetRotation().GetUpVector().Z > 0.9f);

	for (int32 i = 0; i < 240; ++i) { Jolt->DriveCar(0.f, 0.f, 1.f, 0.f); Jolt->StepForTest(1.f / 60.f); }
	Jolt->CarState(S);
	TestTrue(FString::Printf(TEXT("stops on the brakes (%.0f cm/s)"), S.Forward), FMath::Abs(S.Forward) < 30.f);

	const FVector Box = Jolt->DropBoxForTest(FVector(-1500.f, 1500.f, 300.f), 2.f);
	TestTrue(FString::Printf(TEXT("a dropped box lands on the slab (z %.1f)"), Box.Z), FMath::Abs(Box.Z - 25.f) < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerWalkersTest, "DeadLedger.Walkers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// People on foot: they walk on the pavement (clear of the kerb and the house fronts), cross on the zebra (out of
// the junction), go only when the road is clear, and step out of the way of a car that comes at them anyway.
bool FDeadLedgerWalkersTest::RunTest(const FString& Parameters)
{
	const float Radius = 38.f, Fronts = 500.f;
	TestTrue(TEXT("the pavement line is clear of the kerb and the house fronts"), ADLWalker::Pavement - Radius >= ADLTraffic::Kerb && ADLWalker::Pavement + Radius <= Fronts);
	TestTrue(TEXT("the zebra is out of the junction, past the house fronts"), ADLWalker::Zebra - Radius >= Fronts);

	// Across a north-south street, 5.6 m south of the junction; cars drive up and down it.
	const FVector2D A(ADLWalker::Pavement, -ADLWalker::Zebra), B(-ADLWalker::Pavement, -ADLWalker::Zebra);
	auto Clear = [&](TArray<FDLMover> Cars) { return ADLWalker::ClearToCross(A, B, Cars, 196.f); };
	TestTrue(TEXT("an empty road: go"), Clear({}));
	TestFalse(TEXT("a car 20 m off coming at 36 km/h: wait"), Clear({ { FVector2D(-160.f, -2600.f), FVector2D(0.f, 1000.f) } }));
	TestTrue(TEXT("a car 80 m off: go"), Clear({ { FVector2D(-160.f, -8600.f), FVector2D(0.f, 1000.f) } }));
	TestTrue(TEXT("a car driving away: go"), Clear({ { FVector2D(160.f, -2000.f), FVector2D(0.f, -1000.f) } }));
	TestFalse(TEXT("a car stopped on the zebra: wait"), Clear({ { FVector2D(160.f, -600.f), FVector2D::ZeroVector } }));
	TestTrue(TEXT("a car on the cross street, driving past: go"), Clear({ { FVector2D(-3000.f, 160.f), FVector2D(-1000.f, 0.f) } }));

	const FVector2D Me(100.f, 0.f);
	const FVector2D Away = ADLWalker::Dodge(Me, TArray<FDLMover>{ { FVector2D(0.f, -900.f), FVector2D(0.f, 1000.f) } });
	TestTrue(TEXT("a car coming straight at you: step aside, square to it, on your own side"), FMath::IsNearlyEqual(Away.X, 1.f) && FMath::IsNearlyZero(Away.Y));
	TestTrue(TEXT("a car passing wide: stay"), ADLWalker::Dodge(Me, TArray<FDLMover>{ { FVector2D(-400.f, -900.f), FVector2D(0.f, 1000.f) } }).IsZero());
	TestTrue(TEXT("a car gone by: stay"), ADLWalker::Dodge(Me, TArray<FDLMover>{ { FVector2D(0.f, 900.f), FVector2D(0.f, 1000.f) } }).IsZero());
	TestTrue(TEXT("a car creeping: stay"), ADLWalker::Dodge(Me, TArray<FDLMover>{ { FVector2D(0.f, -300.f), FVector2D(0.f, 100.f) } }).IsZero());
	return true;
}

#endif
