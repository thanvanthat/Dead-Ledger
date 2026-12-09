#include "DLJolt.h"
#include "DLAnimInstance.h"
#include "DLCar.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

THIRD_PARTY_INCLUDES_START
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
THIRD_PARTY_INCLUDES_END

DEFINE_LOG_CATEGORY_STATIC(LogDLJolt, Log, All);

namespace
{
	using namespace JPH;
	constexpr float M = 0.01f; // metres per centimetre
	constexpr float Step = 1.f / 60.f;
	constexpr float Reach = 5000.f; // cm: how far round anything moving the street is streamed in

	Vec3 J(const FVector& V) { return Vec3(float(V.X) * M, float(V.Y) * M, float(V.Z) * M); }
	Vec3 JDir(const FVector& V) { return Vec3(float(V.X), float(V.Y), float(V.Z)); }
	Quat J(const FQuat& Q) { return Quat(float(Q.X), float(Q.Y), float(Q.Z), float(Q.W)).Normalized(); }
	FVector U(Vec3Arg V) { return FVector(V.GetX(), V.GetY(), V.GetZ()) / M; }
	FQuat U(QuatArg Q) { return FQuat(Q.GetX(), Q.GetY(), Q.GetZ(), Q.GetW()); }
	const FQuat YToZ(FVector::XAxisVector, UE_HALF_PI); // Jolt's capsules lie along Y; Unreal's along Z

	// Static street; things Jolt moves; people and traffic, mirrored in and moved by Unreal.
	namespace Layer { constexpr ObjectLayer Static = 0, Moving = 1, Mirror = 2, Count = 3; }
	namespace Broad { const BroadPhaseLayer Static(0), Moving(1); constexpr uint Count = 2; }

	struct FLayers final : BroadPhaseLayerInterface
	{
		uint GetNumBroadPhaseLayers() const override { return Broad::Count; }
		BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer L) const override { return L == Layer::Static ? Broad::Static : Broad::Moving; }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
		const char* GetBroadPhaseLayerName(BroadPhaseLayer L) const override { return L == Broad::Static ? "Static" : "Moving"; }
#endif
	};
	struct FLayerVsBroad final : ObjectVsBroadPhaseLayerFilter
	{
		bool ShouldCollide(ObjectLayer L, BroadPhaseLayer B) const override { return L == Layer::Moving || B == Broad::Moving; }
	};
	struct FLayerPairs final : ObjectLayerPairFilter
	{
		bool ShouldCollide(ObjectLayer A, ObjectLayer B) const override { return A == Layer::Moving || B == Layer::Moving; }
	};

	// The car hitting things, gathered on Jolt's threads and handed out on the game thread.
	struct FRawCrash { BodyID Other; Vec3 Point, Normal; float Impact; };
	struct FContacts final : ContactListener
	{
		BodyID Car;
		FCriticalSection Lock;
		TArray<FRawCrash> Crashes;
		void OnContactAdded(const Body& A, const Body& B, const ContactManifold& Manifold, ContactSettings&) override
		{
			if (Car.IsInvalid() || (A.GetID() != Car && B.GetID() != Car)) return;
			const bool bCarFirst = A.GetID() == Car;
			const Body& Mine = bCarFirst ? A : B;
			const Body& Other = bCarFirst ? B : A;
			const Vec3 Into = bCarFirst ? Manifold.mWorldSpaceNormal : -Manifold.mWorldSpaceNormal; // from the car into Other
			const RVec3 P = bCarFirst ? Manifold.GetWorldSpaceContactPointOn1(0) : Manifold.GetWorldSpaceContactPointOn2(0);
			const float Impact = (Mine.GetPointVelocity(P) - Other.GetPointVelocity(P)).Dot(Into);
			if (Impact < 0.8f) return; // a nudge, or resting against it
			FScopeLock Locked(&Lock);
			Crashes.Add({ Other.GetID(), Vec3(P), -Into, Impact });
		}
	};

	void JoltOnce()
	{
		static bool bDone = false;
		if (bDone) return;
		bDone = true;
		RegisterDefaultAllocator();
		Trace = [](const char* Format, ...)
		{
			char Buf[1024];
			va_list Args;
			va_start(Args, Format);
			FCStringAnsi::GetVarArgs(Buf, sizeof(Buf), Format, Args);
			va_end(Args);
			UE_LOG(LogDLJolt, Log, TEXT("%hs"), Buf);
		};
		Factory::sInstance = new Factory(); // ponytail: lives as long as the process, like Jolt's samples
		RegisterTypes();
	}

	// The parts of a falling body: bone, the bone its capsule reaches to, the part it hangs from, radius (m).
	struct FPartDef { const TCHAR* Bone; const TCHAR* To; int32 Parent; float Radius; };
	const FPartDef GParts[] = {
		{ TEXT("pelvis"), TEXT("spine_02"), -1, 0.14f }, { TEXT("spine_03"), TEXT("neck_01"), 0, 0.15f }, { TEXT("head"), nullptr, 1, 0.11f },
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"), 1, 0.055f }, { TEXT("lowerarm_l"), TEXT("hand_l"), 3, 0.045f },
		{ TEXT("upperarm_r"), TEXT("lowerarm_r"), 1, 0.055f }, { TEXT("lowerarm_r"), TEXT("hand_r"), 5, 0.045f },
		{ TEXT("thigh_l"), TEXT("calf_l"), 0, 0.08f }, { TEXT("calf_l"), TEXT("foot_l"), 7, 0.06f },
		{ TEXT("thigh_r"), TEXT("calf_r"), 0, 0.08f }, { TEXT("calf_r"), TEXT("foot_r"), 9, 0.06f },
	};
	constexpr int32 NumParts = UE_ARRAY_COUNT(GParts);

	// Street props that come loose, and how heavy they are (kg).
	float LooseMass(const UStaticMesh* Mesh)
	{
		const FString Name = Mesh ? Mesh->GetName() : FString();
		return Name == TEXT("SM_Bin") ? 18.f : Name == TEXT("SM_Barrels") ? 260.f : 0.f;
	}
}

