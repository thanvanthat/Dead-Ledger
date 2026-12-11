#include "DLAnimInstance.h"
#include "DLFace.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/BlendSpace1D.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	const TCHAR* GDirs[] = { TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };

	UAnimSequence* Clip(const FString& Path)
	{
		const FString Name = FPaths::GetBaseFilename(Path);
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/%s.%s"), *Path, *Name));
	}

	void Fill(FDLGaitSet& Set, const TCHAR* Kind, const TCHAR* Idle, const TCHAR* Fall)
	{
		Set.Idle = Clip(Idle);
		Set.Fall = Clip(Fall);
		for (const TCHAR* Dir : GDirs)
		{
			Set.Walk.Add(Clip(FString::Printf(TEXT("%s/Walk/MF_%s_Walk_%s"), Kind, Kind, Dir)));
			Set.Jog.Add(Clip(FString::Printf(TEXT("%s/Jog/MF_%s_Jog_%s"), Kind, Kind, Dir)));
		}
	}

	// The Game Animation Sample's neutral loops, retargeted onto our mannequin (Tools/retarget_gas.py).
	void FillNeutral(FDLGaitSet& Set, const TCHAR* Fall)
	{
		const TCHAR* Dirs[] = { TEXT("F"), TEXT("FR"), TEXT("RR"), TEXT("BR"), TEXT("B"), TEXT("BL"), TEXT("LL"), TEXT("FL") }; // GDirs order
		Set.Idle = Clip(TEXT("Neutral/Stand_Idle_Loop"));
		Set.Fall = Clip(Fall);
		for (const TCHAR* Dir : Dirs)
		{
			Set.Walk.Add(Clip(FString::Printf(TEXT("Neutral/Walk_Loop_%s"), Dir)));
			Set.Jog.Add(Clip(FString::Printf(TEXT("Neutral/Run_Loop_%s"), Dir)));
		}
	}

	UAnimSequence* Ual(const TCHAR* Name)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/UAL/Anims/UAL_%s.UAL_%s"), Name, Name));
	}

	float Length(const UAnimSequence* Seq) { return Seq ? FMath::Max(Seq->GetPlayLength(), 0.1f) : 1.f; }
}

UDLAnimInstance::UDLAnimInstance()
{
	// Loaded once (with the class default object, like ConstructorHelpers); every instance gets
	// the same references. The default object's references make the clips cook with the game.
	static const struct FClips
	{
		FDLGaitSet Unarmed, Pistol;
		UBlendSpace* AimOffset;
		UAnimSequence* Sprint;
		FDLActionClips Actions;
		FClips()
		{
			FillNeutral(Unarmed, TEXT("Unarmed/Jump/MM_Fall_Loop"));
			Fill(Pistol, TEXT("Pistol"), TEXT("Pistol/MF_Pistol_Idle_ADS"), TEXT("Pistol/Jump/MM_Pistol_Jump_Fall_Loop"));
			AimOffset = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Pistol/Aim/AO_Pistol.AO_Pistol"));
			Sprint = Clip(TEXT("Neutral/Sprint_Loop_F"));
			Actions.PickUp = Ual(TEXT("PickUp_Table"));
			Actions.Interact = Ual(TEXT("Interact"));
			Actions.Recoil = Clip(TEXT("Pistol/MM_Pistol_Fire"));
			Actions.HitChest = Ual(TEXT("Hit_Chest"));
			Actions.HitHead = Ual(TEXT("Hit_Head"));
			Actions.Talk = Ual(TEXT("Idle_Talking_Loop"));
			Actions.Refuse = Ual(TEXT("Idle_No_Loop"));
			Actions.Reload = Ual(TEXT("Pistol_Reload"));
			Actions.Consume = Ual(TEXT("Consume"));
			Actions.Drive = Ual(TEXT("Driving_Loop"));
			Actions.Wait = Ual(TEXT("Idle_FoldArms_Loop"));
			Actions.Cower = Ual(TEXT("Crouch_Idle_Loop"));
		}
	} Clips;
	Unarmed = Clips.Unarmed;
	Pistol = Clips.Pistol;
	AimOffset = Clips.AimOffset;
	Sprint = Clips.Sprint;
	Actions = Clips.Actions;
}

