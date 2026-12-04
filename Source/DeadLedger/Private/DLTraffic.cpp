#include "DLTraffic.h"
#include "CabStand.h"
#include "DLAudio.h"
#include "DLCar.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "DLWorld.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	FVector2D Right(const FVector2D& D) { return FVector2D(-D.Y, D.X); } // Unreal: X forward, Y right
	constexpr float CarLength = 470.f;     // the car, bumper to bumper
	constexpr float Corner = 550.f;     // no starting place nearer a crossing than this (and 4 m more)
	constexpr float Wheelbase = 307.f;
	// Mostly black, then the colours of the day; now and then a cab (MI_Vintage_Paint is the model's own blue).
	const TCHAR* Paints[] = { TEXT("Black"), TEXT("Maroon"), TEXT("Green"), TEXT("Grey"), TEXT("Cream"), TEXT(""), TEXT("Taxi") };
	const float Weights[] = { 40.f, 15.f, 13.f, 15.f, 9.f, 8.f, 8.f };

	// The crossing at B: how far it turns (+ to the right), the circle to take it on, and where across the street to be.
	void Shape(const FVector2D& A, const FVector2D& B, const FVector2D& C, float& Theta, float& R, float& Lat)
	{
		const FVector2D D = (B - A).GetSafeNormal(), Next = (C - B).GetSafeNormal();
		Theta = FMath::Atan2(D ^ Next, D | Next);
		const float Half = FMath::Abs(Theta) * 0.5f;
		const float Room = FMath::Min(FVector2D::Distance(A, B), FVector2D::Distance(B, C)) * 0.5f - 100.f;
		R = Half < 0.005f ? 1e6f : FMath::Min(Half < FMath::DegreesToRadians(20.f) ? 2500.f : ADLTraffic::Radius, Room / FMath::Tan(Half));
		// To the right, the kerb corner is on the inside. It and the circle's centre are both on the corner's bisector,
		// (Lat + R - Kerb) / cos(Half) apart, and the inside of the car runs R - HalfWidth from the centre.
		// To the left, the front corner on the outside swings widest, Rf from the centre: keep it Clear of the far kerb.
		const float Rf = FVector2D(R + ADLTraffic::HalfWidth, 235.f + ADLTraffic::RearAxle).Size();
		Lat = Theta > 0.01f ? (R - ADLTraffic::HalfWidth - ADLTraffic::Clear) * FMath::Cos(Half) + ADLTraffic::Kerb - R
			: Theta < -0.01f ? ADLTraffic::Kerb - ADLTraffic::Clear + R - Rf : ADLTraffic::Lane;
		Lat = FMath::Clamp(Lat, 60.f, ADLTraffic::Lane);
	}
}

float ADLTraffic::TurnLane(const FVector2D& A, const FVector2D& B, const FVector2D& C)
{
	float Theta, R, Lat;
	Shape(A, B, C, Theta, R, Lat);
	return Lat;
}

FDLTurn ADLTraffic::MakeTurn(const FVector2D& A, const FVector2D& B, const FVector2D& C, float In)
{
	float Theta, R, Lat;
	Shape(A, B, C, Theta, R, Lat);
	const FVector2D D = (B - A).GetSafeNormal(), Next = (C - B).GetSafeNormal();
	FDLTurn T;
	T.D = D;
	if (FMath::Abs(D ^ Next) < 0.01f) // straight on: nothing to turn, and stay where we are across the street
	{
		T.Start = T.Centre = B + Right(D) * In;
		T.Into = FVector2D::Distance(A, B);
		T.OutLat = In;
		return T;
	}
	// The corner of the two lines driven, In right of the street in and Lat right of the street out; the circle
	// touches both, Tan either side of it.
	const FVector2D P = B + Right(D) * In, Q = B + Right(Next) * Lat;
	const FVector2D X = P + D * (((Q - P) ^ Next) / (D ^ Next));
	const float Tan = R * FMath::Tan(FMath::Abs(Theta) * 0.5f);
	T.Start = X - D * Tan;
	T.Centre = T.Start + Right(D) * (Theta > 0.f ? R : -R);
	T.Sweep = Theta;
	T.Radius = R;
	T.Into = (T.Start - A) | D;
	T.Out = (X + Next * Tan - B) | Next;
	T.OutLat = Lat;
	return T;
}

