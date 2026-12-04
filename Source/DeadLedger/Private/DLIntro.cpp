#include "DLIntro.h"
#include "DLAudio.h"
#include "DLFace.h"
#include "DLStory.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"

// Shot list for OPENING.md. Positions are Pier District coordinates (Tools/build_pier_district.py):
// Main Street y=0, Precinct 9 south of it, the warehouse with Victor's body near (2000,-1600),
// Harbour Road y=-3200, Pier 9 running out to y=-8000.
namespace
{
	struct FShot { float Start; FVector From, To, LookFrom, LookTo; };
	const FShot GShots[] = {
		{  0.f, { 900, -10500, 1800 }, { 300, -9000, 1000 },  { 0, -6000, 0 },     { 0, -4300, 200 } },     // harbour, drifting toward Pier 9
		{  9.f, { -4200, -150, 220 },  { -1500, -100, 260 },  { 2000, 300, 300 },  { 3000, 500, 350 } },    // Main Street between the neon signs
		{ 17.f, { 1300, -2300, 1100 }, { 1650, -1950, 650 },  { 2000, -1600, 0 },  { 2000, -1600, 0 } },    // the warehouse, high over the sheet
		{ 27.f, { -4500, -3350, 250 }, { -1500, -3350, 300 }, { -1000, -3100, 400 }, { 2500, -3100, 500 } }, // Harbour Road
		// 36 s: swing in behind the detective (relative to the player, see Tick)
	};

	// Dr. Ashby is telling it. That is the first clue.
	const FDLCaption GCaptions[] = {
		{  1.0f,  4.0f, true,  TEXT("Saltreach. Pier District.") },
		{  4.0f,  7.5f, true,  TEXT("2:13 AM.") },
		{  3.0f,  8.5f, false, TEXT("I have kept a record of every case Rowan Locke ever solved.") },
		{ 10.5f, 15.5f, false, TEXT("Tonight I began writing the last one.") },
		{ 18.0f, 22.5f, true,  TEXT("Victor Hale. Accountant. The fifth in five weeks.") },
		{ 19.0f, 26.8f, false, TEXT("Five people dead. Beside each, a card, ruled twice in red, the way a bookkeeper closes an account.") },
		{ 28.0f, 31.5f, true,  TEXT("The Saltreach Courier prints his letters.") },
		{ 28.5f, 35.5f, false, TEXT("The papers call him the Auditor. He writes to them in cipher. He wants to be read.") },
		{ 37.5f, 43.5f, false, TEXT("Seven debts, he says. Two left to collect before the sun comes up.") },
	};

	float Ease(float A) { return FMath::SmoothStep(0.f, 1.f, FMath::Clamp(A, 0.f, 1.f)); }
}

ADLCinematic::ADLCinematic()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(60.f);              // longer lens than gameplay: reads as film
	Camera->bConstrainAspectRatio = false;

	Key = CreateDefaultSubobject<UPointLightComponent>(TEXT("Key"));
	Key->SetupAttachment(Camera);
	Key->SetRelativeLocation(FVector(0.f, -120.f, 120.f)); // above and to the camera's left
	Key->SetIntensityUnits(ELightUnits::Candelas);
	Key->SetIntensity(300.f);
	Key->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));  // warm tungsten
	Key->SetAttenuationRadius(900.f);
	Key->SetCastShadows(false);
	Key->SetVisibility(false);

	// Preview exposure. A paused world freezes auto-exposure at whatever gameplay last saw,
	// so the preview uses a fixed one: manual EV100 0 scaled by 2^bias, tuned by eye for the key light.
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = -1.5f;
	Camera->PostProcessBlendWeight = 0.f; // on only in Frame mode
}

void ADLCinematic::Light(float Candelas)
{
	Key->SetVisibility(Candelas > 0.f);
	Key->SetIntensity(Candelas);
}

void ADLCinematic::Expose(bool bPreview, float Focus)
{
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = PP.bOverride_AutoExposureApplyPhysicalCameraExposure = PP.bOverride_AutoExposureBias = bPreview;
	PP.bOverride_DepthOfFieldFstop = PP.bOverride_DepthOfFieldFocalDistance = Focus > 0.f;
	PP.bOverride_AutoExposureMinBrightness = Focus > 0.f; // a dark room must not turn a face white
	PP.AutoExposureMinBrightness = -1.f;
	PP.DepthOfFieldFstop = 2.8f;
	PP.DepthOfFieldFocalDistance = Focus;
	Camera->PostProcessBlendWeight = bPreview || Focus > 0.f ? 1.f : 0.f;
}

void ADLCinematic::Orbit()
{
	Mode = EMode::Orbit;
	Light(0.f);
	Expose(false, 0.f);
	Camera->SetFieldOfView(60.f);
}

void ADLCinematic::PlayIntro(const AActor* Who)
{
	Orbit();
	Mode = EMode::Intro;
	Time = 0.f;
	Lines = TArray<FDLCaption>(GCaptions, UE_ARRAY_COUNT(GCaptions));
	int32 Spoken = 0;
	for (FDLCaption& C : Lines)
	{
		if (C.bSuper) continue;
		C.Voice = FString::Printf(TEXT("intro_%d"), Spoken++);
		if (UDLAudio* Audio = UDLAudio::Get(this)) C.End = FMath::Max(C.End, C.Start + Audio->Length(C.Voice) + 0.4f);
	}
	if (Who) Detective = Who->GetActorTransform();
	Tick(0.f);
}

