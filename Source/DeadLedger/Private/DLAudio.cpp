#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLSettings.h"
#include "RadioReceiver.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogDLAudio, Log, All);

UDLAudio* UDLAudio::Get(const UObject* Context)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDLAudio>() : nullptr;
}

void UDLAudio::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	auto MakeAttenuation = [this](float Inner, float Falloff)
	{
		USoundAttenuation* A = NewObject<USoundAttenuation>(this);
		A->Attenuation.bAttenuate = true;
		A->Attenuation.bSpatialize = true;
		A->Attenuation.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
		A->Attenuation.FalloffDistance = Falloff;
		A->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		return A;
	};
	// Load the gameplay sounds now: loading one on its first use stalls that frame.
	for (const TCHAR* Name : { TEXT("SFX_Gunshot"), TEXT("SFX_Footstep_1"), TEXT("SFX_Footstep_2"), TEXT("SFX_Footstep_3"), TEXT("SFX_Cuffs"), TEXT("SFX_Record"),
		TEXT("SFX_Heartbeat"), TEXT("STG_Clue"), TEXT("STG_Broadcast"), TEXT("STG_Wanted"), TEXT("STG_Solved"), TEXT("STG_Failed"), TEXT("AMB_Harbour"), TEXT("AMB_Water"), TEXT("AMB_Club"), TEXT("AMB_Warehouse"), TEXT("AMB_Radio"),
		TEXT("MUS_Explore"), TEXT("MUS_Tension"), TEXT("MUS_Chase"), TEXT("SFX_EngineIdle"), TEXT("SFX_EngineDrive") }) Sound(Name);

	Near = MakeAttenuation(200.f, 2500.f);  // footsteps, radios, cuffs
	Far = MakeAttenuation(600.f, 8000.f);   // gunfire carries across the district
	Place = MakeAttenuation(500.f, 2200.f);
}

USoundBase* UDLAudio::Sound(const TCHAR* Name)
{
	const FName Key(Name);
	if (TObjectPtr<USoundBase>* Found = Sounds.Find(Key)) return *Found;
	USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, *FPaths::GetBaseFilename(Name)));
	if (!S) UE_LOG(LogDLAudio, Warning, TEXT("Missing /Game/Audio/%s: run Tools/Score/compose.ps1, Tools/Voice/make_voices.py and Tools/import_audio.py"), Name);
	Sounds.Add(Key, S); // cache misses too, so the warning prints once
	return S;
}

UAudioComponent* UDLAudio::Loop2D(const TCHAR* Name)
{
	USoundBase* S = Sound(Name);
	if (!S) return nullptr;
	S->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; // a silent stem must keep its place, not restart
	UAudioComponent* C = UGameplayStatics::CreateSound2D(this, S, 0.f, 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ true);
	if (C)
	{
		C->bIsUISound = true; // keeps playing under the pause menu
		C->Play();
	}
	return C;
}

void UDLAudio::SetMusic(EDLMusic NewMusic)
{
	if (NewMusic == Music) return;
	Music = NewMusic;
	if (Theme) Theme->FadeOut(1.5f, 0.f);
	Theme = nullptr;
	if (NewMusic != EDLMusic::Case)
	{
		for (UAudioComponent* Stem : Stems) if (Stem) Stem->FadeOut(2.5f, 0.f);
		Stems.Reset();
	}

	switch (NewMusic)
	{
	case EDLMusic::Menu:  Theme = Loop2D(TEXT("MUS_Menu")); break;
	case EDLMusic::Intro: Theme = Loop2D(TEXT("MUS_Intro")); break; // the WAV isn't looping: plays once
	case EDLMusic::Case:
		// Same length, started in the same frame: they stay sample-locked all night.
		for (const TCHAR* Stem : { TEXT("MUS_Explore"), TEXT("MUS_Tension"), TEXT("MUS_Chase") }) Stems.Add(Loop2D(Stem));
		Mix = FDLStemMix();
		break;
	default: break;
	}
}

void UDLAudio::Stinger(const TCHAR* Name)
{
	const UDLSettings& S = UDLSettings::Get();
	UGameplayStatics::PlaySound2D(this, Sound(Name), S.Bus(S.Options.MusicVolume), 1.f, 0.f, nullptr, nullptr, true);
	DuckHold = 3.f;
}