ADLTraffic::ADLTraffic()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector2D ADLTraffic::Camera() const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	return Cam ? FVector2D(Cam->GetCameraLocation()) : FVector2D::ZeroVector;
}

void ADLTraffic::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Shell = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageBody.SM_VintageBody"));
	UStaticMesh* Wheel = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SM_VintageWheel.SM_VintageWheel"));
	if (!Shell || !Wheel)
	{
		UE_LOG(LogTemp, Warning, TEXT("ADLTraffic: /Game/Vehicles is missing; no traffic"));
		SetActorTickEnabled(false);
		return;
	}

	// The streets, less the dead ends (Pier 9, the causeway): cut those off until every crossing has two ways out.
	Nodes = TArray<FVector2f>(DLStory::RoadNodes());
	Links = DLStory::RoadLinks();
	for (bool bCut = true; bCut;)
	{
		bCut = false;
		for (int32 i = 0; i < Links.Num(); ++i)
			if (Links[i].Num() == 1) { Links[Links[i][0]].Remove(i); Links[i].Reset(); bCut = true; }
	}

	// What's parked at the kerbs: the cars near the case, the rest of the city's, and the cabs.
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (const UStaticMesh* M = It->GetStaticMeshComponent()->GetStaticMesh(); M && (M->GetName().StartsWith(TEXT("SM_Vintage")) || M->GetName().StartsWith(TEXT("SM_Car"))))
			Parked.Add(FVector2D(It->GetActorLocation()));
	for (TActorIterator<ADLInstances> It(GetWorld()); It; ++It)
		if (It->Tags.ContainsByPredicate([](FName Tag) { return Tag.ToString().StartsWith(TEXT("Car")); }))
			for (int32 i = 0; i < It->Copies->GetInstanceCount(); ++i)
			{
				FTransform X;
				It->Copies->GetInstanceTransform(i, X, true);
				Parked.Add(FVector2D(X.GetLocation()));
			}
	for (TActorIterator<ACabStand> It(GetWorld()); It; ++It) Parked.Add(FVector2D(It->GetActorLocation()));
	for (TActorIterator<ADLCar> It(GetWorld()); It; ++It) Others.Add(*It);

	Rng.Initialize(1938);
	UDLAudio* Audio = UDLAudio::Get(this);
	Cars.SetNum(Count);
	for (int32 k = 0; k < Count; ++k)
	{
		FDLTrafficCar& Car = Cars[k];
		Car.Body = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Car%d"), k));
		Car.Body->SetupAttachment(RootComponent);
		Car.Body->SetUsingAbsoluteLocation(true);
		Car.Body->SetUsingAbsoluteRotation(true);
		Car.Body->SetMobility(EComponentMobility::Movable);
		Car.Body->SetStaticMesh(Shell);
		Car.Body->SetCollisionProfileName(TEXT("BlockAll"));
		Car.Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Car.Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Car.Body->SetCanEverAffectNavigation(false); // it moves: don't rebuild the cops' navmesh round it
		Car.Body->SetCullDistance(15000.f);
		float Pick = Rng.FRandRange(0.f, 108.f);
		int32 Paint = 0;
		while (Paint < UE_ARRAY_COUNT(Weights) - 1 && Pick > Weights[Paint]) Pick -= Weights[Paint++];
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Vehicles/MI_Vintage_Paint%s.MI_Vintage_Paint%s"), Paints[Paint], Paints[Paint])))
			Car.Body->SetMaterial(2, M);
		Car.Body->RegisterComponent();
		AddInstanceComponent(Car.Body);
		const int32 Glass = Car.Body->GetMaterialIndex(TEXT("Slot6"));
		if (UMaterialInstanceDynamic* Lamps = Glass != INDEX_NONE ? Car.Body->CreateDynamicMaterialInstance(Glass) : nullptr) Lamps->SetScalarParameterValue(TEXT("Glow"), 4.f); // lit

		for (int32 i = 0; i < 4; ++i)
		{
			UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Car%dWheel%d"), k, i));
			W->SetupAttachment(Car.Body);
			W->SetRelativeLocation(DLVintage::WheelAt[i]);
			W->SetStaticMesh(Wheel);
			W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			W->SetCanEverAffectNavigation(false);
			W->SetCullDistance(9000.f);
			W->RegisterComponent();
			AddInstanceComponent(W);
			Car.Wheels.Add(W);
		}
		if (Audio) Car.Sound = Audio->Attach(TEXT("SFX_EngineDrive"), Car.Body);
		if (Car.Sound) Car.Sound->SetVolumeMultiplier(0.f);
		Car.Body->SetVisibility(false, true); // until it has a street
		Car.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Place(Car, true);
	}
}

