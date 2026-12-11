#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DLCharacter.generated.h"

class AInteractable;
class UAnimSequence;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

// The detective. Third-person, over-the-shoulder, one revolver.
UCLASS()
class DEADLEDGER_API ADLCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADLCharacter();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detective")
	float Health = 100.f;

	UPROPERTY(EditAnywhere, Category = "Detective")
	float WalkSpeed = 350.f;

	UPROPERTY(EditAnywhere, Category = "Detective")
	float SprintSpeed = 650.f;

	UPROPERTY(EditAnywhere, Category = "Detective")
	float InteractRange = 250.f;

	UPROPERTY(EditAnywhere, Category = "Gun")
	float GunDamage = 40.f;

	UPROPERTY(EditAnywhere, Category = "Gun")
	float GunRange = 6000.f;

	UPROPERTY(EditAnywhere, Category = "Gun")
	float GunHeat = 30.f;

	AInteractable* GetFocus() const { return Focus.Get(); }

	// Driving: the detective rides hidden in the car and his move keys steer it.
	void EnterCar(class ADLCar* Into);
	void LeaveCar();
	class ADLCar* GetCar() const { return Car.Get(); }
	// Shake the camera (a crash): Amount 0..1 adds up and dies away in about a second.
	void Jolt(float Amount) { Trauma = FMath::Min(1.f, Trauma + Amount); }

	// The M1911. Loose rounds are in the game mode's satchel.
	static constexpr int32 MagazineSize = 7;
	int32 Magazine = MagazineSize;
	bool IsArmed() const { return bArmed; }
	bool IsAiming() const { return bAiming; }
	void SetArmed(bool bNow);

	void ToggleTorch();
	void UseLens();                     // for a few seconds, everything that matters shows itself
	float LensLeft() const;
	void Boost(float Seconds);          // coffee
	void Consume();                     // the drinking / bandaging motion
	void Speak(float Seconds);    // the detective's side of a conversation

	// Body and coat from Customize (UDLSettings). Called at Begin Play and when the player changes them.
	void ApplyLook();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

	UPROPERTY(VisibleAnywhere, Category = "Detective")
	TObjectPtr<UStaticMeshComponent> Pistol;

	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimSequence> DeathAnim;

	UPROPERTY(EditAnywhere, Category = "Look")
	TObjectPtr<USkeletalMesh> BroadBody;

	UPROPERTY(EditAnywhere, Category = "Look")
	TObjectPtr<USkeletalMesh> SlimBody;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> Boom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Detective")
	TObjectPtr<class USpotLightComponent> Torch;

private:
	// Input is built in code so the project runs with zero assets.
	// ponytail: swap for IA_/IMC_ assets when designers need to edit bindings or add a rebind menu.
	void BuildInput();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void SprintOn();
	void SprintOff();
	void AimOn();
	void AimOff();
	void Interact();
	void Arrest();
	void Fire();
	void Reload();
	void FinishReload();
	void Use(FName Item);
	bool IsBusy() const; // the item wheel is open
	void Shot(); // the bullet itself, once the arm is up
	bool IsGunUp() const;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> SprintAction;
	UPROPERTY() TObjectPtr<UInputAction> AimAction;
	UPROPERTY() TObjectPtr<UInputAction> FireAction;
	UPROPERTY() TObjectPtr<UInputAction> InteractAction;
	UPROPERTY() TObjectPtr<UInputAction> ArrestAction;
	UPROPERTY() TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY() TObjectPtr<UInputAction> TorchAction;
	UPROPERTY() TObjectPtr<UInputAction> LensAction;
	UPROPERTY() TObjectPtr<UInputAction> HealAction;

	TWeakObjectPtr<AInteractable> Focus;
	TWeakObjectPtr<class ADLCar> Car;
	// Getting in: walk to the door, open it, sit in and pull it shut. Getting out: the same, the other way round.
	enum class ECarStep : uint8 { None, ToDoor, Opening, Sitting, Driving, GettingOut };
	ECarStep CarStep = ECarStep::None;
	float CarStepTime = 0.f;
	int32 CarDoor = 0;                       // which door: 0 the driver's, 1 the right
	FTransform CarFrom;                      // where he was, in the car's cabin, when this step began
	void CarTick(class ADLCar* Into, float DeltaSeconds);
	void Seated(bool bOn);
	bool bAiming = false;
	bool bSprinting = false;
	bool bArmed = true;
	float LensUntil = -100.f, LensAgainAt = 0.f, BoostUntil = 0.f;
	FTimerHandle ReloadTimer;
	float NextFireTime = 0.f;
	float FaceShotUntil = 0.f;
	float GunUpFor = 0.f;                     // how long the arm has been coming up
	static constexpr float RaiseTime = 0.12f; // a touch longer than UDLAnimInstance takes to raise it
	FTimerHandle ShotTimer;
	float Stride = 0.f; // footsteps
	float Trauma = 0.f; // camera shake, 0..1
};