struct FDLJoltWorld
{
	FLayers Layers;
	FLayerVsBroad LayerVsBroad;
	FLayerPairs Pairs;
	FContacts Contacts;
	TUniquePtr<TempAllocatorImpl> Temp;
	TUniquePtr<JobSystemThreadPool> Jobs;
	TUniquePtr<PhysicsSystem> Sys;
	UWorld* World = nullptr;
	float Clock = 0.f, Since = 0.f, NextStream = 0.f;

	// Where each body came from in Unreal (statics and mirrors), for crash reports.
	struct FSource { TWeakObjectPtr<UPrimitiveComponent> Comp; int32 Item = INDEX_NONE; };
	using FKey = TPair<const UPrimitiveComponent*, int32>;
	struct FStatic { BodyID Id; FSource From; int32 Seen = 0; };
	TMap<FKey, FStatic> Statics;
	TMap<uint32, FSource> Sources;
	int32 Pass = 0;
	TMap<TPair<const UBodySetup*, FIntVector>, RefConst<Shape>> Shapes;

	struct FMirror { BodyID Id; TWeakObjectPtr<UPrimitiveComponent> Comp; int32 Seen = 0; };
	TMap<const UPrimitiveComponent*, FMirror> Mirrors;

	// The car.
	BodyID CarId;
	TWeakObjectPtr<AActor> CarActor;
	Ref<VehicleConstraint> Vehicle;
	WheeledVehicleController* Controller = nullptr;
	FTransform CarPlaced = FTransform::Identity; // where we last put the actor: anything else moved it
	float WheelRest[4] = {};

	// Props.
	struct FLoose
	{
		BodyID Id;
		TWeakObjectPtr<UStaticMeshComponent> Shown;
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism; // the instance it stood in for, if any
		int32 Item = INDEX_NONE;
		FVector Scale = FVector::OneVector;
		float Quiet = 0.f;
	};
	TArray<FLoose> Loose;
	TSet<FKey> LooseKeys;
	TWeakObjectPtr<AActor> PropHolder;