void ADLTraffic::Enter(FDLTrafficCar& Car, int32 From, int32 To, float S)
{
	Car.A = From;
	Car.B = To;
	Car.S = S;
	Car.bCorner = false;
	Car.bPassing = false;
	// Which way at the far end: any street but the one we came down.
	TArray<int32> Ways = Links[To];
	Ways.Remove(From);
	Car.C = Ways.IsEmpty() ? From : Ways[Rng.RandHelper(Ways.Num())];
}

void ADLTraffic::Place(FDLTrafficCar& Car, bool bNear)
{
	// A street out of sight but not out of earshot: 25 m off at the start, then 110 to 200 m.
	const FVector2D Cam = Camera();
	const float Near = bNear ? 2500.f : 11000.f, Far = 20000.f;
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const int32 A = Rng.RandHelper(Links.Num());
		if (Links[A].IsEmpty()) continue;
		const int32 B = Links[A][Rng.RandHelper(Links[A].Num())];
		const FVector2D From = Node(A), D = (Node(B) - From).GetSafeNormal();
		const float Len = FVector2D::Distance(From, Node(B));
		if (Len < 2.f * Corner + 800.f) continue;
		const float S = Rng.FRandRange(Corner + 400.f, Len - Corner - 400.f);
		const FVector2D At = From + D * S + Right(D) * Lane;
		const float Off = FVector2D::Distance(At, Cam);
		if (Off < Near || Off > Far) continue;
		if (Parked.ContainsByPredicate([&](const FVector2D& P) { return FVector2D::DistSquared(P, At) < FMath::Square(700.f); })) continue;
		if (Cars.ContainsByPredicate([&](const FDLTrafficCar& O) { return &O != &Car && FVector2D::DistSquared(O.Pos, At) < FMath::Square(1500.f); })) continue;
		Enter(Car, A, B, S);
		Car.Lat = Lane;
		Car.Speed = Cruise * 0.6f;
		Car.Waited = Car.Ghost = 0.f;
		Car.Pos = At;
		Car.Dir = D;
		Car.Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		Car.Body->SetVisibility(true, true);
		Car.Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Pose(Car, 0.f);
		return;
	}
	// ponytail: nowhere in range (the camera is off the map, in a room): it drives on (or stays hidden) and tries next frame.
}

void ADLTraffic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const FVector2D Cam = Camera();
	for (FDLTrafficCar& Car : Cars)
	{
		if (!Car.Body->IsVisible() || FVector2D::Distance(Car.Pos, Cam) > 24000.f) { Place(Car, false); continue; }
		Drive(Car, Dt);
		Pose(Car, Dt);
	}
}

void ADLTraffic::Movers(TArray<FDLMover>& Out) const
{
	for (const FDLTrafficCar& Car : Cars) if (Car.Body && Car.Body->IsVisible()) Out.Add({ Car.Pos, Car.Dir * Car.Speed });
	for (const TWeakObjectPtr<AActor>& O : Others)
		if (const ADLCar* It = Cast<ADLCar>(O.Get())) Out.Add({ FVector2D(It->GetActorLocation()), FVector2D(It->GetActorForwardVector()).GetSafeNormal() * It->GetSpeed() });
}

void ADLTraffic::Bump(const UPrimitiveComponent* Hit, float Impact)
{
	for (FDLTrafficCar& Car : Cars)
		if (Car.Body == Hit)
		{
			Car.Speed = 0.f;
			Car.Stunned = FMath::Clamp(Impact / 400.f, 1.f, 4.f);
			Car.Horn = 0.f;
			Honk(Car);
		}
}

