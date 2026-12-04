#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DLAudio.generated.h"

class ACharacter;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USceneComponent;

enum class EDLMusic : uint8 { None, Menu, Intro, Case };

// Investigation music levels with hysteresis: a stem rises in 1.5 s when its reason starts,
// holds 8 s after the reason ends (no flip-flopping at the edge of a cop's sight), then falls
// over 6 s. Stems: 0 explore, 1 tension, 2 chase. Pure, so it's unit-tested.
struct FDLStemMix
{
	float Level[3] = { 0.f, 0.f, 0.f };
	float Hold[3] = { 0.f, 0.f, 0.f };

	void Update(const bool (&Want)[3], float DeltaSeconds)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			Hold[i] = Want[i] ? 8.f : FMath::Max(0.f, Hold[i] - DeltaSeconds);
			const float Target = Hold[i] > 0.f ? 1.f : 0.f;
			Level[i] = FMath::FInterpConstantTo(Level[i], Target, DeltaSeconds, Target > Level[i] ? 1.f / 1.5f : 1.f / 6.f);
		}
	}
};

// The mixer and the score. Every sound goes through one of the buses (Voice, Music, Sfx, Ambience,
// Ui) and is scaled by that bus's slider in UDLSettings, including sounds already playing.
// Investigation music is three stems of identical length started in the same frame
// (sample-locked), crossfaded by heat, broadcasts and chapter. Stingers duck the stems.
// Sounds are the WAVs from Tools/Score, imported to /Game/Audio by Tools/import_audio.py.
UCLASS()
class DEADLEDGER_API UDLAudio : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDLAudio* Get(const UObject* Context);

	void SetMusic(EDLMusic NewMusic);
	void Stinger(const TCHAR* Name);
	void Sfx(const TCHAR* Name, const FVector& At, float Volume = 1.f, bool bFar = false); // 3D, pitch varied
	void Ui(const TCHAR* Name, float Volume = 1.f);                                        // 2D, plays while paused

	// Speech: /Game/Audio/Voice/VO_<Key>, made by Tools/Voice. One person talks at a time, and the music makes room.
	float Say(const FString& Key);          // how long it lasts, 0 if there is no such recording
	float Length(const FString& Key);
	void Hush();
	float SpeechLeft() const;
	float Loudness() const { return Loud; } // of the voice right now, for mouths
	void Bark(const TCHAR* Key, int32 Takes, const FVector& At); // a shout in the world, one of several takes

	void Footsteps(ACharacter* Who, float& Stride, float DeltaSeconds);                    // call every Tick
	UAudioComponent* Attach(const TCHAR* Name, USceneComponent* To);                       // a loop that goes where To goes, silent until you set its volume

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsTickableWhenPaused() const override { return true; } // sliders work in the pause menu
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDLAudio, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

private:
	USoundBase* Sound(const TCHAR* Name);
	UAudioComponent* Loop2D(const TCHAR* Name);

	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Stems;   // explore, tension, chase
	UPROPERTY() TObjectPtr<UAudioComponent> Theme;           // menu loop or the intro cue
	UPROPERTY() TObjectPtr<UAudioComponent> Ambience;
	UPROPERTY() TObjectPtr<UAudioComponent> Speech;
	UPROPERTY() TObjectPtr<UAudioComponent> Heartbeat;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Places;  // water, bars, the warehouse: heard from where they are
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Radios;  // static at every receiver while on air
	UPROPERTY() TObjectPtr<USoundAttenuation> Near;
	UPROPERTY() TObjectPtr<USoundAttenuation> Far;
	UPROPERTY() TObjectPtr<USoundAttenuation> Place;

	EDLMusic Music = EDLMusic::None;
	FDLStemMix Mix;
	float Duck = 1.f;
	float DuckHold = 0.f;
	float SpeechEnds = 0.f;
	float NextBark = 0.f;
	float Loud = 0.f;
	bool bWasWanted = false;
};
