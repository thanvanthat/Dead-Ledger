#include "DLCharacter.h"
#include "Bullet.h"
#include "DLAudio.h"
#include "DLCar.h"
#include "DLAnimInstance.h"
#include "DLGameMode.h"
#include "DLHUD.h"
#include "DLSettings.h"
#include "DLMannequin.h"
#include "DLStyle.h"
#include "Animation/AnimSequence.h"
#include "Clue.h"
#include "Interactable.h"
#include "RadioReceiver.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationInvokerComponent.h"
#include "UObject/ConstructorHelpers.h"

ADLCharacter::ADLCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 92.f);

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	DLMannequin::SetupBody(GetMesh(), DLMannequin::EOutfit::CoatBroad, 92.f);
	BroadBody = DLMannequin::BodyMesh(DLMannequin::EOutfit::CoatBroad);
	SlimBody = DLMannequin::BodyMesh(DLMannequin::EOutfit::CoatSlim);
	DLMakeHittableBody(GetMesh());
	Pistol = DLMannequin::AddPistol(this, GetMesh());

	static ConstructorHelpers::FObjectFinder<UAnimSequence> Death(TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01"));
	DeathAnim = Death.Object;

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(GetCapsuleComponent());
	Boom->TargetArmLength = 350.f;
	Boom->SocketOffset = FVector(0.f, 60.f, 70.f); // over the right shoulder
	Boom->bUsePawnControlRotation = true;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 12.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);

	Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(Camera);
	Torch->SetRelativeLocation(FVector(390.f, -30.f, -50.f)); // just past the detective, so it never lights their own back
	Torch->SetIntensityUnits(ELightUnits::Candelas);
	Torch->SetIntensity(160.f);
	Torch->SetAttenuationRadius(2600.f);
	Torch->SetInnerConeAngle(9.f);
	Torch->SetOuterConeAngle(24.f);
	Torch->SetLightColor(FLinearColor(1.f, 0.92f, 0.78f));
	Torch->SetCastShadows(false);
	Torch->SetVisibility(false);

	CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Paths"))->SetGenerationRadii(3000.f, 4500.f); // so cops can path to you
}

void ADLCharacter::BeginPlay()
{
	Super::BeginPlay();
	DLMannequin::WearHead(GetMesh(), TEXT("Detective"));
	ApplyLook();
}

void ADLCharacter::ApplyLook()
{
	const UDLSettings& Set = UDLSettings::Get();
	USkeletalMesh* Body = Set.Options.BodyType == 1 ? SlimBody : BroadBody;
	if (Body && GetMesh()->GetSkeletalMeshAsset() != Body)
	{
		GetMesh()->SetSkeletalMeshAsset(Body);
		if (FindObjectFast<USkeletalMeshComponent>(this, TEXT("MetaHumanFace"))) GetMesh()->HideBoneByName(TEXT("head"), PBO_None); // still wearing a MetaHuman face
	}
	DLPaint(GetMesh(), Set.CoatTint(), TEXT("Paint Tint"));
}

// ---------------------------------------------------------------- input

static UInputAction* MakeAction(UObject* Outer, EInputActionValueType Type)
{
	UInputAction* Action = NewObject<UInputAction>(Outer);
	Action->ValueType = Type;
	return Action;
}