	// Falling bodies.
	struct FRagdoll
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		BodyID Parts[NumParts];
		TArray<Ref<Constraint>> Joints;
		FTransform PartToBone[NumParts];   // bone = PartToBone * part (world)
		int32 BoneOf[NumParts];
		TArray<FTransform> Local;          // every bone relative to its parent, as it was when they fell
		TArray<int32> Parent;
		TArray<int32> PartOfBone;          // mesh bone -> part, or INDEX_NONE
	};
	TArray<FRagdoll> Ragdolls;
	Ref<GroupFilterTable> RagdollFilter;
	uint32 NextGroup = 1;

	explicit FDLJoltWorld(UWorld* InWorld) : World(InWorld)
	{
		JoltOnce();
		Temp = MakeUnique<TempAllocatorImpl>(16 * 1024 * 1024);
		Jobs = MakeUnique<JobSystemThreadPool>(cMaxPhysicsJobs, cMaxPhysicsBarriers, 2);
		Sys = MakeUnique<PhysicsSystem>();
		Sys->Init(8192, 0, 8192, 4096, Layers, LayerVsBroad, Pairs);
		Sys->SetGravity(Vec3(0.f, 0.f, -9.81f));
		Sys->SetContactListener(&Contacts);
		RagdollFilter = new GroupFilterTable(NumParts);
		for (int32 A = 0; A < NumParts; ++A)
			for (int32 B = A + 1; B < NumParts; ++B) RagdollFilter->DisableCollision(A, B);
	}

	~FDLJoltWorld()
	{
		BodyInterface& Bi = Sys->GetBodyInterface();
		if (Vehicle) { Sys->RemoveStepListener(Vehicle); Sys->RemoveConstraint(Vehicle); }
		for (FRagdoll& R : Ragdolls) DropRagdoll(R);
		BodyIDVector All;
		Sys->GetBodies(All);
		for (const BodyID& Id : All) { Bi.RemoveBody(Id); Bi.DestroyBody(Id); }
	}

	BodyInterface& Bodies() { return Sys->GetBodyInterface(); }

	// ---------------------------------------------------------------- shapes from Unreal collision

	static RefConst<Shape> Made(const ShapeSettings& S)
	{
		ShapeSettings::ShapeResult R = S.Create();
		if (R.HasError()) { UE_LOG(LogDLJolt, Warning, TEXT("shape: %hs"), R.GetError().c_str()); return nullptr; }
		return R.Get();
	}

	// The body setup's simple collision, or its collision mesh, at this scale (cm). Convex only for moving bodies.
	RefConst<Shape> ShapeOf(const UBodySetup* B, const FVector& Scale, bool bMoving)
	{
		if (!B) return nullptr;
		const FIntVector ScaleKey(FMath::RoundToInt(Scale.X * 1000), FMath::RoundToInt(Scale.Y * 1000), FMath::RoundToInt(Scale.Z * 1000) + (bMoving ? 1 << 30 : 0));
		if (const RefConst<Shape>* Have = Shapes.Find({ B, ScaleKey })) return *Have;

		StaticCompoundShapeSettings Parts;
		int32 N = 0;
		RefConst<Shape> Only;
		Vec3 OnlyAt = Vec3::sZero();
		Quat OnlyRot = Quat::sIdentity();
		auto Add = [&](const FVector& At, const FQuat& Rot, RefConst<Shape> S)
		{
			if (!S) return;
			Parts.AddShape(J(At), J(Rot), S);
			Only = S; OnlyAt = J(At); OnlyRot = J(Rot);
			++N;
		};
		const FKAggregateGeom& Agg = B->AggGeom;
		const bool bComplex = B->GetCollisionTraceFlag() == CTF_UseComplexAsSimple && !bMoving;
		if (!bComplex)
		{
			for (const FKBoxElem& E : Agg.BoxElems)
			{
				const Vec3 Half = Vec3(FMath::Abs(E.X * Scale.X), FMath::Abs(E.Y * Scale.Y), FMath::Abs(E.Z * Scale.Z)) * (0.5f * M);
				const float Small = FMath::Max(Half.ReduceMin(), 0.002f);
				Add(E.Center * Scale, E.Rotation.Quaternion(), new BoxShape(Vec3::sMax(Half, Vec3::sReplicate(0.002f)), FMath::Min(0.02f, Small * 0.5f)));
			}
			const float Most = Scale.GetAbsMax();
			for (const FKSphereElem& E : Agg.SphereElems) Add(E.Center * Scale, FQuat::Identity, new SphereShape(FMath::Max(E.Radius * Most * M, 0.005f)));
			for (const FKSphylElem& E : Agg.SphylElems)
				Add(E.Center * Scale, E.Rotation.Quaternion() * YToZ, new CapsuleShape(FMath::Max(E.Length * 0.5f * FMath::Abs(Scale.Z) * M, 0.001f), FMath::Max(E.Radius * FMath::Max(FMath::Abs(Scale.X), FMath::Abs(Scale.Y)) * M, 0.005f)));
			for (const FKConvexElem& E : Agg.ConvexElems)
			{
				Array<Vec3> Points;
				const FTransform T = E.GetTransform();
				for (const FVector& V : E.VertexData) Points.push_back(J(T.TransformPosition(V) * Scale));
				if (Points.size() >= 4) Add(FVector::ZeroVector, FQuat::Identity, Made(ConvexHullShapeSettings(Points)));
			}
		}
		if (N == 0 && !bMoving)
		{
			for (const Chaos::FTriangleMeshImplicitObjectPtr& Tri : B->TriMeshGeometries)
			{
				if (!Tri) continue;
				VertexList Verts;
				IndexedTriangleList Tris;
				const auto& P = Tri->Particles();
				for (uint32 i = 0; i < P.Size(); ++i)
				{
					const FVector V = FVector(P.GetX(i)) * Scale;
					Verts.push_back(Float3(float(V.X) * M, float(V.Y) * M, float(V.Z) * M));
				}
				const bool bFlip = Scale.X * Scale.Y * Scale.Z < 0.f; // mirrored: the winding turns over
				auto Push = [&](uint32 A, uint32 Bb, uint32 C) { Tris.push_back(bFlip ? IndexedTriangle(A, C, Bb) : IndexedTriangle(A, Bb, C)); };
				const Chaos::FTrimeshIndexBuffer& I = Tri->Elements();
				if (I.RequiresLargeIndices()) for (const auto& T : I.GetLargeIndexBuffer()) Push(T[0], T[1], T[2]);
				else for (const auto& T : I.GetSmallIndexBuffer()) Push(T[0], T[1], T[2]);
				if (!Tris.empty()) Add(FVector::ZeroVector, FQuat::Identity, Made(MeshShapeSettings(std::move(Verts), std::move(Tris))));
			}
		}
		if (N == 0 && bMoving && B->AggGeom.GetElementCount() == 0) // a moving thing with only a mesh: its box
		{
			const UStaticMesh* Mesh = Cast<UStaticMesh>(B->GetOuter());
			const FBox Box = Mesh ? Mesh->GetBoundingBox() : FBox(ForceInit);
			if (Box.IsValid) Add(Box.GetCenter() * Scale, FQuat::Identity, new BoxShape(J(Box.GetExtent() * Scale.GetAbs()).Abs() + Vec3::sReplicate(0.005f)));
		}
		RefConst<Shape> Result;
		if (N == 1) Result = OnlyAt.IsNearZero() && OnlyRot.IsClose(Quat::sIdentity()) ? Only : Made(RotatedTranslatedShapeSettings(OnlyAt, OnlyRot, Only));
		else if (N > 1) Result = Made(Parts);
		Shapes.Add({ B, ScaleKey }, Result);
		return Result;
	}

	static bool InstanceTransform(const UPrimitiveComponent* C, int32 Item, FTransform& Out)
	{
		if (const UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(C))
			return Item != INDEX_NONE && Ism->GetInstanceTransform(Item, Out, true);
		Out = C->GetComponentTransform();
		return true;
	}

	// ---------------------------------------------------------------- streaming the street in

	TArray<FVector> Focus() const
	{
		TArray<FVector> Out;
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(World, 0)) Out.Add(P->GetActorLocation());
		if (CarActor.IsValid()) Out.Add(CarActor->GetActorLocation());
		for (const FLoose& L : Loose) if (L.Shown.IsValid()) Out.Add(L.Shown->GetComponentLocation());
		for (const FRagdoll& R : Ragdolls) if (R.Mesh.IsValid()) Out.Add(R.Mesh->GetComponentLocation());
		// ponytail: one 50 m sphere per focus; merge nearby ones if the queries ever show up in a profile
		for (int32 i = Out.Num() - 1; i > 0; --i)
			for (int32 k = 0; k < i; ++k) if (FVector::DistSquared(Out[i], Out[k]) < FMath::Square(Reach * 0.4f)) { Out.RemoveAtSwap(i); break; }
		return Out;
	}

	bool Ours(const AActor* A) const { return A && (A == CarActor.Get() || A == PropHolder.Get()); }

	void Stream(const TArray<FVector>& Around)
	{
		++Pass;
		BodyInterface& Bi = Bodies();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DLJoltStream), false);
		for (const FVector& At : Around)
		{
			TArray<FOverlapResult> Hits;
			World->OverlapMultiByObjectType(Hits, At, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Reach), Q);
			for (const FOverlapResult& H : Hits)
			{
				UPrimitiveComponent* C = H.GetComponent();
				if (!C || C->Mobility == EComponentMobility::Movable || Ours(C->GetOwner())) continue;
				if (C->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
				const int32 Item = C->IsA<UInstancedStaticMeshComponent>() ? H.ItemIndex : INDEX_NONE;
				const FKey Key(C, Item);
				if (LooseKeys.Contains(Key)) continue;
				if (FStatic* Have = Statics.Find(Key)) { Have->Seen = Pass; continue; }
				FTransform T;
				if (!InstanceTransform(C, Item, T)) continue;
				const RefConst<Shape> S = ShapeOf(C->GetBodySetup(), T.GetScale3D(), false);
				if (!S) continue;
				BodyCreationSettings Bs(S, J(T.GetLocation()), J(T.GetRotation()), EMotionType::Static, Layer::Static);
				const UPhysicalMaterial* Surface = C->BodyInstance.GetSimplePhysicalMaterial();
				Bs.mFriction = Surface ? Surface->Friction : 0.7f; // Jolt's own default, 0.2, is ice
				const BodyID Id = Bi.CreateAndAddBody(Bs, EActivation::DontActivate);
				if (Id.IsInvalid()) continue;
				Statics.Add(Key, { Id, { C, Item }, Pass });
				Sources.Add(Id.GetIndexAndSequenceNumber(), { C, Item });
			}

			// People and traffic: kinematic copies that follow them.
			TArray<FOverlapResult> Movers;
			FCollisionObjectQueryParams Kinds;
			Kinds.AddObjectTypesToQuery(ECC_Pawn);
			Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
			Kinds.AddObjectTypesToQuery(ECC_WorldStatic); // traffic cars are BlockAll, but movable
			World->OverlapMultiByObjectType(Movers, At, FQuat::Identity, Kinds, FCollisionShape::MakeSphere(Reach * 0.8f), Q);
			for (const FOverlapResult& H : Movers)
			{
				UPrimitiveComponent* C = H.GetComponent();
				if (!C || C->Mobility != EComponentMobility::Movable || Ours(C->GetOwner()) || C->IsA<USkeletalMeshComponent>()) continue;
				if (C->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || !C->IsCollisionEnabled()) continue;
				if (FMirror* Have = Mirrors.Find(C)) { Have->Seen = Pass; continue; }
				RefConst<Shape> S;
				FQuat Turn = FQuat::Identity;
				if (const UCapsuleComponent* Cap = Cast<UCapsuleComponent>(C))
				{
					S = new CapsuleShape(FMath::Max(Cap->GetScaledCapsuleHalfHeight() - Cap->GetScaledCapsuleRadius(), 1.f) * M, Cap->GetScaledCapsuleRadius() * M);
					Turn = YToZ;
				}
				else S = ShapeOf(C->GetBodySetup(), C->GetComponentScale(), true);
				if (!S) continue;
				if (!Turn.Equals(FQuat::Identity)) S = Made(RotatedTranslatedShapeSettings(Vec3::sZero(), J(Turn), S));
				const FTransform T = C->GetComponentTransform();
				BodyCreationSettings Bs(S, J(T.GetLocation()), J(T.GetRotation()), EMotionType::Kinematic, Layer::Mirror);
				const BodyID Id = Bi.CreateAndAddBody(Bs, EActivation::Activate);
				if (Id.IsInvalid()) continue;
				Mirrors.Add(C, { Id, C, Pass });
				Sources.Add(Id.GetIndexAndSequenceNumber(), { C, INDEX_NONE });
			}
		}
		// Forget what's been out of reach for a few passes.
		for (auto It = Statics.CreateIterator(); It; ++It)
			if (Pass - It->Value.Seen > 3 || !It->Value.From.Comp.IsValid()) { Forget(It->Value.Id); It.RemoveCurrent(); }
		for (auto It = Mirrors.CreateIterator(); It; ++It)
			if (Pass - It->Value.Seen > 1 || !It->Value.Comp.IsValid() || !It->Value.Comp->IsCollisionEnabled()) { Forget(It->Value.Id); It.RemoveCurrent(); }
	}

	void Forget(const BodyID& Id)
	{
		Sources.Remove(Id.GetIndexAndSequenceNumber());
		Bodies().RemoveBody(Id);
		Bodies().DestroyBody(Id);
	}

	void FollowMirrors()
	{
		BodyInterface& Bi = Bodies();
		for (auto It = Mirrors.CreateIterator(); It; ++It)
		{
			const UPrimitiveComponent* C = It->Value.Comp.Get();
			// Gone, or its collision off (Locke climbing into his car): drop it now, not at the next pass, or it
			// follows him in and shoves the car.
			if (!C || !C->IsCollisionEnabled()) { Forget(It->Value.Id); It.RemoveCurrent(); continue; }
			Bi.MoveKinematic(It->Value.Id, J(C->GetComponentLocation()), J(C->GetComponentQuat()), Step);
		}
	}

	// ---------------------------------------------------------------- the car

	void AddCar(AActor* Car)
	{
		if (!CarId.IsInvalid()) return;
		CarActor = Car;
		const FTransform T = Car->GetActorTransform();
		Stream({ T.GetLocation() });

		// A 4.7 x 1.9 m body from 40 cm to 1.4 m up, heavy low down.
		RefConst<Shape> Box = Made(RotatedTranslatedShapeSettings(Vec3(0.f, 0.f, 0.9f), Quat::sIdentity(), new BoxShape(Vec3(2.36f, 0.96f, 0.5f), 0.05f)));
		RefConst<Shape> Low = Made(OffsetCenterOfMassShapeSettings(Vec3(0.f, 0.f, -0.35f), Box));
		BodyCreationSettings Bs(Low, J(T.GetLocation()), J(T.GetRotation()), EMotionType::Dynamic, Layer::Moving);
		Bs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
		Bs.mMassPropertiesOverride.mMass = 1500.f;
		Bs.mMotionQuality = EMotionQuality::LinearCast; // no tunnelling through a lamp post at speed
		Bs.mFriction = 0.5f; // the body scraping a wall, not the tyres
		BodyInterface& Bi = Bodies();
		Body* B = Bi.CreateBody(Bs);
		if (!B) return;
		CarId = B->GetID();
		Bi.AddBody(CarId, EActivation::Activate);
		Contacts.Car = CarId;

		VehicleConstraintSettings V;
		V.mUp = Vec3::sAxisZ();
		V.mForward = Vec3::sAxisX();
		V.mMaxPitchRollAngle = DegreesToRadians(60.f);
		for (int32 i = 0; i < 4; ++i)
		{
			WheelSettingsWV* W = new WheelSettingsWV;
			W->mPosition = J(DLVintage::WheelAt[i]) + Vec3(0.f, 0.f, 0.30f); // the springs hang the hub 30 cm below this
			W->mSuspensionDirection = -Vec3::sAxisZ();
			W->mSteeringAxis = Vec3::sAxisZ();
			W->mWheelUp = Vec3::sAxisZ();
			W->mWheelForward = Vec3::sAxisX();
			W->mSuspensionMinLength = 0.10f;
			W->mSuspensionMaxLength = 0.40f;
			W->mSuspensionSpring.mFrequency = 1.4f; // soft 1930s leaf springs
			W->mSuspensionSpring.mDamping = 0.55f;
			W->mRadius = ADLCar::WheelRadius * M;
			W->mWidth = 0.22f;
			W->mMaxSteerAngle = i < 2 ? DegreesToRadians(ADLCar::MaxSteer) : 0.f;
			W->mMaxHandBrakeTorque = i < 2 ? 0.f : 3000.f;
			W->mMaxBrakeTorque = 1250.f; // drums: about 0.75 g
			W->mInertia = 2.5f; // 25 kg of 18-inch wheel
			// Jolt's tyre has no grip at zero slip, so a driven wheel flips between spinning and gripping each step
			// and the car crawls. Give it grip from the start.
			W->mLongitudinalFriction.Clear();
			W->mLongitudinalFriction.AddPoint(0.f, 1.f);
			W->mLongitudinalFriction.AddPoint(0.1f, 1.2f);
			W->mLongitudinalFriction.AddPoint(0.4f, 1.f);
			V.mWheels.push_back(W);
			WheelRest[i] = W->mPosition.GetZ();
		}
		WheeledVehicleControllerSettings* C = new WheeledVehicleControllerSettings;
		C->mEngine.mMaxTorque = 320.f; // a 1930s straight six, flattered for the chase
		C->mEngine.mMinRPM = 650.f;
		C->mEngine.mMaxRPM = 3600.f;
		C->mTransmission.mGearRatios = { 1.6f, 1.25f, 1.0f }; // close ratios: first gear stays inside what the tyres can take
		C->mTransmission.mReverseGearRatios = { -3.0f };
		C->mTransmission.mShiftUpRPM = 3300.f;
		C->mTransmission.mShiftDownRPM = 1300.f;
		C->mTransmission.mSwitchTime = 0.15f; // Jolt's half-second shifts cost most of a standing start
		C->mTransmission.mClutchReleaseTime = 0.15f;
		C->mTransmission.mSwitchLatency = 0.3f;
		VehicleDifferentialSettings Rear;
		Rear.mLeftWheel = 2;
		Rear.mRightWheel = 3;
		Rear.mDifferentialRatio = 7.0f; // tops out near 86 km/h
		C->mDifferentials.push_back(Rear);
		V.mController = C;

		Vehicle = new VehicleConstraint(*B, V);
		Vehicle->SetVehicleCollisionTester(new VehicleCollisionTesterCastCylinder(Layer::Moving));
		Sys->AddConstraint(Vehicle);
		Sys->AddStepListener(Vehicle);
		Controller = static_cast<WheeledVehicleController*>(Vehicle->GetController());
		CarPlaced = T;
	}

	void SyncCar()
	{
		AActor* Car = CarActor.Get();
		if (!Car || CarId.IsInvalid()) return;
		BodyInterface& Bi = Bodies();
		// Moved by the game (a save loaded, a cab ride): take the body there too.
		if (!Car->GetActorLocation().Equals(CarPlaced.GetLocation(), 1.f) || !Car->GetActorQuat().Equals(CarPlaced.GetRotation(), 1e-3f))
		{
			Bi.SetPositionAndRotation(CarId, J(Car->GetActorLocation()), J(Car->GetActorQuat()), EActivation::Activate);
			Bi.SetLinearAndAngularVelocity(CarId, Vec3::sZero(), Vec3::sZero());
		}
		RVec3 P;
		Quat R;
		Bi.GetPositionAndRotation(CarId, P, R);
		// Fell out of the world (the street not streamed in yet): back to where it was, upright.
		if (U(Vec3(P)).Z < CarPlaced.GetLocation().Z - 1500.f)
		{
			const FQuat Up(FVector::UpVector, FMath::DegreesToRadians(CarPlaced.Rotator().Yaw));
			Bi.SetPositionAndRotation(CarId, J(CarPlaced.GetLocation() + FVector(0.f, 0.f, 50.f)), J(Up), EActivation::Activate);
			Bi.SetLinearAndAngularVelocity(CarId, Vec3::sZero(), Vec3::sZero());
			return;
		}
		CarPlaced = FTransform(U(R), U(Vec3(P)));
		Car->SetActorLocationAndRotation(CarPlaced.GetLocation(), CarPlaced.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		CarPlaced = Car->GetActorTransform();
	}

	// ---------------------------------------------------------------- props

	AActor* Holder()
	{
		if (!PropHolder.IsValid())
		{
			FActorSpawnParameters P;
			P.Name = TEXT("DLJoltProps");
			P.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
			AActor* A = World->SpawnActor<AActor>(P);
			A->SetRootComponent(NewObject<USceneComponent>(A, TEXT("Root")));
			A->GetRootComponent()->RegisterComponent();
			PropHolder = A;
		}
		return PropHolder.Get();
	}

	// Swap the bin or barrels at (C, Item) for a Jolt body and a movable copy of it. Null if it isn't one.
	FLoose* Loosen(UPrimitiveComponent* C, int32 Item)
	{
		UStaticMeshComponent* Smc = Cast<UStaticMeshComponent>(C);
		const float Mass = Smc ? LooseMass(Smc->GetStaticMesh()) : 0.f;
		if (Mass <= 0.f) return nullptr;
		UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(C);
		if (Ism && Item == INDEX_NONE) return nullptr;
		const FKey Key(C, Ism ? Item : INDEX_NONE);
		for (FLoose& L : Loose) if ((Ism ? L.Ism.Get() == Ism && L.Item == Item : L.Shown.Get() == Smc)) return &L;
		FTransform T;
		if (!InstanceTransform(C, Ism ? Item : INDEX_NONE, T)) return nullptr;
		const RefConst<Shape> S = ShapeOf(Smc->GetStaticMesh()->GetBodySetup(), T.GetScale3D(), true);
		if (!S) return nullptr;

		if (FStatic* Was = Statics.Find(Key)) { Forget(Was->Id); Statics.Remove(Key); }
		UStaticMeshComponent* Shown = Smc;
		if (Ism)
		{
			Shown = NewObject<UStaticMeshComponent>(Holder());
			Shown->SetStaticMesh(Ism->GetStaticMesh());
			for (int32 i = 0; i < Ism->GetNumMaterials(); ++i) Shown->SetMaterial(i, Ism->GetMaterial(i));
			Shown->SetMobility(EComponentMobility::Movable);
			Shown->SetupAttachment(Holder()->GetRootComponent());
			Shown->RegisterComponent();
			Shown->SetWorldTransform(T);
			FTransform Gone = T;
			Gone.SetScale3D(FVector(0.001f));
			Ism->UpdateInstanceTransform(Item, Gone, true, true, true);
		}
		else Shown->SetMobility(EComponentMobility::Movable);
		// Bullets and the camera still see it; people walk into it and Jolt pushes it out of their way.
		Shown->SetCollisionProfileName(TEXT("BlockAll"));
		Shown->SetCollisionObjectType(ECC_PhysicsBody);
		Shown->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Shown->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Shown->SetCanEverAffectNavigation(false); // people ignore it, so cops path straight through: no navmesh rebuilds as it rolls

		BodyCreationSettings Bs(S, J(T.GetLocation()), J(T.GetRotation()), EMotionType::Dynamic, Layer::Moving);
		Bs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
		Bs.mMassPropertiesOverride.mMass = Mass;
		Bs.mFriction = 0.6f;
		Bs.mRestitution = 0.15f;
		const BodyID Id = Bodies().CreateAndAddBody(Bs, EActivation::Activate);
		if (Id.IsInvalid()) return nullptr;
		LooseKeys.Add(Key);
		FLoose& L = Loose.AddDefaulted_GetRef();
		L.Id = Id;
		L.Shown = Shown;
		L.Ism = Ism;
		L.Item = Item;
		L.Scale = T.GetScale3D();
		return &L;
	}

	// Put a settled prop back as what it was, where it now lies.
	void Settle(int32 Index)
	{
		FLoose& L = Loose[Index];
		if (UInstancedStaticMeshComponent* Ism = L.Ism.Get(); Ism && L.Shown.IsValid())
		{
			FTransform T = L.Shown->GetComponentTransform();
			T.SetScale3D(L.Scale);
			Ism->UpdateInstanceTransform(L.Item, T, true, true, true);
			L.Shown->DestroyComponent();
			LooseKeys.Remove(FKey(Ism, L.Item));
		}
		else
		{
			if (L.Shown.IsValid()) LooseKeys.Remove(FKey(L.Shown.Get(), INDEX_NONE));
			// ponytail: an actor's own bin stays movable where it fell (no Jolt body) until the level reloads
		}
		Bodies().RemoveBody(L.Id);
		Bodies().DestroyBody(L.Id);
		Loose.RemoveAtSwap(Index);
	}

	void LoosenNear(const TArray<FVector>& Around, float Dt)
	{
		// Bins and barrels within 25 m of Locke or the car come loose; quiet ones out past 60 m go back.
		TArray<FVector> Near;
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(World, 0)) Near.Add(P->GetActorLocation());
		if (CarActor.IsValid()) Near.Add(CarActor->GetActorLocation());
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DLJoltProps), false);
		for (const FVector& At : Near)
		{
			TArray<FOverlapResult> Hits;
			World->OverlapMultiByObjectType(Hits, At, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(2500.f), Q);
			for (const FOverlapResult& H : Hits)
				if (H.GetComponent() && Loose.Num() < 48)
					Loosen(H.GetComponent(), H.GetComponent()->IsA<UInstancedStaticMeshComponent>() ? H.ItemIndex : INDEX_NONE);
		}
		for (int32 i = Loose.Num() - 1; i >= 0; --i)
		{
			FLoose& L = Loose[i];
			if (!L.Shown.IsValid()) { Settle(i); continue; }
			L.Quiet = Bodies().IsActive(L.Id) ? 0.f : L.Quiet + Dt;
			float Closest = TNumericLimits<float>::Max();
			for (const FVector& At : Near) Closest = FMath::Min(Closest, float(FVector::Dist(At, L.Shown->GetComponentLocation())));
			if (L.Quiet > 3.f && Closest > 6000.f) Settle(i);
		}
	}

	void SyncProps()
	{
		BodyInterface& Bi = Bodies();
		for (FLoose& L : Loose)
		{
			UStaticMeshComponent* C = L.Shown.Get();
			if (!C || !Bi.IsActive(L.Id)) continue;
			RVec3 P;
			Quat R;
			Bi.GetPositionAndRotation(L.Id, P, R);
			C->SetWorldLocationAndRotation(U(Vec3(P)), U(R), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	// ---------------------------------------------------------------- falling bodies

	void Ragdoll(USkeletalMeshComponent* Mesh, const FVector& Push)
	{
		const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		if (!Asset || Mesh->GetComponentSpaceTransforms().IsEmpty()) return;
		const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
		const TArray<FTransform>& CS = Mesh->GetComponentSpaceTransforms();
		const FTransform ToWorld = Mesh->GetComponentTransform();
		auto WorldOf = [&](const TCHAR* Bone, FVector& Out)
		{
			const int32 i = Bone ? Ref.FindBoneIndex(Bone) : INDEX_NONE;
			if (!CS.IsValidIndex(i)) return false;
			Out = ToWorld.TransformPosition(CS[i].GetLocation());
			return true;
		};
		FRagdoll R;
		R.Mesh = Mesh;
		const int32 Num = Ref.GetNum();
		R.Local.SetNum(Num);
		R.Parent.SetNum(Num);
		R.PartOfBone.Init(INDEX_NONE, Num);
		for (int32 i = 0; i < Num; ++i)
		{
			R.Parent[i] = Ref.GetParentIndex(i);
			R.Local[i] = R.Parent[i] == INDEX_NONE ? CS[i] : CS[i].GetRelativeTransform(CS[R.Parent[i]]);
		}
		const uint32 Group = NextGroup++;
		BodyInterface& Bi = Bodies();
		FVector Ends[NumParts][2];
		for (int32 p = 0; p < NumParts; ++p)
		{
			const FPartDef& D = GParts[p];
			R.BoneOf[p] = Ref.FindBoneIndex(D.Bone);
			FVector A, B, Neck;
			if (!WorldOf(D.Bone, A)) { for (int32 k = 0; k < p; ++k) { Bi.RemoveBody(R.Parts[k]); Bi.DestroyBody(R.Parts[k]); } return; }
			if (!D.To) B = A + (WorldOf(TEXT("neck_01"), Neck) ? (A - Neck).GetSafeNormal() : FVector::UpVector) * 20.f;
			else if (!WorldOf(D.To, B)) B = A + FVector::UpVector * 20.f;
			Ends[p][0] = A; Ends[p][1] = B;
			const FVector Dir = (B - A).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const float Len = FMath::Max(float(FVector::Dist(A, B)) * M, 0.05f);
			const FQuat Rot = FQuat::FindBetweenNormals(FVector::YAxisVector, Dir);
			const FVector Mid = (A + B) * 0.5f;
			BodyCreationSettings Bs(new CapsuleShape(FMath::Max(Len * 0.5f - D.Radius, 0.01f), D.Radius), J(Mid), J(Rot), EMotionType::Dynamic, Layer::Moving);
			Bs.mCollisionGroup = CollisionGroup(RagdollFilter, Group, p);
			Bs.mFriction = 0.8f;
			Bs.mLinearDamping = 0.1f;
			Bs.mAngularDamping = 0.6f;
			R.Parts[p] = Bi.CreateAndAddBody(Bs, EActivation::Activate);
			Bi.SetLinearVelocity(R.Parts[p], J(Push) * (p == 0 || p == 1 ? 1.f : 0.7f));
			const FTransform BoneWorld = CS[R.BoneOf[p]] * ToWorld;
			R.PartToBone[p] = FTransform(BoneWorld.GetRotation(), BoneWorld.GetLocation()).GetRelativeTransform(FTransform(Rot, Mid));
			R.PartOfBone[R.BoneOf[p]] = p;
		}
		for (int32 p = 0; p < NumParts; ++p)
		{
			const int32 Up = GParts[p].Parent;
			if (Up == INDEX_NONE) continue;
			const FVector Twist = (Ends[p][1] - Ends[p][0]).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			FVector Plane = FVector::CrossProduct(Twist, FVector::UpVector);
			if (Plane.IsNearlyZero()) Plane = FVector::CrossProduct(Twist, FVector::ForwardVector);
			Plane.Normalize();
			SwingTwistConstraintSettings S;
			S.mSpace = EConstraintSpace::WorldSpace;
			S.mPosition1 = S.mPosition2 = J(Ends[p][0]);
			S.mTwistAxis1 = S.mTwistAxis2 = JDir(Twist);
			S.mPlaneAxis1 = S.mPlaneAxis2 = JDir(Plane);
			const bool bHinge = p == 4 || p == 6 || p == 8 || p == 10; // elbows and knees mostly bend one way
			S.mNormalHalfConeAngle = DegreesToRadians(bHinge ? 10.f : 45.f);
			S.mPlaneHalfConeAngle = DegreesToRadians(bHinge ? 70.f : 45.f);
			S.mTwistMinAngle = DegreesToRadians(-20.f);
			S.mTwistMaxAngle = DegreesToRadians(20.f);
			Constraint* C = Bi.CreateConstraint(&S, R.Parts[Up], R.Parts[p]);
			if (!C) continue;
			Sys->AddConstraint(C);
			R.Joints.Add(C);
		}
		Mesh->SetBoundsScale(4.f); // the body can end up a little way from the capsule it belonged to
		Ragdolls.Add(MoveTemp(R));
	}

	void DropRagdoll(FRagdoll& R)
	{
		for (Ref<Constraint>& C : R.Joints) Sys->RemoveConstraint(C);
		R.Joints.Reset();
		for (BodyID& Id : R.Parts) if (!Id.IsInvalid()) { Bodies().RemoveBody(Id); Bodies().DestroyBody(Id); Id = BodyID(); }
		if (USkeletalMeshComponent* Mesh = R.Mesh.Get())
			if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(Mesh->GetAnimInstance())) Anim->RagdollPose.Reset();
	}

	void SyncRagdolls()
	{
		BodyInterface& Bi = Bodies();
		for (int32 r = Ragdolls.Num() - 1; r >= 0; --r)
		{
			FRagdoll& R = Ragdolls[r];
			USkeletalMeshComponent* Mesh = R.Mesh.Get();
			UDLAnimInstance* Anim = Mesh ? Cast<UDLAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
			if (!Anim) { DropRagdoll(R); Ragdolls.RemoveAtSwap(r); continue; }
			if (!Anim->RagdollPose.IsEmpty() && !Bi.IsActive(R.Parts[0]) && !Bi.IsActive(R.Parts[1])) continue; // lying still
			const FTransform ToComp = Mesh->GetComponentTransform().Inverse();
			TArray<FTransform>& CS = Anim->RagdollPose;
			CS.SetNum(R.Local.Num());
			for (int32 i = 0; i < R.Local.Num(); ++i) // parents come before children
			{
				const int32 p = R.PartOfBone[i];
				if (p != INDEX_NONE)
				{
					RVec3 P;
					Quat Q;
					Bi.GetPositionAndRotation(R.Parts[p], P, Q);
					const FTransform Placed = R.PartToBone[p] * FTransform(U(Q), U(Vec3(P)));
					CS[i] = Placed * ToComp;
					CS[i].SetScale3D(R.Local[i].GetScale3D());
				}
				else CS[i] = R.Parent[i] == INDEX_NONE ? R.Local[i] : R.Local[i] * CS[R.Parent[i]];
			}
		}
	}

	// ---------------------------------------------------------------- stepping

	void StepOnce()
	{
		FollowMirrors();
		Sys->Update(Step, 1, Temp.Get(), Jobs.Get());
		Clock += Step;
	}

	void Tick(float Dt)
	{
		if (Dt <= 0.f) return;
		NextStream -= Dt;
		if (NextStream <= 0.f)
		{
			NextStream = 0.5f;
			const TArray<FVector> Around = Focus();
			Stream(Around);
			LoosenNear(Around, 0.5f);
		}
		Since = FMath::Min(Since + Dt, Step * 4.f); // a long hitch costs at most four steps
		while (Since >= Step) { StepOnce(); Since -= Step; }
		SyncCar();
		SyncProps();
		SyncRagdolls();
	}
};

UDLJolt::UDLJolt() = default;
UDLJolt::~UDLJolt() = default;

UDLJolt* UDLJolt::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDLJolt>() : nullptr;
}

