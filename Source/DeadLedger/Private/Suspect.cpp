#include "Suspect.h"
#include "DLGameMode.h"
#include "DLMannequin.h"
#include "DLStyle.h"
#include "Animation/AnimSequence.h"
#include "UObject/ConstructorHelpers.h"

ASuspect::ASuspect()
{
	// The old cylinder stays as an invisible hitbox: E-trace and stray bullets still find the suspect.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Mesh->SetStaticMesh(Cylinder.Object);
	Mesh->SetRelativeScale3D(FVector(0.75f, 0.75f, 1.85f));
	Mesh->SetHiddenInGame(true);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Mesh);
	Body->SetAbsolute(false, false, true); // keep mannequin scale 1 under the scaled cylinder
	DLMannequin::SetupBody(Body, DLMannequin::EOutfit::CoatBroad, 92.f);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -50.f)); // cylinder-local: bottom of the 100-unit mesh
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UAnimSequence> Folded(TEXT("/Game/Characters/UAL/Anims/UAL_Idle_FoldArms_Loop.UAL_Idle_FoldArms_Loop"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Phone(TEXT("/Game/Characters/UAL/Anims/UAL_Idle_TalkingPhone_Loop.UAL_Idle_TalkingPhone_Loop"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/UAL/Anims/UAL_Idle_Loop.UAL_Idle_Loop"));
	MaleMesh = Body->GetSkeletalMeshAsset();
	FemaleMesh = DLMannequin::BodyMesh(DLMannequin::EOutfit::CoatSlim);
	WorkMesh = DLMannequin::BodyMesh(DLMannequin::EOutfit::WorkJacket);
	Idles.Add(TEXT("marla"), Folded.Object);
	Idles.Add(TEXT("cole"), Phone.Object);
	Idles.Add(TEXT("eddie"), Idle.Object);
}

void ASuspect::BeginPlay()
{
	Body->SetSkeletalMeshAsset(bFemale ? FemaleMesh : SuspectId == TEXT("eddie") ? WorkMesh : MaleMesh);
	Super::BeginPlay();
	if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(Body->GetAnimInstance()))
	{
		if (UAnimSequence* Stand = Idles.FindRef(SuspectId)) Anim->Unarmed.Idle = Stand;
	}
	DLPaint(Body, Color * 0.3f, TEXT("Paint Tint")); // cloth, not paint: darker than the map marker
	FString Who = SuspectId.ToString();            // "marla" -> Marla
	if (!Who.IsEmpty()) Who[0] = FChar::ToUpper(Who[0]);
	DLMannequin::WearHead(Body, Who);
	if (UDLFaceComponent* Face = DLMannequin::Face(Body))
	{
		Face->Feel(SuspectId == TEXT("marla") || SuspectId == TEXT("ashby") ? TEXT("Smile") : SuspectId == TEXT("cole") ? TEXT("Angry") : TEXT("Worry"), 0.35f);
	}
}

void ASuspect::StandOnGround()
{
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DLStand), false, this);
	const FVector At = GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 300.f), ECC_Pawn, Params))
		SetActorLocation(Hit.ImpactPoint + FVector(0.f, 0.f, 92.f));
}

void ASuspect::Speak(float Seconds)
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	const bool bCornered = GM && GM->Case.EvidenceAgainst(SuspectId) > 0 && SuspectId != TEXT("ashby"); // Ashby never shows it
	DLMannequin::Act(Body, bCornered ? &FDLActionClips::Refuse : &FDLActionClips::Talk, /*bUpperBody*/ false, Seconds + 0.5f);
	if (UDLFaceComponent* Face = DLMannequin::Face(Body))
	{
		Face->Talk(Seconds);
		if (bCornered) Face->Feel(SuspectId == TEXT("eddie") ? TEXT("Worry") : TEXT("Angry"), 0.9f, Seconds + 3.f);
	}
}

void ASuspect::Interact(ADLCharacter* By, bool bAccuse)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM) return;
	if (bAccuse) GM->Accuse(SuspectId, DisplayName);
	else GM->StartTalk(this);
}

float ASuspect::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	if (ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>())
	{
		GM->EndCase(false, SuspectId == GM->KillerId
			? TEXT("One shot. The book balances.\nAshby dies smiling, and takes Tomas Reyes's freedom with him. You are the last debt he collected.")
			: FString::Printf(TEXT("You shot %s.\nBy morning you are the story, and the Auditor is still out there."), *DisplayName));
	}
	return Damage;
}