void ADLCharacter::BuildInput()
{
	Mapping = NewObject<UInputMappingContext>(this);
	MoveAction = MakeAction(this, EInputActionValueType::Axis2D);
	LookAction = MakeAction(this, EInputActionValueType::Axis2D);
	JumpAction = MakeAction(this, EInputActionValueType::Boolean);
	SprintAction = MakeAction(this, EInputActionValueType::Boolean);
	AimAction = MakeAction(this, EInputActionValueType::Boolean);
	FireAction = MakeAction(this, EInputActionValueType::Boolean);
	InteractAction = MakeAction(this, EInputActionValueType::Boolean);
	ArrestAction = MakeAction(this, EInputActionValueType::Boolean);
	ReloadAction = MakeAction(this, EInputActionValueType::Boolean);
	TorchAction = MakeAction(this, EInputActionValueType::Boolean);
	LensAction = MakeAction(this, EInputActionValueType::Boolean);
	HealAction = MakeAction(this, EInputActionValueType::Boolean);

	auto Swizzle = [this] { return NewObject<UInputModifierSwizzleAxis>(this); }; // X -> Y
	auto Negate = [this](bool bX, bool bY)
	{
		UInputModifierNegate* N = NewObject<UInputModifierNegate>(this);
		N->bX = bX; N->bY = bY; N->bZ = false;
		return N;
	};
	auto DeadZone = [this] { return NewObject<UInputModifierDeadZone>(this); };

	// WASD into one Axis2D action: W/S drive Y via swizzle, S and A negate.
	Mapping->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = Mapping->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(Negate(true, true));
	}
	Mapping->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate(true, true));
	Mapping->MapKey(MoveAction, EKeys::D);
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(DeadZone());

	Mapping->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(Negate(false, true));
	{
		FEnhancedActionKeyMapping& Stick = Mapping->MapKey(LookAction, EKeys::Gamepad_Right2D);
		Stick.Modifiers.Add(DeadZone());
		Stick.Modifiers.Add(Negate(false, true));
		UInputModifierScalar* Speed = NewObject<UInputModifierScalar>(this); // full stick: 175 degrees a second sideways, 110 up and down
		Speed->Scalar = FVector(70.f, 44.f, 1.f);
		Stick.Modifiers.Add(Speed);
		Stick.Modifiers.Add(NewObject<UInputModifierScaleByDeltaTime>(this)); // the same at any frame rate
	}

	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(SprintAction, EKeys::LeftShift);
	Mapping->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	Mapping->MapKey(AimAction, EKeys::RightMouseButton);
	Mapping->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);
	Mapping->MapKey(FireAction, EKeys::LeftMouseButton);
	Mapping->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	Mapping->MapKey(InteractAction, EKeys::E);
	Mapping->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
	Mapping->MapKey(ArrestAction, EKeys::F);
	Mapping->MapKey(ArrestAction, EKeys::Gamepad_FaceButton_Top);
	Mapping->MapKey(ReloadAction, EKeys::R);
	Mapping->MapKey(ReloadAction, EKeys::Gamepad_RightShoulder);
	Mapping->MapKey(TorchAction, EKeys::L);
	Mapping->MapKey(TorchAction, EKeys::Gamepad_DPad_Down);
	Mapping->MapKey(LensAction, EKeys::V);
	Mapping->MapKey(LensAction, EKeys::Gamepad_DPad_Up);
	Mapping->MapKey(HealAction, EKeys::H);
	Mapping->MapKey(HealAction, EKeys::Gamepad_DPad_Left);
}

void ADLCharacter::PawnClientRestart()
{
	if (!Mapping) BuildInput(); // Super calls SetupPlayerInputComponent, which needs the actions
	Super::PawnClientRestart();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
			if (auto* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
				Subsystem->AddMappingContext(Mapping, 0);
}

void ADLCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!Mapping) BuildInput();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC) return;
	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADLCharacter::Move);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADLCharacter::Look);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ADLCharacter::SprintOn);
	EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ADLCharacter::SprintOff);
	EIC->BindAction(AimAction, ETriggerEvent::Started, this, &ADLCharacter::AimOn);
	EIC->BindAction(AimAction, ETriggerEvent::Completed, this, &ADLCharacter::AimOff);
	EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ADLCharacter::Fire);
	EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ADLCharacter::Interact);
	EIC->BindAction(ArrestAction, ETriggerEvent::Started, this, &ADLCharacter::Arrest);
	EIC->BindAction(ReloadAction, ETriggerEvent::Started, this, &ADLCharacter::Reload);
	EIC->BindAction(TorchAction, ETriggerEvent::Started, this, &ADLCharacter::Use, FName(TEXT("lantern")));
	EIC->BindAction(LensAction, ETriggerEvent::Started, this, &ADLCharacter::Use, FName(TEXT("lens")));
	EIC->BindAction(HealAction, ETriggerEvent::Started, this, &ADLCharacter::Use, FName(TEXT("bandage")));
}

void ADLCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (ADLCar* Driving = Car.Get()) { if (CarStep == ECarStep::Driving) Driving->Steer(Axis.Y, Axis.X); return; } // getting in or out: hands busy
	if (!Controller) return;
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void ADLCharacter::Look(const FInputActionValue& Value)
{
	if (IsBusy()) return; // the mouse is choosing on the wheel
	const FVector2D Axis = Value.Get<FVector2D>();
	const FDLOptions& O = UDLSettings::Get().Options;
	AddControllerYawInput(Axis.X * O.LookSensitivity);
	AddControllerPitchInput(Axis.Y * O.LookSensitivity * (O.bInvertY ? -1.f : 1.f));
}

void ADLCharacter::SprintOn()  { bSprinting = true; }
void ADLCharacter::SprintOff() { bSprinting = false; }

void ADLCharacter::AimOn()
{
	if (IsBusy() || Car.IsValid()) return;
	SetArmed(true);
	bAiming = true;
	Boom->TargetArmLength = 160.f;
}

void ADLCharacter::AimOff()
{
	bAiming = false;
	Boom->TargetArmLength = 350.f;
}

// ---------------------------------------------------------------- case work

void ADLCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Aiming (and just after a shot) the gun is up and the body follows the camera and strafes; otherwise it
	// faces where it walks.
	const bool bFaceCamera = IsGunUp();
	DLMannequin::SetAim(GetMesh(), bFaceCamera, GetControlRotation().Pitch); // pistol up, spine follows the camera
	GunUpFor = bFaceCamera ? GunUpFor + DeltaSeconds : 0.f;

	bUseControllerRotationYaw = bFaceCamera;
	GetCharacterMovement()->bOrientRotationToMovement = !bFaceCamera;
	GetCharacterMovement()->MaxWalkSpeed = bAiming ? WalkSpeed * 0.6f : bSprinting ? SprintSpeed * (GetWorld()->GetTimeSeconds() < BoostUntil ? 1.3f : 1.f) : WalkSpeed;

	// Player settings that live on the camera; cheap enough to apply every frame.
	const FDLOptions& O = UDLSettings::Get().Options;
	Camera->SetFieldOfView(bAiming ? O.FieldOfView - 15.f : O.FieldOfView);
	Camera->PostProcessSettings.bOverride_FilmGrainIntensity = !O.bFilmGrain;
	Camera->PostProcessSettings.FilmGrainIntensity = 0.f;
	const float Lens = FMath::Clamp(FMath::Min(LensLeft(), 8.f - LensLeft()) * 3.f, 0.f, 1.f); // the world goes grey round the edges
	Camera->PostProcessSettings.bOverride_ColorSaturation = Camera->PostProcessSettings.bOverride_VignetteIntensity = Lens > 0.f;
	Camera->PostProcessSettings.ColorSaturation = FVector4(1.f, 1.f, 1.f, 1.f - 0.75f * Lens);
	Camera->PostProcessSettings.VignetteIntensity = 0.4f + 0.9f * Lens;
	// Shake: smooth noise, scaled by trauma squared so a knock is a shiver and a smash is a jolt.
	Trauma = FMath::Max(0.f, Trauma - DeltaSeconds * 1.2f);
	const float Shake = Trauma * Trauma, Clock = GetWorld()->GetTimeSeconds() * 24.f;
	Camera->SetRelativeRotation(FRotator(FMath::PerlinNoise1D(Clock) * 5.f, FMath::PerlinNoise1D(Clock + 37.f) * 5.f, FMath::PerlinNoise1D(Clock + 71.f) * 7.f) * Shake);
	if (ADLCar* Driving = Car.Get())
	{
		Focus = nullptr;
		CarTick(Driving, DeltaSeconds);
		return;
	}
	if (CarStep != ECarStep::None) { Seated(false); CarStep = ECarStep::None; } // the car went away under him
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Footsteps(this, Stride, DeltaSeconds);

	// ponytail: linear scan over interactables, fine for dozens; use an overlap sphere for hundreds.
	Focus = nullptr;
	float Best = InteractRange;
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		if (It->IsHidden()) continue; // off on a walk (a tail)
		const float Dist = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (Dist < Best) { Best = Dist; Focus = *It; }
	}

	// Patch yourself up while the police aren't after you.
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (GM && !GM->Heat.IsWanted() && Health > 0.f)
	{
		Health = FMath::Min(100.f, Health + 4.f * DeltaSeconds);
	}
}