void UDLAnimInstance::Play(UAnimSequence* Clip, bool bUpperBody, float Duration)
{
	if (!Clip) return;
	Action = Clip;
	ActionDuration = Duration > 0.f ? Duration : Clip->GetPlayLength();
	bActionUpper = bUpperBody;
	++ActionSerial;
}

void FDLAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const UDLAnimInstance* Anim = CastChecked<UDLAnimInstance>(InAnimInstance);
	Sets[0] = &Anim->Unarmed;
	Sets[1] = &Anim->Pistol;
	AimOffset = Anim->AimOffset;
	Sprint = Anim->Sprint;
	if (ActionSerial != Anim->ActionSerial)
	{
		ActionSerial = Anim->ActionSerial;
		ActionTime = 0.f;
		Action = Anim->Action;
		ActionDuration = Anim->ActionDuration;
		bActionUpper = Anim->bActionUpper;
	}
	Ragdoll = Anim->RagdollPose;
	WalkRef = Anim->WalkRefSpeed;
	JogRef = FMath::Max(Anim->JogRefSpeed, WalkRef + 1.f);
	bAiming = Anim->bAiming;
	AimPitch = Anim->AimPitch;

	Speed = 0.f;
	bFalling = false;
	if (const APawn* Pawn = Anim->TryGetPawnOwner())
	{
		const FVector Velocity = Pawn->GetVelocity();
		Speed = Velocity.Size2D();
		const FVector Local = Pawn->GetActorRotation().UnrotateVector(Velocity);
		Direction = Speed > 5.f ? FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)) : Direction;
		if (const ACharacter* Char = Cast<ACharacter>(Pawn))
		{
			bFalling = Char->GetCharacterMovement()->IsFalling();
		}
	}
	TraceFeet(Anim, DeltaSeconds);
}

// Game thread. The feet of last frame's pose say where to look; the ground there, against the floor the capsule
// stands on (the mesh's origin), says how far each foot has to reach.
void FDLAnimProxy::TraceFeet(const UAnimInstance* Anim, float DeltaSeconds)
{
	static const FName Feet[2] = { TEXT("foot_l"), TEXT("foot_r") };
	const USkeletalMeshComponent* Mesh = Anim->GetSkelMeshComponent();
	const ACharacter* Char = Cast<ACharacter>(Anim->TryGetPawnOwner());
	const bool bOn = Mesh && Char && Char->GetMesh() == Mesh && Ragdoll.IsEmpty() && !bFalling
		&& Char->GetCharacterMovement()->IsMovingOnGround() && Mesh->WasRecentlyRendered(0.25f);
	const FTransform ToWorld = bOn ? Mesh->GetComponentTransform() : FTransform::Identity;
	const float Floor = ToWorld.GetLocation().Z;
	float Want[2] = {};
	FVector WantNormal[2] = { FVector::UpVector, FVector::UpVector };
	for (int32 i = 0; bOn && i < 2; ++i)
	{
		const FVector Foot = Mesh->GetSocketLocation(Feet[i]);
		FHitResult Hit;
		const FCollisionQueryParams Q(SCENE_QUERY_STAT(DLFootIK), false, Char);
		// Static ground only: kerbs, steps, piers. Not people, cars or loose props.
		if (Char->GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Foot.X, Foot.Y, Floor + 50.f), FVector(Foot.X, Foot.Y, Floor - 55.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q)
			&& Hit.ImpactNormal.Z > 0.7f) // a wall face is not a floor
		{
			Want[i] = FMath::Clamp(Hit.ImpactPoint.Z - Floor, -45.f, 45.f);
			WantNormal[i] = ToWorld.InverseTransformVectorNoScale(Hit.ImpactNormal);
		}
	}
	const float WantDrop = FMath::Min3(Want[0], Want[1], 0.f);
	for (int32 i = 0; i < 2; ++i)
	{
		FootLift[i] = FMath::FInterpTo(FootLift[i], Want[i], DeltaSeconds, 18.f);
		FootNormal[i] = FMath::VInterpTo(FootNormal[i], WantNormal[i], DeltaSeconds, 12.f).GetSafeNormal();
	}
	PelvisDrop = FMath::FInterpTo(PelvisDrop, WantDrop, DeltaSeconds, 12.f);
}

