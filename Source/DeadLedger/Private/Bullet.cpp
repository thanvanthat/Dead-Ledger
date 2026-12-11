#include "Bullet.h"
#include "DLWalker.h"
#include "DLJolt.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ABullet::ABullet()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Tracer(TEXT("/Game/Materials/M_Tracer.M_Tracer"));
	Mesh->SetStaticMesh(Sphere.Object);
	Mesh->SetMaterial(0, Tracer.Object);
	Mesh->SetRelativeScale3D(FVector(0.9f, 0.05f, 0.05f)); // a 90 cm streak
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Mesh);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(2.f);
	Glow->SetAttenuationRadius(250.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.7f, 0.35f));
	Glow->SetCastShadows(false);
}

void ABullet::Fire(APawn* Shooter, const FVector& Muzzle, const FVector& Target, float Damage, float Range)
{
	UWorld* World = Shooter ? Shooter->GetWorld() : nullptr;
	if (!World) return;
	ADLWalker::Alarm(World, Muzzle); // people in the street run from it
	FActorSpawnParameters Params;
	Params.Owner = Shooter;
	Params.Instigator = Shooter;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FRotator Way = (Target - Muzzle).Rotation();
	if (ABullet* Burst = World->SpawnActor<ABullet>(Muzzle, Way, Params)) Burst->Flash(0.14f, 0.05f);

	ABullet* B = World->SpawnActor<ABullet>(Muzzle, Way, Params);
	if (!B) return;
	B->Damage = Damage;
	B->Left = Range;

	// A gun poked through a wall doesn't shoot through it.
	FHitResult Blocked;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(DLMuzzle), false, Shooter);
	const FVector Chest(Shooter->GetActorLocation().X, Shooter->GetActorLocation().Y, Muzzle.Z);
	if (World->LineTraceSingleByChannel(Blocked, Chest, Muzzle, ECC_Visibility, Query)) B->Hit(Blocked);
}

void ABullet::Flash(float Size, float Seconds)
{
	SetActorTickEnabled(false);
	Mesh->SetWorldScale3D(FVector(Size));
	Glow->SetIntensity(4.f);
	Glow->SetAttenuationRadius(500.f);
	SetLifeSpan(Seconds);
}

void ABullet::Hit(const FHitResult& What)
{
	APawn* Shooter = GetInstigator();
	AActor* Victim = What.GetActor();
	// Only the detective's bullets count against everyone; a cop's stray shot hurts nobody but the detective.
	const bool bCounts = Shooter && Victim && (Shooter->IsPlayerControlled() || Victim == UGameplayStatics::GetPlayerPawn(this, 0));
	SetActorLocation(What.ImpactPoint + What.ImpactNormal * 4.f);
	Flash(0.1f, 0.08f); // the spark; before the damage, which may end the case
	// A bin or barrels takes the hit and moves (Jolt). Harder than a real .38 would, so you see it.
	if (UDLJolt* Jolt = UDLJolt::Get(this)) Jolt->Shove(What.GetComponent(), What.Item, What.ImpactPoint, GetActorForwardVector() * 3000.f);
	if (bCounts)
	{
		UGameplayStatics::ApplyPointDamage(Victim, Damage, GetActorForwardVector(), What, Shooter->GetController(), Shooter, UDamageType::StaticClass());
	}
}

void ABullet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Step = FMath::Min(Speed * DeltaSeconds, Left);
	const FVector From = GetActorLocation(), To = From + GetActorForwardVector() * Step;
	FHitResult What;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(DLBullet), false, GetInstigator()); // swept, so it can't skip through a wall
	if (GetWorld()->LineTraceSingleByChannel(What, From, To, ECC_Visibility, Query))
	{
		Hit(What);
		return;
	}
	SetActorLocation(To);
	Left -= Step;
	if (Left <= 0.f) Destroy();
}
