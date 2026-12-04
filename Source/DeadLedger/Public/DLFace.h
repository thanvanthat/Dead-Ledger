// A head whose face moves: blinks, looks about, talks and shows a mood.
#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "DLFace.generated.h"

// A MetaHuman's face is a rig instead of morphs: UDLCopyPoseAnimInstance turns the same weights into rig controls.
// The morph targets come from Epic's MetaHuman base face rig (Tools/People/face_rig.py), so nothing
// heavier than morph weights runs in the game. Faces nobody can see don't tick.
UCLASS()
class DEADLEDGER_API UDLFaceComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UDLFaceComponent();

	// Move the mouth as if speaking for this long.
	void Talk(float Seconds);
	// Angry, Worry, Smile or Pain, 0..1. With Seconds it passes, and the Rest mood comes back.
	void Feel(FName Mood, float Amount, float Seconds = 0.f);
	// Eyes shut, nothing moves again.
	void Die();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const TMap<FName, float>& Weights() const { return Shown; }

private:
	FName Rest, Mood;
	float RestAmount = 0.f, MoodAmount = 0.f, MoodLeft = 0.f;
	float TalkLeft = 0.f, Clock = 0.f, NextBlink = 1.f, BlinkTime = 1.f, NextGlance = 0.f;
	FVector2D Gaze = FVector2D::ZeroVector, GazeGoal = FVector2D::ZeroVector; // + is the character's left, + is up
	TMap<FName, float> Shown;
	bool bDead = false;

	void Show(FName Morph, float Weight);
	void Ease(FName Morph, float Goal, float Dt, float Speed);
};
