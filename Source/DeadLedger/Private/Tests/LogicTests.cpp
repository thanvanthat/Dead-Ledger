#include "Cop.h"
#include "CopController.h"
#include "DLCar.h"
#include "DLStory.h"
#include "DLTail.h"
#include "DLWalker.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// A game world with a 100 m slab to stand on (top at z = 0). Destroyed when the returned guard goes.
	UWorld* SlabWorld()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		return World;
	}

	AStaticMeshActor* Block(UWorld* World, const FVector& Centre, const FVector& Size)
	{
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
		A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		A->SetActorScale3D(Size / 100.f);
		return A;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerCoverTest, "DeadLedger.Cover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// You stand in the open; 10 m off there is a wall, 4 m wide and 2.5 m tall. A cop looking for cover on that bearing
// takes it behind the wall, up against it, where you can't see him, with a step to the side from which you can.
bool FDeadLedgerCoverTest::RunTest(const FString& Parameters)
{
	UWorld* World = SlabWorld();
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	Block(World, FVector(0.f, 0.f, -50.f), FVector(10000.f, 10000.f, 100.f));
	Block(World, FVector(1000.f, 0.f, 125.f), FVector(40.f, 400.f, 250.f));
	ACop* Cop = World->SpawnActor<ACop>(FVector(1500.f, 900.f, 100.f), FRotator::ZeroRotator);
	ACopController* AI = Cop ? Cast<ACopController>(Cop->GetController()) : nullptr;
	if (!TestNotNull(TEXT("a cop with his controller"), AI)) return false;

	const FVector You(0.f, 0.f, 92.f), Eye = You + FVector(0.f, 0.f, 60.f);
	FVector Cover, Peek;
	if (!TestTrue(TEXT("finds cover toward the wall"), AI->FindCover(You, 0.f, 60.f, Cover, Peek))) return false;
	auto Seen = [&](const FVector& At) { return !World->LineTraceTestByChannel(At, Eye, ECC_Visibility, FCollisionQueryParams(NAME_None, false, Cop)); };
	TestTrue(FString::Printf(TEXT("behind the wall (%s)"), *Cover.ToCompactString()), Cover.X > 1020.f && FMath::Abs(Cover.Y) < 200.f);
	TestTrue(TEXT("up against it"), Cover.X < 1020.f + 250.f);
	TestFalse(TEXT("you can't see him there"), Seen(Cover + FVector(0.f, 0.f, 90.f)));
	TestTrue(FString::Printf(TEXT("he can step out and see you (%s)"), *Peek.ToCompactString()), Seen(Peek + FVector(0.f, 0.f, 155.f)));
	TestTrue(TEXT("a step, not a walk"), FVector::Dist2D(Cover, Peek) < 260.f);

	FVector None, NonePeek;
	TestFalse(TEXT("no cover the other way, on open ground"), AI->FindCover(You, 180.f, 30.f, None, NonePeek));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadLedgerCarDoorsTest, "DeadLedger.CarDoors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Locke gets in by the driver's door (left), unless something stands there; the spot he opens it from is beside the
// car, clear of the door as it swings; and the door swings out on its hinge and shuts again.
bool FDeadLedgerCarDoorsTest::RunTest(const FString& Parameters)
{
	UWorld* World = SlabWorld();
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	Block(World, FVector(0.f, 0.f, -50.f), FVector(10000.f, 10000.f, 100.f));
	ADLCar* Car = World->SpawnActor<ADLCar>(FVector(0.f, 0.f, 0.f), FRotator(0.f, 90.f, 0.f)); // nose to +Y: its left is +X
	if (!TestNotNull(TEXT("the car"), Car)) return false;
	if (!Car->HasActorBegunPlay()) Car->DispatchBeginPlay(); // a bare world: no game mode to start it (it loads its meshes there)

	TestEqual(TEXT("the driver's door, in the open"), Car->DoorSide(), 0);
	const FTransform Spot = Car->DoorSpot(0);
	const FVector Local = Car->GetActorTransform().InverseTransformPosition(Spot.GetLocation());
	TestTrue(FString::Printf(TEXT("stands on the left, beside the cabin (%s)"), *Local.ToCompactString()), Local.Y < -110.f && Local.X > -120.f && Local.X < 22.f);
	TestTrue(TEXT("faces the car"), FVector::DotProduct(Spot.GetRotation().GetForwardVector(), Car->GetActorLocation() - Spot.GetLocation()) > 0.f);
	// Clear of the open door: 65 degrees out from the hinge, 109 cm long, and he's 36 cm round.
	const FVector Hinge = DLVintage::Hinge[0], Edge = Hinge + FRotator(0.f, 65.f, 0.f).RotateVector(FVector(-109.f, 0.f, 0.f));
	const float Gap = FMath::PointDistToSegment(Local * FVector(1, 1, 0), Hinge, Edge);
	TestTrue(FString::Printf(TEXT("clear of the open door (%.0f cm)"), Gap), Gap > 36.f);

	UStaticMeshComponent* Door = nullptr;
	for (UActorComponent* C : Car->GetComponents()) if (C->GetFName() == TEXT("DoorLeft")) Door = Cast<UStaticMeshComponent>(C);
	if (!TestNotNull(TEXT("a left door"), Door)) return false;
	TestNotNull(TEXT("the door mesh is there"), Door->GetStaticMesh().Get());
	Car->SetDoor(0, true);
	for (int32 i = 0; i < 30; ++i) Car->Tick(1.f / 30.f);
	TestTrue(FString::Printf(TEXT("swings open (%.0f degrees)"), Door->GetRelativeRotation().Yaw), FMath::IsNearlyEqual(Door->GetRelativeRotation().Yaw, 65.f, 1.f));
	TestTrue(TEXT("outwards"), Door->GetComponentTransform().TransformPosition(FVector(-109.f, 0.f, 100.f)).X > Car->GetActorLocation().X + 120.f);
	Car->SetDoor(0, false);
	for (int32 i = 0; i < 30; ++i) Car->Tick(1.f / 30.f);
	TestTrue(TEXT("and shuts"), FMath::Abs(Door->GetRelativeRotation().Yaw) < 1.f);

	Block(World, Car->DoorSpot(0).GetLocation() + FVector(0.f, 0.f, 100.f), FVector(100.f, 100.f, 200.f)); // a pillar by the driver's door
	TestEqual(TEXT("blocked: the other door"), Car->DoorSide(), 1);
	return true;
}

// Tailing: what makes the mark notice Locke, and that Ashby has a way to walk from Crane House to the pawnshop.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDLTailTest, "DeadLedger.Tail", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDLTailTest::RunTest(const FString&)
{
	const float Ahead = ADLMark::Notice(1500.f, 1.f, false, false, 0, false);
	TestTrue(TEXT("seen ahead of him: he notices"), Ahead > 0.f);
	TestEqual(TEXT("behind him at 15 m: unseen"), ADLMark::Notice(1500.f, -1.f, false, false, 0, false), 0.f);
	TestTrue(TEXT("when he looks back he sees behind him"), ADLMark::Notice(1500.f, 0.3f, true, false, 0, false) > 0.f);
	TestTrue(TEXT("closer is worse"), ADLMark::Notice(500.f, 1.f, false, false, 0, false) > Ahead);
	TestTrue(TEXT("hurrying is worse"), ADLMark::Notice(1500.f, 1.f, false, true, 0, false) > Ahead);
	TestTrue(TEXT("a crowd hides you"), ADLMark::Notice(1500.f, 1.f, false, false, 2, false) < Ahead * 0.5f);
	TestTrue(TEXT("a windscreen hides you"), ADLMark::Notice(1500.f, 1.f, false, false, 0, true) < Ahead);
	TestEqual(TEXT("past 30 m: out of sight"), ADLMark::Notice(3500.f, 1.f, true, true, 0, false), 0.f);
	TestTrue(TEXT("on his heels he hears you, even behind"), ADLMark::Notice(150.f, -1.f, false, false, 0, false) > 0.f);

	auto Nearest = [](const FVector2D& P, int32& Node, FVector2D& Quad)
	{
		float Best = TNumericLimits<float>::Max();
		for (int32 i = 0; i < DLStory::RoadNodes().Num(); ++i)
			for (const FVector2D Q : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
				if (const float D = FVector2D::DistSquared(P, ADLWalker::CornerAt(i, Q)); D < Best && !ADLWalker::LegsFrom(i, Q).IsEmpty()) { Best = D; Node = i; Quad = Q; }
	};
	int32 A = 0, B = 0;
	FVector2D QA, QB;
	Nearest(FVector2D(8600.f, 5800.f), A, QA);
	Nearest(FVector2D(-10000.f, 8500.f), B, QB);
	const TArray<ADLWalker::FLeg> Legs = ADLWalker::Path(A, QA, B, QB);
	TestTrue(TEXT("Ashby can walk to the pawnshop"), Legs.Num() > 0);
	float Long = 0.f;
	FVector2D P = ADLWalker::CornerAt(A, QA);
	for (const ADLWalker::FLeg& L : Legs) for (const FVector2D& W : L.Way) { Long += FVector2D::Distance(P, W); P = W; }
	TestTrue(TEXT("the way ends at the pawnshop's corner"), Legs.Num() > 0 && Legs.Last().To == B && Legs.Last().Q == QB);
	AddInfo(FString::Printf(TEXT("Ashby's walk: %d legs, %.0f m"), Legs.Num(), Long / 100.f));
	TestTrue(TEXT("a walk, not a trek (under 400 m)"), Long < 40000.f);
	return true;
}

#endif