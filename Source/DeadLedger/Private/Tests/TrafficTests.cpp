#include "DLTraffic.h"
#include "DLCar.h"
#include "DLWalker.h"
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

// Locke's car: on full lock it never turns tighter than its wheelbase allows, never pulls more sideways than the
// tyres hold, turns the other way in reverse, and goes straight with the wheels straight.
bool FDeadLedgerCarTest::RunTest(const FString& Parameters)
{
	const float Tightest = ADLCar::Wheelbase / FMath::Tan(FMath::DegreesToRadians(ADLCar::MaxSteer));
	for (float V = 50.f; V <= ADLCar::TopSpeed; V += 50.f)
	{
		const float W = FMath::DegreesToRadians(ADLCar::YawRate(V, ADLCar::MaxSteer));
		TestTrue(FString::Printf(TEXT("%.0f cm/s: no tighter than full lock"), V), V / W >= Tightest - 0.5f);
		TestTrue(FString::Printf(TEXT("%.0f cm/s: within the tyres' grip"), V), V * W <= ADLCar::Grip + 0.5f);
		TestTrue(FString::Printf(TEXT("%.0f cm/s: reverse turns the other way"), V), ADLCar::YawRate(-V, ADLCar::MaxSteer) < 0.f);
	}
	TestEqual(TEXT("wheels straight, car straight"), ADLCar::YawRate(1500.f, 0.f), 0.f);
	TestEqual(TEXT("standing still, no turn"), ADLCar::YawRate(0.f, ADLCar::MaxSteer), 0.f);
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