void ADLCharacter::Interact()
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (GM && GM->IsPlaying() && Car.IsValid()) { LeaveCar(); return; }
	if (!GM || !GM->IsPlaying() || !Focus.IsValid()) return;
	if (Focus->IsA<AClue>()) DLMannequin::Act(GetMesh(), &FDLActionClips::PickUp, false);
	else if (Focus->IsA<ARadioReceiver>()) DLMannequin::Act(GetMesh(), &FDLActionClips::Interact, false);
	Focus->Interact(this, false); // a clue destroys itself here
}

void ADLCharacter::Arrest()
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (GM && GM->IsPlaying() && Focus.IsValid()) Focus->Interact(this, true);
}

void ADLCharacter::Fire()
{
	if (Car.IsValid()) return; // both hands on the wheel
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!GM || !GM->IsPlaying() || IsBusy() || Now < NextFireTime || GetWorldTimerManager().IsTimerActive(ReloadTimer)) return;
	NextFireTime = Now + 0.35f;
	if (!bArmed) { SetArmed(true); return; }
	if (Magazine == 0) { Reload(); return; }
	--Magazine;
	GM->AddHeat(GunHeat); // gunfire draws attention

	// Turn to face the shot and keep facing it a moment.
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	SetActorRotation(Yaw);
	FaceShotUntil = Now + 0.8f;

	// The bullet waits until the arm is up, so it always leaves the gun.
	const float Wait = RaiseTime - GunUpFor;
	if (Wait <= 0.f) Shot();
	else GetWorldTimerManager().SetTimer(ShotTimer, this, &ADLCharacter::Shot, Wait);
}

void ADLCharacter::Reload()
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !GM->IsPlaying() || IsBusy() || Magazine == MagazineSize || GetWorldTimerManager().IsTimerActive(ReloadTimer)) return;
	if (GM->Satchel.Num(TEXT("rounds")) == 0)
	{
		GM->ShowMessage(TEXT("No rounds left."), 2.f);
		return;
	}
	SetArmed(true);
	DLMannequin::Act(GetMesh(), &FDLActionClips::Reload, /*bUpperBody*/ true, 1.4f);
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &ADLCharacter::FinishReload, 1.4f);
}

void ADLCharacter::FinishReload()
{
	if (ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>(); GM && Health > 0.f) GM->Satchel.Reload(Magazine, MagazineSize, TEXT("rounds"));
}

void ADLCharacter::Use(FName Item)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (GM && !IsBusy()) GM->UseItem(Item);
}

bool ADLCharacter::IsBusy() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const ADLHUD* Hud = PC ? PC->GetHUD<ADLHUD>() : nullptr;
	return Hud && Hud->IsWheelOpen();
}

void ADLCharacter::SetArmed(bool bNow)
{
	bArmed = bNow;
	Pistol->SetVisibility(bNow);
	if (!bNow) FaceShotUntil = 0.f;
}

void ADLCharacter::ToggleTorch()
{
	Torch->ToggleVisibility();
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Ui(TEXT("UI_Type"));
}

void ADLCharacter::UseLens()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < LensAgainAt) return;
	LensUntil = Now + 8.f;
	LensAgainAt = Now + 10.f;
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Ui(TEXT("SFX_Record"), 0.6f);
}

float ADLCharacter::LensLeft() const { return FMath::Max(0.f, LensUntil - GetWorld()->GetTimeSeconds()); }

void ADLCharacter::Boost(float Seconds) { BoostUntil = GetWorld()->GetTimeSeconds() + Seconds; }

void ADLCharacter::Consume() { DLMannequin::Act(GetMesh(), &FDLActionClips::Consume, /*bUpperBody*/ true); }

