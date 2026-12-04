#include "DLFace.h"
#include "DLAudio.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

static const FName Moods[] = { TEXT("Angry"), TEXT("Worry"), TEXT("Smile"), TEXT("Pain") };

UDLFaceComponent::UDLFaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	NextBlink = FMath::FRandRange(0.5f, 4.f); // a crowd shouldn't blink together
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void UDLFaceComponent::Talk(float Seconds) { TalkLeft = Seconds; }

void UDLFaceComponent::Feel(FName NewMood, float Amount, float Seconds)
{
	if (Seconds <= 0.f)
	{
		Rest = NewMood;
		RestAmount = Amount;
		if (MoodLeft > 0.f) return;
	}
	Mood = NewMood;
	MoodAmount = Amount;
	MoodLeft = Seconds;
}

void UDLFaceComponent::Die()
{
	bDead = true;
	for (FName M : Moods) Show(M, M == TEXT("Pain") ? 0.25f : 0.f);
	for (const TCHAR* M : { TEXT("LookL"), TEXT("LookR"), TEXT("LookU"), TEXT("LookD"), TEXT("Wide"), TEXT("Round") }) Show(M, 0.f);
	Show(TEXT("Open"), 0.15f);
	Show(TEXT("Blink"), 0.8f);
}

void UDLFaceComponent::Show(FName Morph, float Weight)
{
	Shown.FindOrAdd(Morph) = Weight;
	SetMorphTarget(Morph, Weight);
}

void UDLFaceComponent::Ease(FName Morph, float Goal, float Dt, float Speed)
{
	const float Now = Shown.FindRef(Morph);
	const float Next = FMath::FInterpTo(Now, Goal, Dt, Speed);
	if (FMath::IsNearlyEqual(Next, Now, 0.0005f)) return;
	Show(Morph, Next);
}

void UDLFaceComponent::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(Dt, TickType, ThisTickFunction);
	Clock += Dt;
	TalkLeft -= Dt;
	if (MoodLeft > 0.f && (MoodLeft -= Dt) <= 0.f)
	{
		Mood = Rest;
		MoodAmount = RestAmount;
	}
	if (bDead || !WasRecentlyRendered(0.2f)) return;

	for (FName M : Moods) Ease(M, M == Mood ? MoodAmount : 0.f, Dt, 6.f);

	// Speech: the jaw follows the voice. Without a recording it moves at syllable speed, and lips that drift between wide and round. Two waves that
	// don't share a beat, so it never looks like a loop.
	const bool bTalk = TalkLeft > 0.f;
	const UDLAudio* Audio = UDLAudio::Get(this);
	const float Beat = Audio && Audio->SpeechLeft() > 0.f ? FMath::Clamp((Audio->Loudness() - 0.015f) * 16.f, 0.f, 1.1f) * (0.62f + 0.38f * FMath::Sin(Clock * 21.f))
		: FMath::Max(0.f, FMath::Sin(Clock * 21.f)) * (0.55f + 0.45f * FMath::Sin(Clock * 5.3f));
	const float Lips = FMath::Sin(Clock * 7.9f);
	Ease(TEXT("Open"), bTalk ? 0.04f + 0.46f * FMath::Max(0.f, Beat) : 0.f, Dt, 22.f);
	Ease(TEXT("Wide"), bTalk ? (0.1f + 0.3f * FMath::Min(1.f, 2.f * Beat)) * FMath::Max(0.f, Lips) : 0.f, Dt, 14.f);
	Ease(TEXT("Round"), bTalk ? (0.1f + 0.3f * FMath::Min(1.f, 2.f * Beat)) * FMath::Max(0.f, -Lips) : 0.f, Dt, 14.f);

	// Eyes: on the player when they stand close and in front, otherwise small glances.
	const AActor* Owner = GetOwner();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	FVector To = Player ? Player->GetActorLocation() - Owner->GetActorLocation() : FVector::ZeroVector;
	const bool bWatch = Player && Player != Owner && To.SizeSquared() < FMath::Square(700.f)
		&& FMath::Abs(FMath::FindDeltaAngleDegrees(Owner->GetActorRotation().Yaw, To.Rotation().Yaw)) < 60.f;
	if (bWatch)
	{
		const float Right = FMath::FindDeltaAngleDegrees(Owner->GetActorRotation().Yaw, To.Rotation().Yaw);
		GazeGoal = FVector2D(FMath::Clamp(-Right / 45.f, -0.7f, 0.7f), 0.f);
	}
	else if ((NextGlance -= Dt) <= 0.f)
	{
		NextGlance = FMath::FRandRange(0.8f, 3.f);
		GazeGoal = FVector2D(FMath::FRandRange(-0.4f, 0.4f), FMath::FRandRange(-0.2f, 0.15f));
	}
	Gaze = FMath::Vector2DInterpTo(Gaze, GazeGoal, Dt, 18.f); // eyes dart, they don't pan
	Ease(TEXT("LookL"), FMath::Max(0.f, Gaze.X), Dt, 60.f);
	Ease(TEXT("LookR"), FMath::Max(0.f, -Gaze.X), Dt, 60.f);
	Ease(TEXT("LookU"), FMath::Max(0.f, Gaze.Y), Dt, 60.f);
	Ease(TEXT("LookD"), FMath::Max(0.f, -Gaze.Y), Dt, 60.f);

	// A blink: shut in 0.07 s, open again in 0.13 s.
	BlinkTime += Dt;
	if ((NextBlink -= Dt) <= 0.f)
	{
		NextBlink = FMath::FRandRange(2.f, 6.f);
		BlinkTime = 0.f;
	}
	const float Lid = BlinkTime < 0.07f ? BlinkTime / 0.07f : FMath::Max(0.f, 1.f - (BlinkTime - 0.07f) / 0.13f);
	// Pain already closes the eyes, and two closings would push the lid through the cheek.
	Ease(TEXT("Blink"), Lid * (1.f - 0.7f * Shown.FindRef(TEXT("Pain"))), Dt, 90.f);
}
