#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "DLAnimInstance.generated.h"

class UAnimSequence;
class UBlendSpace;

// One stance worth of clips. Directions run clockwise from forward:
// Fwd, Fwd_Right, Right, Bwd_Right, Bwd, Bwd_Left, Left, Fwd_Left.
USTRUCT()
struct FDLGaitSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Fall;
	UPROPERTY(EditAnywhere) TArray<TObjectPtr<UAnimSequence>> Walk;
	UPROPERTY(EditAnywhere) TArray<TObjectPtr<UAnimSequence>> Jog;
};

// One-off clips from the Universal Animation Library (Tools/import_ual.py).
USTRUCT()
struct FDLActionClips
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> PickUp;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Interact;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Recoil; // the mannequin's own, additive: keeps the aim
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> HitChest;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> HitHead;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Talk;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Refuse;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Reload;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Consume;
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Drive;   // sitting, hands on the wheel
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Wait;    // arms folded (loops)
	UPROPERTY(EditAnywhere) TObjectPtr<UAnimSequence> Cower;   // crouched, head down (loops)
};

// Runs on the animation thread. Game state is copied in PreUpdate.
struct FDLAnimProxy : public FAnimInstanceProxy
{
	explicit FDLAnimProxy(UAnimInstance* In) : FAnimInstanceProxy(In) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	// Copied from the game thread.
	const FDLGaitSet* Sets[2] = {};   // [0] unarmed, [1] pistol
	const UBlendSpace* AimOffset = nullptr;
	const UAnimSequence* Sprint = nullptr;
	const UAnimSequence* Action = nullptr;
	float ActionDuration = 0.f;
	bool bActionUpper = false;
	float WalkRef = 170.f, JogRef = 380.f;
	static constexpr float SprintRef = 720.f;                  // the Game Animation Sample sprint loop
	static constexpr float PistolWalkRef = 170.f, PistolJogRef = 380.f; // the mannequin pistol set's own speeds
	float RefWalk() const { return FMath::Lerp(WalkRef, PistolWalkRef, AimAlpha); }
	float RefJog() const { return FMath::Max(FMath::Lerp(JogRef, PistolJogRef, AimAlpha), RefWalk() + 1.f); }
	float Speed = 0.f, Direction = 0.f, AimPitch = 0.f;
	bool bFalling = false, bAiming = false;

	// Foot IK, from the ground under each foot (traced on the game thread). Component space, cm.
	float FootLift[2] = {};             // left, right: how far the ground under the foot is above (+) or below the floor
	FVector FootNormal[2] = { FVector::UpVector, FVector::UpVector };
	float PelvisDrop = 0.f;             // the hips come down so the lower foot can reach

	// Animation-thread state.
	float Phase = 0.f, Clock = 0.f, AimAlpha = 0.f;
	float ActionTime = 0.f, ActionW = 0.f;
	int32 ActionSerial = 0;
	TArray<FTransform> Ragdoll; // component space, every mesh bone; empty unless a Jolt ragdoll holds the body

private:
	float SprintWeight() const;
	void BlendAction(FPoseContext& Output) const;
	void PlantFeet(FPoseContext& Output) const;
	void TraceFeet(const UAnimInstance* Anim, float DeltaSeconds);
};

// Locomotion with an upper-body aim layer, all in C++ (no Anim Blueprint):
// - unarmed walk/jog in 8 directions, crossfading to the pistol walk/jog set while aiming,
//   so the arms hold the gun up while the legs strafe;
// - AO_Pistol aim offset bends the spine to the aim pitch;
// - sprint, and one-off actions (pick up, shoot, get hit, talk) blended on top;
// - foot IK: each foot is traced to the ground and the leg bent to reach it (two-bone IK), the hips dropped
//   for the lower foot, the foot tilted to the slope. A kerb or a stair no longer leaves a foot in the air.
// ponytail: no sync markers (gait clips share one phase). Move to an ABP with Control Rig when the art
// team takes over animation.
UCLASS()
class DEADLEDGER_API UDLAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UDLAnimInstance();

	// Pushed by the owning character every tick.
	bool bAiming = false;
	float AimPitch = 0.f;   // degrees, + is up

	UPROPERTY(EditAnywhere, Category = "Locomotion") FDLGaitSet Unarmed;
	UPROPERTY(EditAnywhere, Category = "Locomotion") FDLGaitSet Pistol;
	UPROPERTY(EditAnywhere, Category = "Locomotion") TObjectPtr<UBlendSpace> AimOffset;
	UPROPERTY(EditAnywhere, Category = "Locomotion") TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(EditAnywhere, Category = "Actions") FDLActionClips Actions;

	// Plays Clip once over the locomotion, or loops it for Duration seconds. Upper-body actions leave
	// the legs alone; the others give the legs back as soon as the character moves.
	void Play(UAnimSequence* Clip, bool bUpperBody, float Duration = 0.f);
	void Stop() { Action = nullptr; ++ActionSerial; } // back to the locomotion, blended
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Action;
	float ActionDuration = 0.f;
	bool bActionUpper = false;
	int32 ActionSerial = 0;

	// While a downed body falls (UDLJolt), its pose: component space, one per mesh bone. Empty otherwise.
	TArray<FTransform> RagdollPose;

	// Ground speeds the walk and jog clips were authored at; play rate scales from these.
	UPROPERTY(EditAnywhere, Category = "Locomotion") float WalkRefSpeed = 205.f; // Game Animation Sample neutral walk
	UPROPERTY(EditAnywhere, Category = "Locomotion") float JogRefSpeed = 515.f;  // and run

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FDLAnimProxy(this); }
};

// Copies the attach parent's pose by bone name (what Copy Pose From Mesh does in an ABP).
// Bones the parent lacks, like a MetaHuman's facial joints, keep their rest pose under their
// parent, so a MetaHuman head rides on the mannequin and the mannequin's own head can be hidden.
struct FDLCopyPoseProxy : public FAnimInstanceProxy
{
	explicit FDLCopyPoseProxy(UAnimInstance* In) : FAnimInstanceProxy(In) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	TArray<FTransform> SourcePose;      // parent's component-space bones, copied on the game thread
	TMap<FName, float> Controls;        // the face rig's controls, if this is a MetaHuman head
	TArray<int32> SourceIndexOfMesh;    // our mesh bone index -> parent bone index (or INDEX_NONE)
	TWeakObjectPtr<const USkeletalMeshComponent> MappedSource;
	TWeakObjectPtr<const USkeletalMesh> MappedMesh;
};

UCLASS()
class DEADLEDGER_API UDLCopyPoseAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FDLCopyPoseProxy(this); }
};