void ADLCharacter::Speak(float Seconds)
{
	DLMannequin::Act(GetMesh(), &FDLActionClips::Talk, /*bUpperBody*/ false, Seconds + 0.5f);
	if (UDLFaceComponent* Face = DLMannequin::Face(GetMesh())) Face->Talk(Seconds);
}

bool ADLCharacter::IsGunUp() const
{
	return (bArmed && bAiming) || GetWorld()->GetTimeSeconds() < FaceShotUntil;
}

void ADLCharacter::Shot()
{
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !GM->IsPlaying() || Health <= 0.f) return; // shot, or the case ended, while the arm came up

	// What the crosshair is on. Starts level with the detective, so nothing behind them gets in the way.
	const FVector Dir = Camera->GetForwardVector();
	const FVector Start = Camera->GetComponentLocation() + Dir * FMath::Max(0.f, (GetActorLocation() - Camera->GetComponentLocation()) | Dir);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DLFire), false, this);
	const FVector End = Start + Dir * GunRange;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);

	const FVector Muzzle = DLMannequin::Muzzle(Pistol);
	ABullet::Fire(this, Muzzle, bHit ? Hit.ImpactPoint : End, GunDamage, GunRange);
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Sfx(TEXT("SFX_Gunshot"), Muzzle, 1.f, /*bFar*/ true);
	DLMannequin::Shoot(GetMesh());
}

float ADLCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	if (Health <= 0.f) return 0.f; // already down
	Health -= Damage;
	if (Health <= 0.f)
	{
		GetCharacterMovement()->DisableMovement();
		GetMesh()->PlayAnimation(DeathAnim, /*bLooping*/ false);
		if (UDLFaceComponent* Face = DLMannequin::Face(GetMesh())) Face->Die();
		if (ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>())
		{
			GM->EndCase(false, TEXT("You were gunned down in the street.\nThe Auditor closes your account without lifting a pen."));
		}
	}
	else DLMannequin::Flinch(GetMesh());
	return Damage;
}

// ---------------------------------------------------------------- the car

void ADLCharacter::EnterCar(ADLCar* Into)
{
	if (!Into || Car.IsValid() || Health <= 0.f) return;
	AimOff();
	SetArmed(false); // both hands for the door and the wheel; aiming takes the gun out again
	Car = Into;
	CarDoor = Into->DoorSide();
	CarStepTime = 0.f;
	CarStep = ECarStep::ToDoor;
	if (CarDoor == INDEX_NONE) // boxed in on both sides: in he gets, the quick way
	{
		CarDoor = 0;
		Seated(true);
		CarStep = ECarStep::Sitting;
	}
}

void ADLCharacter::LeaveCar()
{
	ADLCar* From = Car.Get();
	if (!From || CarStep != ECarStep::Driving) return;
	From->SetDriven(false);
	const int32 Side = From->DoorSide();
	if (Side == INDEX_NONE) // boxed in: out through the roof, as before
	{
		Seated(false);
		SetActorLocation(From->GetActorLocation() + FVector(0.f, 0.f, 260.f), false, nullptr, ETeleportType::TeleportPhysics);
		Boom->TargetArmLength = 350.f;
		Car = nullptr;
		CarStep = ECarStep::None;
		return;
	}
	CarDoor = Side;
	CarStep = ECarStep::GettingOut;
	CarStepTime = 0.f;
	From->SetDoor(CarDoor, true);
}

void ADLCharacter::Seated(bool bOn)
{
	UDLAnimInstance* Anim = Cast<UDLAnimInstance>(GetMesh()->GetAnimInstance());
	if (bOn)
	{
		SetActorEnableCollision(false); // also keeps him out of Jolt, which would otherwise feel him inside his own car
		GetCharacterMovement()->DisableMovement();
		AttachToComponent(Car->Cabin(), FAttachmentTransformRules::KeepWorldTransform);
		CarFrom = GetRootComponent()->GetRelativeTransform();
		if (Anim) Anim->Play(Anim->Actions.Drive, false, 1.e6f); // sits, and stays sat
		return;
	}
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (Anim) Anim->Stop();
}

