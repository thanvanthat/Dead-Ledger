#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DLIntro.generated.h"

class UCameraComponent;
struct FDLChapter;

// One line of on-screen text in the opening. Supers are place/time cards; the rest is narration.
struct FDLCaption
{
	float Start, End;
	bool bSuper;
	const TCHAR* Text;
	FString Voice; // the recording, for narration
};

// The camera for everything that isn't gameplay: the slow orbit behind the title screen, the
// scripted opening (shot list and captions from OPENING.md) and the customize preview.
UCLASS()
class DEADLEDGER_API ADLCinematic : public AActor
{
	GENERATED_BODY()

public:
	ADLCinematic();

	enum class EMode : uint8 { Orbit, Intro, Frame, Scene, Talk };

	void Orbit();
	void PlayIntro(const AActor* Detective);
	void FrameDetective(const AActor* Detective); // customize preview: the detective, centre-right
	void PlayScene(const FDLChapter& Chapter);    // a chapter's opening shot
	void FrameTalk(const AActor* Speaker, const AActor* Listener); // close on whoever is talking

	EMode GetMode() const { return Mode; }
	float GetTime() const { return Time; }

	static constexpr float TitleCardAt = 44.f;
	static constexpr float IntroLength = 48.f;
	float GetSceneLength() const { return SceneLength; } // as long as its narration takes
	TConstArrayView<FDLCaption> Captions() const { return Lines; }

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	// Soft key light for the customize preview, so the coat reads true under the district's neon.
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<class UPointLightComponent> Key;

	EMode Mode = EMode::Orbit;
	float Time = 0.f;
	TArray<FDLCaption> Lines;
	FVector SceneFrom, SceneTo, SceneLook;
	float SceneLength = 9.5f;
	void Light(float Candelas);          // the key light, 0 = off
	void Expose(bool bPreview, float Focus); // the preview's fixed exposure, or a shallow focus at Focus cm
	FTransform Detective = FTransform::Identity; // where the last shot lands
};