void ADLTraffic::Honk(FDLTrafficCar& Car)
{
	if (Car.Horn > 0.f) return;
	Car.Horn = Rng.FRandRange(3.f, 5.f);
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Sfx(TEXT("SFX_Horn"), FVector(Car.Pos, Car.Z + 80.f), 0.8f, /*bFar*/ true);
}

void ADLTraffic::Drive(FDLTrafficCar& Car, float Dt)
{
	if (Car.Stunned > 0.f) { Car.Stunned -= Dt; Car.Speed = 0.f; return; } // shaken, sitting where you hit it

	const FVector2D From = Node(Car.A), To = Node(Car.B), Then = Node(Car.C), D = (To - From).GetSafeNormal(), R = Right(D);
	const FVector2D Next = (Then - To).GetSafeNormal();
	// The turn ahead (from where we are across the street now), or the one we're on.
	const FDLTurn Turn = Car.bCorner ? Car.Turn : MakeTurn(From, To, Then, Car.Lat);
	const float Rear = Car.S - RearAxle;                                     // the rear axle, cm along A-B
	const float Bend = FMath::Min(Cruise, FMath::Sqrt(Grip * Turn.Radius));  // as fast as the tyres hold round it

	// The way we're about to go: on to the turn, round it and into the next street (where the middle of the car goes).
	TArray<FVector2D, TInlineAllocator<12>> Path = { Car.Pos };
	for (int32 k = 0; k <= 6; ++k)
	{
		const float T = FMath::Lerp(Car.bCorner ? Car.T : 0.f, 1.f, k / 6.f);
		Path.Add(Turn.At(T) + Turn.Dir(T) * RearAxle);
	}
	Path.Add(Path.Last() + Next * 2500.f);

	// How far we can go: the nearest car or person on that way, less the room to stop.
	const float Look = 600.f + Car.Speed * 1.5f;
	float Gap = TNumericLimits<float>::Max();
	enum { Person, Traffic, Yours } Blocker = Person;
	bool bCarAhead = false;
	auto Ahead = [&](const FVector2D& P, float Width, float Size, decltype(Blocker) Kind)
	{
		if ((P - Car.Pos | Car.Dir) <= 0.f) return; // behind us
		float Along = 0.f;
		for (int32 i = 1; i < Path.Num() && Along < Look + Size; ++i)
		{
			const FVector2D Seg = Path[i] - Path[i - 1];
			const float L = Seg.Size();
			const float T = L > 1.f ? FMath::Clamp((P - Path[i - 1]) | Seg, 0.f, L * L) / (L * L) : 0.f;
			if (FVector2D::DistSquared(P, Path[i - 1] + Seg * T) < Width * Width)
			{
				if (Along + T * L - Size < Gap) { Gap = Along + T * L - Size; bCarAhead = Kind != Person; Blocker = Kind; }
				return;
			}
			Along += L;
		}
	};
	if (Car.Ghost <= 0.f)
		for (const FDLTrafficCar& O : Cars) if (&O != &Car && O.Body->IsVisible()) Ahead(O.Pos, 200.f, CarLength, Traffic);
	// Your car is never driven through, however long it blocks the way. It's seen as wide and as long as it stands
	// across our way (one parked across the street fills it).
	float Dodge = 0.f;     // where across our street to go, to keep clear of it (0: no need)
	bool bComing = false;  // it's coming at us down our side of the street
	for (const TWeakObjectPtr<AActor>& O : Others)
		if (const ADLCar* It = Cast<ADLCar>(O.Get()))
		{
			const FVector2D At(It->GetActorLocation()), Fwd = FVector2D(It->GetActorForwardVector()).GetSafeNormal();
			const float Sin = FMath::Abs(Fwd ^ Car.Dir), Cos = FMath::Abs(Fwd | Car.Dir);
			Ahead(At, HalfWidth + 236.f * Sin + 96.f * Cos, CarLength * 0.5f + 236.f * Cos + 96.f * Sin, Yours);
			const float Along = (At - Car.Pos) | Car.Dir, Side = (At - From) | R;
			if (Along <= 0.f || Along > 2500.f || FMath::Abs(Side - Car.Lat) > 400.f) continue;
			Dodge = Side > Car.Lat ? 60.f : Squeeze;
			bComing |= Along < 1800.f && FMath::Abs(Side - Car.Lat) < 220.f && -((Fwd * It->GetSpeed()) | Car.Dir) > 500.f;
		}
	TArray<FOverlapResult> People;
	GetWorld()->OverlapMultiByObjectType(People, FVector(Car.Pos, Car.Z + 100.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Look + CarLength));
	for (const FOverlapResult& P : People) if (const AActor* Who = P.GetActor()) Ahead(FVector2D(Who->GetActorLocation()), 150.f, CarLength * 0.5f + 50.f, Person);

	float LatTo = Lane;
	if (!Car.bCorner)
	{
		// The nearest parked car on our side of the street, ahead or alongside.
		float Park = TNumericLimits<float>::Max();
		auto Kerbside = [&](const FVector2D& P)
		{
			const FVector2D Rel = P - From;
			const float Along = (Rel | D) - Car.S, Side = Rel | R;
			if (Side > 60.f && Side < 420.f && Along > -CarLength && Along < 1800.f) Park = FMath::Min(Park, Along);
		};
		for (const FVector2D& P : Parked) Kerbside(P);
		for (const TWeakObjectPtr<AActor>& O : Others) // your car, stopped at our kerb: pull round it like any other
			if (const ADLCar* It = Cast<ADLCar>(O.Get()); It && FMath::Abs(It->GetSpeed()) < 50.f) Kerbside(FVector2D(It->GetActorLocation()));
		if (Park < 1800.f)
		{
			// Pull out round it only with the other lane clear to well past it; otherwise wait behind it, tucked in to
			// the kerb so a car coming the other way can get by. Two cars both waiting like that: the first one goes.
			const int32 Me = &Car - Cars.GetData();
			const FDLTrafficCar* Coming = Cars.FindByPredicate([&](const FDLTrafficCar& O)
			{
				const FVector2D Rel = O.Pos - Car.Pos;
				const float Along = Rel | D, Side = Rel | R;
				const bool bWaiting = O.Speed < 30.f && O.Lat > Squeeze - 20.f && !O.bPassing;
				return &O != &Car && O.Body->IsVisible() && Along > -CarLength && Along < Park + 2800.f && Side < 0.f && Side > -600.f
					&& (O.Dir | D) < -0.3f && !(bWaiting && Me < &O - Cars.GetData());
			});
			if (Car.bPassing || !Coming) { Car.bPassing = true; LatTo = Pass; }
			else { Gap = FMath::Min(Gap, Park - CarLength - 150.f); if (Park > CarLength + 100.f) LatTo = Squeeze; }
		}
		else
		{
			Car.bPassing = false;
			// Someone coming the other way round a parked car of theirs: in to the kerb to let them by.
			if (Cars.ContainsByPredicate([&](const FDLTrafficCar& O)
			{
				const FVector2D Rel = O.Pos - Car.Pos;
				return &O != &Car && O.Body->IsVisible() && O.bPassing && (O.Dir | D) < -0.3f && (Rel | D) > 0.f && (Rel | D) < 2500.f;
			})) LatTo = Squeeze;
		}
		if (Dodge != 0.f && !Car.bPassing) LatTo = Dodge; // your car beside our way: over in the lane, away from it
		// Into position for the turn (nearer the middle, for a sharp one to the right), and slow for it.
		if (Turn.Into - Rear < 1500.f && !Car.bPassing) LatTo = FMath::Min(LatTo, TurnLane(From, To, Then));
		if (Turn.Sweep != 0.f) Gap = FMath::Min(Gap, (Turn.Into - Rear) * 2.f + Bend / 1.1f);
	}

	// The horn: held up by your car for a second and a half, or it's coming at us down our side.
	Car.Horn = FMath::Max(0.f, Car.Horn - Dt);
	Car.Blocked = Blocker == Yours && Car.Speed < 80.f ? Car.Blocked + Dt : 0.f;
	if (Car.Blocked > 1.5f || bComing) Honk(Car);

	// ponytail: two of ours nose to nose with nowhere to go would wait for ever; after 8 s they drive through each
	// other (never through yours).
	Car.Waited = Car.Speed < 10.f && bCarAhead && Blocker == Traffic ? Car.Waited + Dt : 0.f;
	if (Car.Waited > 8.f) { Car.Ghost = 4.f; Car.Waited = 0.f; }
	Car.Ghost = FMath::Max(0.f, Car.Ghost - Dt);

	const float Want = FMath::Clamp(Gap * 1.1f, 0.f, Car.bCorner ? Bend : Cruise);
	Car.Speed = FMath::FInterpConstantTo(Car.Speed, Want, Dt, Want > Car.Speed ? 350.f : 1500.f);
	const float Move = Car.Speed * Dt;

	if (!Car.bCorner)
	{
		const float Was = Car.Lat;
		Car.Lat = FMath::FInterpConstantTo(Car.Lat, LatTo, Dt, 40.f + Car.Speed * 0.3f);
		Car.S += Move;
		Car.Pos = From + D * Car.S + R * Car.Lat;
		Car.Dir = (D * FMath::Max(Car.Speed, 1.f) + R * (Car.Lat - Was) / FMath::Max(Dt, 1e-3f)).GetSafeNormal();
		if (Car.S - RearAxle >= Turn.Into)
		{
			Car.bCorner = true;
			Car.T = 0.f;
			Car.Turn = MakeTurn(From, To, Then, Car.Lat);
		}
	}
	else
	{
		// Round the circle with the rear axle on it; the body points along it, so the front swings wide as a real car's does.
		Car.T += Move / FMath::Max(Car.Turn.Length(), 1.f);
		if (Car.T >= 1.f)
		{
			const FDLTurn Done = Car.Turn;
			const int32 B = Car.B;
			Enter(Car, B, Car.C, Done.Out + RearAxle + (Car.T - 1.f) * Done.Length());
			Car.Lat = Done.OutLat; // and ease back out to the lane from there
			const FVector2D ND = (Node(Car.B) - Node(B)).GetSafeNormal();
			Car.Pos = Node(B) + ND * Car.S + Right(ND) * Car.Lat;
			Car.Dir = ND;
		}
		else
		{
			Car.Dir = Car.Turn.Dir(Car.T);
			Car.Pos = Car.Turn.At(Car.T) + Car.Dir * RearAxle;
		}
	}
}