void FDLAnimProxy::PlantFeet(FPoseContext& Output) const
{
	static const FName Legs[2][3] = { { TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l") }, { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") } };
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Find = [&Bones](FName Name)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};
	const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
	if (!Pelvis.IsValid()) return;

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	TArray<FBoneTransform> Set;
	FTransform Hips = CS.GetComponentSpaceTransform(Pelvis);
	Hips.AddToTranslation(FVector(0.f, 0.f, PelvisDrop));
	Set.Add(FBoneTransform(Pelvis, Hips));
	CS.SafeSetCSBoneTransforms(Set);
	for (int32 i = 0; i < 2; ++i)
	{
		const FCompactPoseBoneIndex Thigh = Find(Legs[i][0]), Calf = Find(Legs[i][1]), Foot = Find(Legs[i][2]);
		if (!Thigh.IsValid() || !Calf.IsValid() || !Foot.IsValid()) continue;
		FTransform T = CS.GetComponentSpaceTransform(Thigh), C = CS.GetComponentSpaceTransform(Calf), F = CS.GetComponentSpaceTransform(Foot);
		// The knee keeps bending the way it bends now; a straight leg bends forward (+Y is the way the mesh faces).
		FVector Knee = C.GetLocation() - (T.GetLocation() + F.GetLocation()) * 0.5f;
		Knee = Knee.SizeSquared() > 1.f ? Knee.GetSafeNormal() : FVector(0.f, 1.f, 0.f);
		const FVector Target = F.GetLocation() + FVector(0.f, 0.f, FootLift[i] - PelvisDrop);
		AnimationCore::SolveTwoBoneIK(T, C, F, C.GetLocation() + Knee * 100.f, Target, false, 1.0, 1.0);
		// Lay the sole on the slope, at most 25 degrees.
		const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, FootNormal[i]);
		const float Angle = Tilt.GetAngle();
		const float Max = FMath::DegreesToRadians(25.f);
		F.SetRotation((Angle > Max ? FQuat::Slerp(FQuat::Identity, Tilt, Max / Angle) : Tilt) * F.GetRotation());
		Set.Reset();
		Set.Add(FBoneTransform(Thigh, T));
		Set.Add(FBoneTransform(Calf, C));
		Set.Add(FBoneTransform(Foot, F));
		CS.SafeSetCSBoneTransforms(Set);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
}

// Above the jog, straight ahead only: there is one sprint clip.
float FDLAnimProxy::SprintWeight() const
{
	if (!Sprint) return 0.f;
	return FMath::Clamp((Speed - 450.f) / (SprintRef - 450.f), 0.f, 1.f) * FMath::Clamp(1.f - FMath::Abs(Direction) / 45.f, 0.f, 1.f);
}

void FDLAnimProxy::Update(float DeltaSeconds)
{
	if (!Sets[0] || Sets[0]->Walk.Num() != 8) return;
	const float WR = RefWalk(), JR = RefJog();
	const float JogW = FMath::Clamp((Speed - WR) / (JR - WR), 0.f, 1.f);
	const float SprintW = SprintWeight();
	const float Rate = FMath::Clamp(Speed / FMath::Lerp(FMath::Lerp(WR, JR, JogW), SprintRef, SprintW), 0.5f, 2.f);
	auto Gait = [JogW](const FDLGaitSet* S) { return FMath::Lerp(Length(S->Walk[0]), Length(S->Jog[0]), JogW); };
	const float Cycle = FMath::Lerp(FMath::Lerp(Gait(Sets[0]), Sets[1] && Sets[1]->Walk.Num() == 8 ? Gait(Sets[1]) : Gait(Sets[0]), AimAlpha), Length(Sprint), SprintW);
	Phase = FMath::Frac(Phase + DeltaSeconds * Rate / Cycle);
	Clock += DeltaSeconds;
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, bAiming ? 1.f : 0.f, DeltaSeconds, bAiming ? 10.f : 5.f); // 0.1 s up, 0.2 s down
	ActionTime += DeltaSeconds;
	const bool bActing = Action && ActionTime < ActionDuration - 0.2f;
	ActionW = FMath::FInterpConstantTo(ActionW, bActing ? 1.f : 0.f, DeltaSeconds, bActing ? 10.f : 5.f);
}