void UDLJolt::Deinitialize()
{
	W.Reset();
	Super::Deinitialize();
}

void UDLJolt::Tick(float DeltaSeconds)
{
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	W->Tick(DeltaSeconds);
}

void UDLJolt::AddCar(AActor* Car)
{
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	if (Car) W->AddCar(Car);
}

void UDLJolt::DriveCar(float Throttle, float Steer, float Brake, float HandBrake)
{
	if (!W || !W->Controller) return;
	// Traction control: ease off while the rear tyres spin more than 1 m/s faster than the road. Jolt's own slip
	// ratio is useless near standstill, so this compares speeds.
	const float Ground = FMath::Abs(W->Bodies().GetLinearVelocity(W->CarId).Dot(W->Bodies().GetRotation(W->CarId) * JPH::Vec3::sAxisX()));
	float Spin = 0.f;
	for (int32 i = 2; i < 4; ++i)
	{
		const JPH::Wheel* R = W->Vehicle->GetWheel(i);
		if (R->HasContact()) Spin = FMath::Max(Spin, FMath::Abs(R->GetAngularVelocity()) * R->GetSettings()->mRadius - Ground);
	}
	Throttle *= FMath::Clamp(1.f - (Spin - 1.f) * 0.5f, 0.35f, 1.f);
	// Jolt's right is forward x up, which is Unreal's left.
	W->Controller->SetDriverInput(FMath::Clamp(Throttle, -1.f, 1.f), -FMath::Clamp(Steer, -1.f, 1.f), FMath::Clamp(Brake, 0.f, 1.f), FMath::Clamp(HandBrake, 0.f, 1.f));
	if (Throttle != 0.f || Steer != 0.f || Brake > 0.f) W->Bodies().ActivateBody(W->CarId);
}