void ADLTraffic::Pose(FDLTrafficCar& Car, float Dt)
{
	// On the road, facing the way it's going, the wheels rolling and the front pair turned into the bend.
	FHitResult Ground;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLTraffic), false, this);
	const FVector At(Car.Pos, 0.f);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.f, 0.f, 400.f), At - FVector(0.f, 0.f, 400.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
		Car.Z = Ground.ImpactPoint.Z;
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Car.Dir.Y, Car.Dir.X));
	const float YawRate = Dt > 0.f ? FMath::FindDeltaAngleDegrees(Car.Yaw, Yaw) / Dt : 0.f;
	Car.Yaw = Yaw;
	Car.Body->SetWorldLocationAndRotation(FVector(Car.Pos, Car.Z), FRotator(0.f, Yaw, 0.f));

	Car.Spin = FMath::Fmod(Car.Spin + FMath::RadiansToDegrees(Car.Speed * Dt / ADLCar::WheelRadius), 360.f);
	const float Steer = FMath::RadiansToDegrees(FMath::Atan(Wheelbase * FMath::DegreesToRadians(YawRate) / FMath::Max(Car.Speed, 100.f)));
	Car.Steer = FMath::FInterpTo(Car.Steer, FMath::Clamp(Steer, -30.f, 30.f), Dt, 6.f);
	for (int32 i = 0; i < Car.Wheels.Num(); ++i)
		Car.Wheels[i]->SetRelativeRotation(FQuat(FRotator(0.f, i < 2 ? Car.Steer : 0.f, 0.f)) * FQuat(FRotator(-Car.Spin, 0.f, 0.f)) * FQuat(FRotator(0.f, i % 2 ? 180.f : 0.f, 0.f)));

	if (Car.Sound)
	{
		const float Pace = Car.Speed / Cruise;
		Car.Sound->SetVolumeMultiplier(UDLSettings::Get().Bus(UDLSettings::Get().Options.SfxVolume) * (0.3f + 0.6f * Pace));
		Car.Sound->SetPitchMultiplier(0.55f + 0.85f * Pace);
	}
}