void UDLAudio::Sfx(const TCHAR* Name, const FVector& At, float Volume, bool bFar)
{
	const UDLSettings& S = UDLSettings::Get();
	UGameplayStatics::PlaySoundAtLocation(this, Sound(Name), At, Volume * S.Bus(S.Options.SfxVolume),
		FMath::FRandRange(0.94f, 1.06f), 0.f, bFar ? Far : Near);
}

UAudioComponent* UDLAudio::Attach(const TCHAR* Name, USceneComponent* To)
{
	USoundBase* S = Sound(Name);
	if (!S || !To) return nullptr;
	S->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; // at volume 0 it must keep running, not stop
	return UGameplayStatics::SpawnSoundAttached(S, To, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, 0.f, 1.f, 0.f, Place);
}

void UDLAudio::Ui(const TCHAR* Name, float Volume)
{
	const UDLSettings& S = UDLSettings::Get();
	UGameplayStatics::PlaySound2D(this, Sound(Name), Volume * S.Bus(S.Options.UiVolume), 1.f, 0.f, nullptr, nullptr, true);
}

float UDLAudio::Length(const FString& Key)
{
	const USoundBase* S = Sound(*(TEXT("Voice/VO_") + Key));
	return S ? S->Duration : 0.f;
}

float UDLAudio::Say(const FString& Key)
{
	Hush();
	const float Seconds = Length(Key);
	if (Seconds <= 0.f) return 0.f;
	const UDLSettings& S = UDLSettings::Get();
	Speech = UGameplayStatics::CreateSound2D(this, Sound(*(TEXT("Voice/VO_") + Key)), S.Bus(S.Options.VoiceVolume), 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ true);
	if (!Speech) return Seconds; // no sound device: the timing still holds
	Speech->EnvelopeFollowerReleaseTime = 35; // ms: fast enough to see syllables
	Speech->OnAudioSingleEnvelopeValueNative.AddWeakLambda(this, [this](const UAudioComponent* From, const USoundWave*, const float Value) { if (From == Speech) Loud = Value; });
	Speech->Play();
	SpeechEnds = GetWorld()->GetTimeSeconds() + Seconds;
	UE_LOG(LogDLAudio, Log, TEXT("Say %s %.1f s"), *Key, Seconds);
	return Seconds;
}

void UDLAudio::Hush()
{
	if (Speech) Speech->FadeOut(0.12f, 0.f);
	Speech = nullptr;
	SpeechEnds = Loud = 0.f;
}

float UDLAudio::SpeechLeft() const { return FMath::Max(0.f, SpeechEnds - GetWorld()->GetTimeSeconds()); }

void UDLAudio::Bark(const TCHAR* Key, int32 Takes, const FVector& At)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextBark || SpeechLeft() > 0.f) return;
	NextBark = Now + 4.f; // a squad doesn't shout in chorus
	const UDLSettings& S = UDLSettings::Get();
	UGameplayStatics::PlaySoundAtLocation(this, Sound(*FString::Printf(TEXT("Voice/VO_%s_%d"), Key, FMath::RandRange(1, Takes))), At,
		1.4f * S.Bus(S.Options.VoiceVolume), FMath::FRandRange(0.95f, 1.05f), 0.f, Far);
}

void UDLAudio::Footsteps(ACharacter* Who, float& Stride, float DeltaSeconds)
{
	if (!Who || !Who->GetCharacterMovement() || !Who->GetCharacterMovement()->IsMovingOnGround()) return;
	const float Speed = Who->GetVelocity().Size2D();
	if (Speed < 50.f) { Stride = 0.f; return; }
	Stride += Speed * DeltaSeconds;
	if (Stride < (Speed > 500.f ? 190.f : 140.f)) return;
	Stride = 0.f;
	static const TCHAR* Takes[] = { TEXT("SFX_Footstep_1"), TEXT("SFX_Footstep_2"), TEXT("SFX_Footstep_3") };
	Sfx(Takes[FMath::RandRange(0, 2)], Who->GetActorLocation() - FVector(0.f, 0.f, 90.f), FMath::Clamp(Speed / 650.f, 0.35f, 1.f));
}