bool FDLAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Ragdoll.IsEmpty()) // Jolt has the body: show where its parts are
	{
		Output.ResetToRefPose();
		FCSPose<FCompactPose> CS;
		CS.InitPose(Output.Pose);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const int32 MeshIndex = Bones.MakeMeshPoseIndex(Bone).GetInt();
			if (Ragdoll.IsValidIndex(MeshIndex)) CS.SetComponentSpaceTransform(Bone, Ragdoll[MeshIndex]);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
		return true;
	}
	if (!Sets[0] || Sets[0]->Walk.Num() != 8 || Sets[1]->Walk.Num() != 8)
	{
		Output.ResetToRefPose();
		return true;
	}

	// Weighted clip list for this frame: up to (idle + 2 gaits x 2 directions) per stance.
	struct FClip { const UAnimSequence* Seq; float Time; float Weight; };
	TArray<FClip, TInlineAllocator<12>> Clips;

	const float MoveW = FMath::Clamp(Speed / 60.f, 0.f, 1.f);
	const float JogW = FMath::Clamp((Speed - RefWalk()) / (RefJog() - RefWalk()), 0.f, 1.f);
	const float Sector = FMath::Fmod(Direction + 360.f, 360.f) / 45.f;
	const int32 D0 = FMath::FloorToInt32(Sector) % 8;
	const int32 D1 = (D0 + 1) % 8;
	const float DirW = Sector - FMath::FloorToFloat(Sector);

	const float StanceW[2] = { 1.f - AimAlpha, AimAlpha };
	for (int32 S = 0; S < 2; ++S)
	{
		const FDLGaitSet& Set = *Sets[S];
		const float W = StanceW[S];
		if (W <= KINDA_SMALL_NUMBER) continue;
		if (bFalling)
		{
			Clips.Add({ Set.Fall, FMath::Fmod(Clock, Length(Set.Fall)), W });
			continue;
		}
		Clips.Add({ Set.Idle, FMath::Fmod(Clock, Length(Set.Idle)), W * (1.f - MoveW) });
		const TArray<TObjectPtr<UAnimSequence>>* Gaits[2] = { &Set.Walk, &Set.Jog };
		const float SprintW = S == 0 ? SprintWeight() : 0.f; // nobody sprints with the gun up
		if (SprintW > 0.f) Clips.Add({ Sprint, Phase * Length(Sprint), W * MoveW * SprintW });
		const float GaitW[2] = { (1.f - JogW) * (1.f - SprintW), JogW * (1.f - SprintW) };
		for (int32 G = 0; G < 2; ++G)
		{
			const UAnimSequence* A = (*Gaits[G])[D0];
			const UAnimSequence* B = (*Gaits[G])[D1];
			Clips.Add({ A, Phase * Length(A), W * MoveW * GaitW[G] * (1.f - DirW) });
			Clips.Add({ B, Phase * Length(B), W * MoveW * GaitW[G] * DirW });
		}
	}

	// Accumulate: running blend keeps memory at two poses.
	float Total = 0.f;
	for (const FClip& C : Clips)
	{
		if (!C.Seq || C.Weight <= KINDA_SMALL_NUMBER) continue;
		const FAnimExtractContext Extract(double(C.Time), false, {}, true);
		if (Total == 0.f)
		{
			FAnimationPoseData Out(Output);
			C.Seq->GetAnimationPose(Out, Extract);
		}
		else
		{
			FPoseContext Next(Output);
			FAnimationPoseData NextData(Next);
			C.Seq->GetAnimationPose(NextData, Extract);
			FAnimationPoseData Out(Output);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(Out, NextData, Total / (Total + C.Weight));
		}
		Total += C.Weight;
	}
	if (Total == 0.f)
	{
		Output.ResetToRefPose();
		return true;
	}

	if (Action && ActionW > KINDA_SMALL_NUMBER) BlendAction(Output);

	// Upper-body aim: the aim offset bends the spine toward the aim pitch.
	if (AimOffset && AimAlpha > KINDA_SMALL_NUMBER)
	{
		// AO_Pistol runs -1 (straight down) to 1 (straight up).
		const float Pitch = AimPitch / 90.f;
		const FVector Input = AimOffset->IsA<UBlendSpace1D>() ? FVector(Pitch, 0, 0) : FVector(0, Pitch, 0);
		TArray<FBlendSampleData> Samples;
		int32 Triangle = INDEX_NONE;
		if (AimOffset->GetSamplesFromBlendInput(Input, Samples, Triangle, true))
		{
			FPoseContext Additive(Output, /*bInOverrideExpectsAdditivePose*/ true);
			FAnimationPoseData AdditiveData(Additive);
			AimOffset->GetAnimationPose(Samples, FAnimExtractContext(), AdditiveData);
			FAnimationPoseData Out(Output);
			FAnimationRuntime::AccumulateMeshSpaceRotationAdditiveToLocalPose(Out, AdditiveData, AimAlpha);
			Output.Pose.NormalizeRotations();
		}
	}
	if (FMath::Abs(FootLift[0]) + FMath::Abs(FootLift[1]) > 0.2f) PlantFeet(Output);
	return true;
}