bool UDLJolt::CarState(FDLJoltCarState& Out) const
{
	if (!W || W->CarId.IsInvalid() || !W->Vehicle) return false;
	BodyInterface& Bi = W->Bodies();
	RVec3 P;
	Quat R;
	Bi.GetPositionAndRotation(W->CarId, P, R);
	Out.Body = FTransform(U(R), U(Vec3(P)));
	Out.Forward = Bi.GetLinearVelocity(W->CarId).Dot(R.RotateAxisX()) / M;
	Out.Rpm = W->Controller->GetEngine().GetCurrentRPM();
	for (uint i = 0; i < 4; ++i)
	{
		const Wheel* Wh = W->Vehicle->GetWheel(i);
		Out.WheelSpin[i] = FMath::RadiansToDegrees(Wh->GetRotationAngle());
		Out.WheelSteer[i] = -FMath::RadiansToDegrees(Wh->GetSteerAngle());
		Out.WheelDrop[i] = (W->WheelRest[i] - Wh->GetSuspensionLength()) / M - DLVintage::WheelAt[i].Z;
	}
	return true;
}

void UDLJolt::TeleportCar(const FTransform& To)
{
	if (!W || W->CarId.IsInvalid()) return;
	W->Bodies().SetPositionAndRotation(W->CarId, J(To.GetLocation()), J(To.GetRotation()), EActivation::Activate);
	W->Bodies().SetLinearAndAngularVelocity(W->CarId, Vec3::sZero(), Vec3::sZero());
	W->CarPlaced = To;
}