void ADLCinematic::PlayScene(const FDLChapter& Chapter)
{
	Orbit();
	Mode = EMode::Scene;
	Time = 0.f;
	SceneFrom = Chapter.From; SceneTo = Chapter.To; SceneLook = Chapter.Look;
	Lines = { { 0.6f, 9.f, true, Chapter.Super } };
	float At = 1.2f;
	for (int32 i = 0; i < 2; ++i)
	{
		const FString Voice = FString::Printf(TEXT("chapter_%d_%d"), int32(&Chapter - DLStory::Chapters().GetData()) + 1, i);
		UDLAudio* Audio = UDLAudio::Get(this);
		const float Seconds = FMath::Max(3.8f, Audio ? Audio->Length(Voice) + 0.5f : 0.f);
		Lines.Add({ At, At + Seconds, false, Chapter.Narration[i], Voice });
		At += Seconds + 0.2f;
	}
	SceneLength = FMath::Max(9.5f, At + 0.5f);
	Tick(0.f);
}

void ADLCinematic::FrameTalk(const AActor* Speaker, const AActor* Listener)
{
	auto Head = [](const AActor* Who)
	{
		const UDLFaceComponent* Face = Who->FindComponentByClass<UDLFaceComponent>();
		// A MetaHuman face hangs from the body's root; its head bone is where the head is.
		return (Face ? (Face->DoesSocketExist(TEXT("head")) ? Face->GetSocketLocation(TEXT("head")) : Face->GetComponentLocation()) : Who->GetActorLocation() + FVector(0.f, 0.f, 62.f)) + FVector(0.f, 0.f, 7.f);
	};
	Mode = EMode::Talk;
	Time = 0.f;
	const FVector Face = Head(Speaker);
	const FVector Way = (Listener->GetActorLocation() - Speaker->GetActorLocation()).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
	const float Gap = FVector::Dist2D(Speaker->GetActorLocation(), Listener->GetActorLocation());
	SceneFrom = Face + Way * FMath::Clamp(Gap * 0.75f, 80.f, 120.f) + Side * 34.f - FVector(0.f, 0.f, 6.f);
	SceneTo = SceneFrom - Way * 12.f;
	SceneLook = Face - FVector(0.f, 0.f, 12.f) - Side * 8.f; // a little off centre, clear of the words
	Camera->SetFieldOfView(58.f);
	Light(2.4f);
	Expose(false, FVector::Dist(SceneFrom, Face));
	Tick(0.f);
}

void ADLCinematic::FrameDetective(const AActor* Who)
{
	Mode = EMode::Frame;
	if (!Who) return;
	// In front of the detective, aimed a little to their right so they stand right of centre,
	// clear of the menu panel on the left.
	const FVector P = Who->GetActorLocation(), F = Who->GetActorForwardVector(), R = Who->GetActorRightVector();
	const FVector From = P + F * 300.f + FVector(0.f, 0.f, 35.f);
	SetActorLocationAndRotation(From, (P + R * 85.f + FVector(0.f, 0.f, 10.f) - From).Rotation());
	Camera->SetFieldOfView(55.f);
	Light(300.f);
	Expose(true, 0.f);
}

void ADLCinematic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (Mode == EMode::Intro || Mode == EMode::Scene)
	{
		for (const FDLCaption& C : Lines)
		{
			if (C.Voice.IsEmpty() || C.Start > Time || C.Start <= Time - DeltaSeconds) continue;
			if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Say(C.Voice);
		}
	}

	if (Mode == EMode::Orbit)
	{
		// A slow swing over the harbour, where there is nothing to fly through, with the whole city ahead.
		const FVector Centre(0.f, 9000.f, 1200.f);
		const FVector From(FMath::Sin(Time * 0.04f) * 14000.f, -14000.f, 3400.f);
		SetActorLocationAndRotation(From, (Centre - From).Rotation());
		return;
	}
	if (Mode == EMode::Scene || Mode == EMode::Talk)
	{
		const FVector At = FMath::Lerp(SceneFrom, SceneTo, Mode == EMode::Scene ? Ease(Time / SceneLength) : FMath::Clamp(Time / 8.f, 0.f, 1.f));
		SetActorLocationAndRotation(At, (SceneLook - At).Rotation());
		return;
	}
	if (Mode != EMode::Intro) return;

	FVector From, To, LookFrom, LookTo;
	float Start = 0.f, End = 1.f;
	int32 Shot = UE_ARRAY_COUNT(GShots);
	for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(GShots); ++i)
	{
		if (Time < (i + 1 < (int32)UE_ARRAY_COUNT(GShots) ? GShots[i + 1].Start : 36.f)) { Shot = i; break; }
	}
	if (Shot < (int32)UE_ARRAY_COUNT(GShots))
	{
		const FShot& S = GShots[Shot];
		From = S.From; To = S.To; LookFrom = S.LookFrom; LookTo = S.LookTo;
		Start = S.Start; End = Shot + 1 < (int32)UE_ARRAY_COUNT(GShots) ? GShots[Shot + 1].Start : 36.f;
	}
	else
	{
		// Behind the detective, ending near the gameplay camera so the hand-off is a short blend.
		const FVector P = Detective.GetLocation(), F = Detective.GetRotation().GetForwardVector(), R = Detective.GetRotation().GetRightVector();
		From = P - F * 900.f + R * 400.f + FVector(0.f, 0.f, 450.f);
		To = P - F * 330.f + R * 60.f + FVector(0.f, 0.f, 110.f);
		LookFrom = P + FVector(0.f, 0.f, 50.f);
		LookTo = P + F * 1200.f + FVector(0.f, 0.f, 80.f);
		Start = 36.f; End = TitleCardAt;
	}
	const float A = Ease((Time - Start) / (End - Start));
	const FVector At = FMath::Lerp(From, To, A);
	SetActorLocationAndRotation(At, (FMath::Lerp(LookFrom, LookTo, A) - At).Rotation());
}