void FDLAnimProxy::BlendAction(FPoseContext& Output) const
{
	if (Action->IsValidAdditive()) // recoil: added on top of whatever the body is doing
	{
		FPoseContext Add(Output, /*bInOverrideExpectsAdditivePose*/ true);
		FAnimationPoseData AddData(Add);
		Action->GetAnimationPose(AddData, FAnimExtractContext(double(FMath::Min(ActionTime, Action->GetPlayLength())), false, {}, false));
		FAnimationPoseData Out(Output);
		FAnimationRuntime::AccumulateMeshSpaceRotationAdditiveToLocalPose(Out, AddData, ActionW);
		Output.Pose.NormalizeRotations();
		return;
	}

	FPoseContext Act(Output);
	FAnimationPoseData ActData(Act);
	const float T = ActionDuration > Action->GetPlayLength() ? FMath::Fmod(ActionTime, Length(Action)) : FMath::Min(ActionTime, Action->GetPlayLength());
	Action->GetAnimationPose(ActData, FAnimExtractContext(double(T), false, {}, false));

	const float LegsW = bActionUpper || bFalling ? 0.f : ActionW * FMath::Clamp(1.f - Speed / 60.f, 0.f, 1.f);
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	TArray<bool, TInlineAllocator<128>> Upper;
	Upper.SetNumZeroed(Output.Pose.GetNumBones());
	for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex()) // parents come before children
	{
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
		Upper[Bone.GetInt()] = (Parent.IsValid() && Upper[Parent.GetInt()])
			|| Ref.GetBoneName(Bones.MakeMeshPoseIndex(Bone).GetInt()) == TEXT("spine_01");
		const float W = Upper[Bone.GetInt()] ? ActionW : LegsW;
		if (W > 0.f) Output.Pose[Bone].BlendWith(Act.Pose[Bone], W);
	}
	Output.Pose.NormalizeRotations();
}

// ---------------------------------------------------------------- copy pose (MetaHuman heads)

