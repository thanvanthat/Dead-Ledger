#include "Cop.h"
#include "DLJolt.h"
#include "CopController.h"
#include "DLGameMode.h"
#include "DLMannequin.h"
#include "DLStyle.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationInvokerComponent.h"

ACop::ACop()
{
	AIControllerClass = ACopController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 92.f);
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 360.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 420.f;

	DLMannequin::SetupBody(GetMesh(), DLMannequin::EOutfit::Uniform, 92.f);
	DLMakeHittableBody(GetMesh());
	Pistol = DLMannequin::AddPistol(this, GetMesh());
	CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Paths"))->SetGenerationRadii(4000.f, 5000.f); // walkable map around this cop

	static ConstructorHelpers::FObjectFinder<UAnimSequence> Death(TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
	DeathAnim = Death.Object;
}

void ACop::BeginPlay()
{
	Super::BeginPlay();
	DLPaint(GetMesh(), FLinearColor(0.012f, 0.018f, 0.05f), TEXT("Paint Tint")); // dark police blue
	DLMannequin::WearHead(GetMesh(), GetTypeHash(GetFName()) % 2 ? TEXT("CopA") : TEXT("CopB"));
}

void ACop::SetAsleep(bool bAsleep)
{
	if (UNavigationInvokerComponent* Paths = FindComponentByClass<UNavigationInvokerComponent>()) Paths->SetActive(!bAsleep);
	GetCharacterMovement()->SetComponentTickEnabled(!bAsleep);
	GetMesh()->SetComponentTickEnabled(!bAsleep);
	SetActorHiddenInGame(bAsleep);
}

FVector ACop::GetMuzzle() const { return DLMannequin::Muzzle(Pistol); }

void ACop::AimAt(const AActor* Target)
{
	if (IsDead()) return;
	float Pitch = 0.f;
	if (Target)
	{
		const FRotator To = (Target->GetActorLocation() - GetActorLocation()).Rotation();
		SetActorRotation(FRotator(0.f, To.Yaw, 0.f));
		Pitch = To.Pitch;
	}
	DLMannequin::SetAim(GetMesh(), Target != nullptr, Pitch);
	if (UDLFaceComponent* Face = DLMannequin::Face(GetMesh())) Face->Feel(TEXT("Angry"), Target ? 1.f : 0.f);
}

float ACop::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (IsDead()) return 0.f;
	Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	Health -= Damage;
	if (GM) GM->AddHeat(15.f);

	if (IsDead())
	{
		if (GM)
		{
			GM->AddHeat(FHeat::Max);
			GM->ShowMessage(TEXT("Officer down. Every cop in the district is looking for you now."), 4.f);
		}
		if (AController* C = GetController()) C->Destroy();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		// They go down the way they were hit (Jolt), or on the old death clip if there's no Jolt world.
		const FVector Away = Causer ? (GetActorLocation() - Causer->GetActorLocation()).GetSafeNormal2D() : -GetActorForwardVector();
		if (UDLJolt* Jolt = UDLJolt::Get(this)) Jolt->Ragdoll(GetMesh(), Away * 220.f + FVector(0.f, 0.f, 40.f));
		else GetMesh()->PlayAnimation(DeathAnim, /*bLooping*/ false);
		if (UDLFaceComponent* Face = DLMannequin::Face(GetMesh())) Face->Die();
		SetLifeSpan(8.f); // the body stays a moment
	}
	else DLMannequin::Flinch(GetMesh());
	return Damage;
}