TArray<FDLJoltCrash> UDLJolt::TakeCrashes()
{
	TArray<FDLJoltCrash> Out;
	if (!W) return Out;
	TArray<FRawCrash> Raw;
	{
		FScopeLock Locked(&W->Contacts.Lock);
		Raw = MoveTemp(W->Contacts.Crashes);
	}
	for (const FRawCrash& C : Raw)
	{
		const FDLJoltWorld::FSource* From = W->Sources.Find(C.Other.GetIndexAndSequenceNumber());
		FDLJoltCrash& O = Out.AddDefaulted_GetRef();
		if (From) { O.Other = From->Comp; O.Item = From->Item; }
		else for (const FDLJoltWorld::FLoose& L : W->Loose) if (L.Id == C.Other) O.Other = L.Shown.Get();
		O.Point = U(C.Point);
		O.Normal = FVector(C.Normal.GetX(), C.Normal.GetY(), C.Normal.GetZ());
		O.Impact = C.Impact / M;
	}
	return Out;
}

bool UDLJolt::Shove(UPrimitiveComponent* Prop, int32 Item, const FVector& Point, const FVector& Impulse)
{
	if (!Prop) return false;
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	FDLJoltWorld::FLoose* L = nullptr;
	for (FDLJoltWorld::FLoose& Have : W->Loose) if (Have.Shown.Get() == Prop) L = &Have;
	if (!L) L = W->Loosen(Prop, Item);
	if (!L) return false;
	W->Bodies().AddImpulse(L->Id, JDir(Impulse) * M, J(Point));
	return true;
}