void ADLCharacter::CarTick(ADLCar* Into, float DeltaSeconds)
{
	CarStepTime += DeltaSeconds;
	const float T = CarStepTime;
	const FTransform Spot = Into->DoorSpot(CarDoor);
	// Where he stands by the door, on whatever is there (the kerb is 12 cm up), capsule 92 cm above it; in the cabin's frame.
	auto Standing = [&](float Yaw)
	{
		FVector At = Spot.GetLocation();
		FHitResult Hit;
		const FCollisionQueryParams Q(SCENE_QUERY_STAT(DLCarStep), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.f, 0.f, 150.f), At - FVector(0.f, 0.f, 100.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) At = Hit.ImpactPoint;
		return FTransform(FRotator(0.f, Yaw, 0.f), At + FVector(0.f, 0.f, 92.f)).GetRelativeTransform(Into->Cabin()->GetComponentTransform());
	};
	const FTransform Seat(FRotator::ZeroRotator, DLVintage::Seat + FVector(0.f, 0.f, 92.f));
	auto Slide = [this](const FTransform& From, const FTransform& To, float Alpha)
	{
		const float A = FMath::SmoothStep(0.f, 1.f, Alpha);
		GetRootComponent()->SetRelativeLocationAndRotation(FMath::Lerp(From.GetLocation(), To.GetLocation(), A), FQuat::Slerp(From.GetRotation(), To.GetRotation(), A));
	};

	switch (CarStep)
	{
	case ECarStep::ToDoor: // walk round to the door (or, after a few seconds, reach from where he is)
	{
		const FVector To = Spot.GetLocation() - GetActorLocation();
		if (To.Size2D() > 30.f && T < 3.f) { AddMovementInput(To.GetSafeNormal2D()); return; }
		SetActorRotation(Spot.Rotator());
		Into->SetDoor(CarDoor, true);
		DLMannequin::Act(GetMesh(), &FDLActionClips::Interact, true);
		CarStep = ECarStep::Opening;
		CarStepTime = 0.f;
		return;
	}
	case ECarStep::Opening:
		if (T < 0.5f) return;
		Seated(true);
		CarStep = ECarStep::Sitting;
		CarStepTime = 0.f;
		return;
	case ECarStep::Sitting: // in through the door and down onto the bench, then pull it shut
		Slide(CarFrom, Seat, T / 0.9f);
		if (T > 0.55f) Into->SetDoor(CarDoor, false);
		if (T < 0.9f) return;
		CarStep = ECarStep::Driving;
		Into->SetDriven(true);
		Boom->TargetArmLength = 720.f;
		if (AController* C = GetController()) C->SetControlRotation(FRotator(-12.f, Into->GetActorRotation().Yaw, 0.f)); // start behind it
		if (ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>()) GM->ShowMessage(TEXT("W and S drive and brake, A and D steer. E gets out."), 5.f);
		return;
	case ECarStep::Driving:
		// Let the camera swing round behind the car as it picks up speed.
		if (AController* C = GetController(); C && FMath::Abs(Into->GetSpeed()) > 300.f)
		{
			const FRotator Want(C->GetControlRotation().Pitch, Into->GetActorRotation().Yaw + (Into->GetSpeed() < 0.f ? 180.f : 0.f), 0.f);
			C->SetControlRotation(FMath::RInterpTo(C->GetControlRotation(), Want, DeltaSeconds, 1.6f));
		}
		return;
	case ECarStep::GettingOut: // the door swings open, he slides out and stands, it shuts behind him
	{
		if (T < 0.4f) return;
		UDLAnimInstance* Anim = Cast<UDLAnimInstance>(GetMesh()->GetAnimInstance());
		if (Anim && Anim->Action == Anim->Actions.Drive) Anim->Stop();
		Slide(Seat, Standing(Spot.Rotator().Yaw + 180.f), (T - 0.4f) / 0.9f);
		if (T < 1.3f) return;
		Seated(false);
		Into->SetDoor(CarDoor, false);
		Boom->TargetArmLength = 350.f;
		Car = nullptr;
		CarStep = ECarStep::None;
		return;
	}
	default:
		return;
	}
}