// What each of UDLFaceComponent's weights does on a MetaHuman's rig. Its own post-process Anim Blueprint
// (RigLogic) reads these curves and moves the facial bones. A name without L or R at the end means both.
struct FDLControl { const TCHAR* Morph; const TCHAR* Name; float Amount; };
static const FDLControl FaceControls[] =
{
	{ TEXT("Open"), TEXT("jawOpen"), 1.f }, { TEXT("Open"), TEXT("mouthLowerLipDepress*"), 0.45f }, { TEXT("Open"), TEXT("mouthUpperLipRaise*"), 0.15f },
	{ TEXT("Wide"), TEXT("mouthStretch*"), 0.5f }, { TEXT("Wide"), TEXT("mouthCornerPull*"), 0.25f },
	{ TEXT("Round"), TEXT("mouthFunnelU*"), 0.7f }, { TEXT("Round"), TEXT("mouthFunnelD*"), 0.7f }, { TEXT("Round"), TEXT("mouthLipsPurseU*"), 0.4f }, { TEXT("Round"), TEXT("mouthLipsPurseD*"), 0.4f },
	{ TEXT("Blink"), TEXT("eyeBlink*"), 1.f },
	{ TEXT("LookL"), TEXT("eyeLookLeft*"), 0.8f }, { TEXT("LookR"), TEXT("eyeLookRight*"), 0.8f }, { TEXT("LookU"), TEXT("eyeLookUp*"), 0.8f }, { TEXT("LookD"), TEXT("eyeLookDown*"), 0.8f },
	{ TEXT("Angry"), TEXT("browDown*"), 0.9f }, { TEXT("Angry"), TEXT("browLateral*"), 0.5f }, { TEXT("Angry"), TEXT("eyeSquintInner*"), 0.5f }, { TEXT("Angry"), TEXT("noseWrinkle*"), 0.25f }, { TEXT("Angry"), TEXT("mouthPressU*"), 0.3f }, { TEXT("Angry"), TEXT("mouthPressD*"), 0.3f },
	{ TEXT("Worry"), TEXT("browRaiseIn*"), 0.9f }, { TEXT("Worry"), TEXT("browLateral*"), 0.4f }, { TEXT("Worry"), TEXT("mouthCornerDepress*"), 0.4f },
	{ TEXT("Smile"), TEXT("mouthCornerPull*"), 0.7f }, { TEXT("Smile"), TEXT("eyeCheekRaise*"), 0.4f },
	{ TEXT("Pain"), TEXT("browDown*"), 0.9f }, { TEXT("Pain"), TEXT("eyeBlink*"), 0.7f }, { TEXT("Pain"), TEXT("noseWrinkle*"), 0.7f }, { TEXT("Pain"), TEXT("mouthStretch*"), 0.6f }, { TEXT("Pain"), TEXT("jawOpen"), 0.2f },
};

void FDLCopyPoseProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const USkeletalMeshComponent* Self = InAnimInstance->GetSkelMeshComponent();
	const USkeletalMeshComponent* Source = Self ? Cast<USkeletalMeshComponent>(Self->GetAttachParent()) : nullptr;
	if (!Source || !Source->GetSkeletalMeshAsset() || !Self->GetSkeletalMeshAsset())
	{
		SourcePose.Reset();
		return;
	}

	// Name map, rebuilt only when either mesh changes.
	if (MappedSource != Source || MappedMesh != Self->GetSkeletalMeshAsset())
	{
		const FReferenceSkeleton& Mine = Self->GetSkeletalMeshAsset()->GetRefSkeleton();
		SourceIndexOfMesh.SetNum(Mine.GetNum());
		for (int32 i = 0; i < Mine.GetNum(); ++i)
		{
			SourceIndexOfMesh[i] = Source->GetBoneIndex(Mine.GetBoneName(i));
		}
		MappedSource = Source;
		MappedMesh = Self->GetSkeletalMeshAsset();
	}
	SourcePose = Source->GetComponentSpaceTransforms();

	Controls.Reset();
	if (const UDLFaceComponent* Head = Cast<UDLFaceComponent>(Self))
	{
		for (const FDLControl& C : FaceControls)
		{
			const float Weight = Head->Weights().FindRef(C.Morph) * C.Amount;
			if (Weight == 0.f) continue;
			const FString Name = FString(TEXT("CTRL_expressions_")) + C.Name;
			for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
			{
				float& Value = Controls.FindOrAdd(FName(*Name.Replace(TEXT("*"), Side)));
				Value = FMath::Min(1.f, Value + (Name.EndsWith(TEXT("*")) ? Weight : Weight * 0.5f)); // a middle control comes round twice
			}
		}
	}
}

bool FDLCopyPoseProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	for (const TPair<FName, float>& C : Controls) Output.Curve.Set(C.Key, C.Value);
	if (SourcePose.IsEmpty()) return true;

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	for (FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex()) // parents come before children
	{
		const int32 MeshIndex = Bones.MakeMeshPoseIndex(Bone).GetInt();
		const int32 SourceIndex = SourceIndexOfMesh.IsValidIndex(MeshIndex) ? SourceIndexOfMesh[MeshIndex] : INDEX_NONE;
		if (SourcePose.IsValidIndex(SourceIndex))
		{
			CS.SetComponentSpaceTransform(Bone, SourcePose[SourceIndex]);
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
	return true;
}