void UDLJolt::Restream(const UPrimitiveComponent* Static, int32 Item)
{
	if (!W || !Static) return;
	const FDLJoltWorld::FKey Key(Static, Static->IsA<UInstancedStaticMeshComponent>() ? Item : INDEX_NONE);
	if (FDLJoltWorld::FStatic* Was = W->Statics.Find(Key)) { W->Forget(Was->Id); W->Statics.Remove(Key); }
	W->NextStream = 0.f;
}

int32 UDLJolt::LooseProps() const { return W ? W->Loose.Num() : 0; }

void UDLJolt::Ragdoll(USkeletalMeshComponent* Mesh, const FVector& Push)
{
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	if (!Mesh) return;
	W->Stream({ Mesh->GetComponentLocation() });
	W->Ragdoll(Mesh, Push);
}

void UDLJolt::StepForTest(float Seconds)
{
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	W->Stream(W->Focus());
	for (float T = 0.f; T < Seconds; T += Step) W->StepOnce();
	W->SyncCar();
	W->SyncProps();
	W->SyncRagdolls();
}

FVector UDLJolt::DropBoxForTest(const FVector& At, float Seconds)
{
	if (!W) W = MakePimpl<FDLJoltWorld>(GetWorld());
	W->Stream({ At });
	const BodyID Id = W->Bodies().CreateAndAddBody(BodyCreationSettings(new BoxShape(Vec3::sReplicate(0.25f)), J(At), Quat::sIdentity(), EMotionType::Dynamic, Layer::Moving), EActivation::Activate);
	for (float T = 0.f; T < Seconds; T += Step) W->StepOnce();
	const FVector Out = U(Vec3(W->Bodies().GetPosition(Id)));
	W->Bodies().RemoveBody(Id);
	W->Bodies().DestroyBody(Id);
	return Out;
}