void UDLAudio::Tick(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay()) return;
	const UDLSettings& S = UDLSettings::Get();
	const ADLGameMode* GM = World->GetAuthGameMode<ADLGameMode>();
	const bool bPaused = World->IsPaused();

	if (!Ambience) Ambience = Loop2D(TEXT("AMB_Harbour"));
	if (Places.IsEmpty())
	{
		static const TPair<const TCHAR*, FVector> Spots[] = { // the pier's two sides, the Velvet Room, the diner, the warehouse
			{ TEXT("AMB_Water"), FVector(-700.f, -6200.f, -50.f) }, { TEXT("AMB_Water"), FVector(700.f, -6900.f, -50.f) },
			{ TEXT("AMB_Club"), FVector(1300.f, 600.f, 180.f) }, { TEXT("AMB_Club"), FVector(-5250.f, -600.f, 180.f) },
			{ TEXT("AMB_Warehouse"), FVector(2000.f, -1600.f, 350.f) } };
		for (const auto& [Name, At] : Spots)
		{
			if (UAudioComponent* C = UGameplayStatics::SpawnSoundAtLocation(this, Sound(Name), At, FRotator::ZeroRotator, 0.f, 1.f, 0.f, Place))
			{
				if (Sound(Name)) Sound(Name)->VirtualizationMode = EVirtualizationMode::Restart; // silent at first and out of range: it must come back
				Places.Add(C);
			}
		}
	}
	if (!Heartbeat) Heartbeat = Loop2D(TEXT("SFX_Heartbeat"));

	// Investigation stems follow the case: tension for gunfire, broadcasts and the late chapters, chase while wanted.
	if (Music == EDLMusic::Case && GM && !bPaused)
	{
		const bool bLive = GM->IsPlaying();
		const bool Want[3] = { bLive, bLive && (GM->Heat.Value > 5.f || GM->IsOnAir() || GM->Chapter >= 3), bLive && GM->Heat.IsWanted() };
		Mix.Update(Want, DeltaSeconds);
		if (Want[2] && !bWasWanted) Stinger(TEXT("STG_Wanted"));
		bWasWanted = Want[2];
	}

	DuckHold -= DeltaSeconds;
	const bool bSpeech = SpeechLeft() > 0.f;
	if (!bSpeech) Loud = 0.f;
	if (Speech) Speech->SetVolumeMultiplier(S.Bus(S.Options.VoiceVolume));
	Duck = FMath::FInterpTo(Duck, bSpeech ? 0.35f : DuckHold > 0.f ? 0.45f : (bPaused ? 0.6f : 1.f), DeltaSeconds, 3.f);
	const float MusicGain = S.Bus(S.Options.MusicVolume) * Duck;
	for (int32 i = 0; i < Stems.Num(); ++i)
	{
		if (Stems[i]) Stems[i]->SetVolumeMultiplier(Mix.Level[i] * MusicGain);
	}
	if (Theme) Theme->SetVolumeMultiplier(MusicGain);
	if (Ambience) Ambience->SetVolumeMultiplier(S.Bus(S.Options.AmbienceVolume) * (Music == EDLMusic::Intro ? 0.5f : 1.f));

	for (UAudioComponent* C : Places) if (C) C->SetVolumeMultiplier(S.Bus(S.Options.AmbienceVolume) * (Music == EDLMusic::Case ? 1.f : 0.f));

	// Heartbeat under 60 health.
	const ADLCharacter* Player = Cast<ADLCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	const float Pulse = (GM && GM->IsPlaying() && Player && Player->Health > 0.f) ? FMath::Clamp(1.f - Player->Health / 60.f, 0.f, 1.f) : 0.f;
	if (Heartbeat) Heartbeat->SetVolumeMultiplier(Pulse * S.Bus(S.Options.SfxVolume));

	// The Night Caller hisses out of every receiver while on air, so you can find them by ear.
	const bool bOnAir = GM && GM->IsPlaying() && GM->IsOnAir();
	if (bOnAir && Radios.IsEmpty())
	{
		for (TActorIterator<ARadioReceiver> It(World); It; ++It)
		{
			Radios.Add(UGameplayStatics::SpawnSoundAttached(Sound(TEXT("AMB_Radio")), It->GetRootComponent(), NAME_None,
				FVector(0.f, 0.f, 80.f), EAttachLocation::KeepRelativeOffset, true, 0.f, 1.f, 0.f, Near, nullptr, true));
		}
	}
	else if (!bOnAir && !Radios.IsEmpty())
	{
		for (UAudioComponent* R : Radios) if (R) R->FadeOut(0.5f, 0.f);
		Radios.Reset();
	}
	for (UAudioComponent* R : Radios)
	{
		if (R) R->SetVolumeMultiplier(S.Bus(S.Options.SfxVolume) * (GM && GM->HasRecordedCurrent() ? 0.35f : 1.f));
	}
}
