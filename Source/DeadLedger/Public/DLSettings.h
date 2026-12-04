#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "DLSettings.generated.h"

// Everything the player can change in Settings and Customize. Defaults live here, so
// "Reset to defaults" is Options = FDLOptions().
USTRUCT()
struct FDLOptions
{
	GENERATED_BODY()

	// Audio buses, 0..1 sliders (squared into gain by UDLSettings::Bus).
	UPROPERTY() float MasterVolume = 0.8f;
	UPROPERTY() float MusicVolume = 0.7f;
	UPROPERTY() float VoiceVolume = 0.8f;
	UPROPERTY() float SfxVolume = 0.8f;
	UPROPERTY() float AmbienceVolume = 0.7f;
	UPROPERTY() float UiVolume = 0.6f;

	// Controls.
	UPROPERTY() float LookSensitivity = 1.f;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() float FieldOfView = 90.f;

	// Picture (window mode, resolution, quality, v-sync and frame cap are in UGameUserSettings).
	UPROPERTY() float Brightness = 0.5f;
	UPROPERTY() bool bFilmGrain = true;

	// Accessibility.
	UPROPERTY() int32 TextSize = 0;          // 100 / 125 / 150 %
	UPROPERTY() bool bCaptionBackground = true;
	UPROPERTY() bool bShowMinimap = true;
	UPROPERTY() bool bSkipIntro = false;

	// Customize.
	UPROPERTY() int32 BodyType = 0;          // 0 broad (Manny), 1 slim (Quinn)
	UPROPERTY() int32 CoatColor = 0;
	UPROPERTY() int32 CrosshairStyle = 0;
	UPROPERTY() int32 CrosshairColor = 0;
};

// Saved to Saved/Config/<Platform>/GameUserSettings.ini. Registered as the engine's
// GameUserSettingsClassName in DefaultEngine.ini.
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class DEADLEDGER_API UDLSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UDLSettings& Get();

	UPROPERTY(config)
	FDLOptions Options;

	// Slider to linear gain: squared so the whole travel is audible, 0 is silence.
	// 2.6 brings the default sliders to about -27 dB in play; the cap keeps gunshots from distorting.
	float Bus(float Slider) const { return FMath::Min(1.5f, 2.6f * Gain(Options.MasterVolume) * Gain(Slider)); }
	static float Gain(float Slider) { return FMath::Square(FMath::Clamp(Slider, 0.f, 1.f)); }
	float TextScale() const { return 1.f + 0.25f * FMath::Clamp(Options.TextSize, 0, 2); }

	static const TArray<FString> CoatNames;
	static const TArray<FString> CrosshairNames;
	static const TArray<FString> CrosshairColorNames;
	FLinearColor CoatTint() const;
	FLinearColor CrosshairTint() const;

	// Pushes brightness to the renderer (display gamma).
	void ApplyBrightness() const;
};
