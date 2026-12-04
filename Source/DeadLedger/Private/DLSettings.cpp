#include "DLSettings.h"
#include "Engine/Engine.h"

const TArray<FString> UDLSettings::CoatNames = { TEXT("Trench brown"), TEXT("Charcoal"), TEXT("Navy"), TEXT("Olive"), TEXT("Burgundy"), TEXT("Bone") };
const TArray<FString> UDLSettings::CrosshairNames = { TEXT("Cross"), TEXT("Dot"), TEXT("Ring") };
const TArray<FString> UDLSettings::CrosshairColorNames = { TEXT("Ivory"), TEXT("Gold"), TEXT("Cyan"), TEXT("Green") };

UDLSettings& UDLSettings::Get()
{
	if (UDLSettings* S = Cast<UDLSettings>(GEngine ? GEngine->GetGameUserSettings() : nullptr)) return *S;
	return *GetMutableDefault<UDLSettings>(); // commandlets and tests, where the engine made a plain UGameUserSettings
}

FLinearColor UDLSettings::CoatTint() const
{
	static const FLinearColor Coats[] = {
		{ 0.22f, 0.15f, 0.08f }, { 0.05f, 0.05f, 0.06f }, { 0.04f, 0.06f, 0.15f },
		{ 0.12f, 0.13f, 0.06f }, { 0.20f, 0.03f, 0.05f }, { 0.50f, 0.47f, 0.40f } };
	return Coats[FMath::Clamp(Options.CoatColor, 0, (int32)UE_ARRAY_COUNT(Coats) - 1)];
}

FLinearColor UDLSettings::CrosshairTint() const
{
	static const FLinearColor Colors[] = { { 0.9f, 0.9f, 0.85f }, { 1.f, 0.78f, 0.35f }, { 0.3f, 0.9f, 1.f }, { 0.45f, 1.f, 0.45f } };
	return Colors[FMath::Clamp(Options.CrosshairColor, 0, (int32)UE_ARRAY_COUNT(Colors) - 1)];
}

void UDLSettings::ApplyBrightness() const
{
	if (GEngine) GEngine->DisplayGamma = FMath::Lerp(1.8f, 2.6f, Options.Brightness); // 2.2 at the default 0.5
}
