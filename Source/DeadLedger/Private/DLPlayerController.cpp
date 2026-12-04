#include "DLPlayerController.h"
#include "DLHUD.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"

ADLPlayerController::ADLPlayerController()
{
	// Keep the camera and input alive while paused (the customize preview, menu navigation).
	bShouldPerformFullTickWhenPaused = true;
	// The game mode picks the view: title orbit, opening, then the detective.
	bAutoManageActiveCameraTarget = false;
}

void ADLPlayerController::Map(EDLMenuInput In, UInputMappingContext* Context, std::initializer_list<FKey> Keys)
{
	UInputAction* Action = NewObject<UInputAction>(this);
	Action->ValueType = EInputActionValueType::Boolean;
	Action->bTriggerWhenPaused = true;
	for (const FKey& Key : Keys) Context->MapKey(Action, Key);
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EIC->BindAction(Action, ETriggerEvent::Started, this, &ADLPlayerController::OnInput, In);
	}
}

void ADLPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	SystemMap = NewObject<UInputMappingContext>(this);
	MenuMap = NewObject<UInputMappingContext>(this);

	// Esc stops Play-In-Editor, so P also pauses there.
	Map(EDLMenuInput::Pause, SystemMap, { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right });
	Map(EDLMenuInput::Map, SystemMap, { EKeys::M, EKeys::Gamepad_Special_Left });
	Map(EDLMenuInput::Satchel, SystemMap, { EKeys::I, EKeys::Gamepad_DPad_Right });

	Map(EDLMenuInput::Up, MenuMap, { EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
	Map(EDLMenuInput::Down, MenuMap, { EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down });
	Map(EDLMenuInput::Left, MenuMap, { EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left });
	Map(EDLMenuInput::Right, MenuMap, { EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right });
	Map(EDLMenuInput::Accept, MenuMap, { EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	// No Escape here: Pause (SystemMap) already closes or pops the menu. Bound to both, one press
	// closed the menu through Back and reopened it through Pause.
	Map(EDLMenuInput::Back, MenuMap, { EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right });
	Map(EDLMenuInput::TabPrev, MenuMap, { EKeys::Q, EKeys::Gamepad_LeftShoulder });
	Map(EDLMenuInput::TabNext, MenuMap, { EKeys::E, EKeys::Gamepad_RightShoulder });
	Map(EDLMenuInput::Click, MenuMap, { EKeys::LeftMouseButton });
	Map(EDLMenuInput::ZoomIn, MenuMap, { EKeys::MouseScrollUp, EKeys::Equals, EKeys::Gamepad_RightTrigger });
	Map(EDLMenuInput::ZoomOut, MenuMap, { EKeys::MouseScrollDown, EKeys::Hyphen, EKeys::Gamepad_LeftTrigger });
}

void ADLPlayerController::BeginPlay()
{
	Super::BeginPlay();
	auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (Input && SystemMap) Input->AddMappingContext(SystemMap, 5);
}

void ADLPlayerController::OnInput(EDLMenuInput In)
{
	if (ADLHUD* Hud = GetHUD<ADLHUD>()) Hud->MenuInput(In);
}

void ADLPlayerController::PlayerTick(float DeltaSeconds)
{
	Super::PlayerTick(DeltaSeconds);
	const ADLHUD* Hud = GetHUD<ADLHUD>();

	// After the menu (or the opening) closes, keep swallowing its keys until they are released, so the
	// click on Resume or Skip doesn't also fire the gun. The minimum time is there because changing the
	// input mode flushes key state, which makes a held button look released.
	bool bMenu = Hud && Hud->WantsMenuInput();
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (bMenu) MenuKeysUntil = Now + 0.3f;
	else if (bMenuMode)
	{
		bMenu = Now < MenuKeysUntil;
		// The keys that also fire, jump or talk.
		for (const FKey& Key : { EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::E, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Left }) bMenu |= IsInputKeyDown(Key);
	}
	if (bMenu != bMenuMode)
	{
		bMenuMode = bMenu;
		if (auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			if (bMenu) Input->AddMappingContext(MenuMap, 10);
			else Input->RemoveMappingContext(MenuMap);
		}
	}

	const bool bCursor = Hud && Hud->IsMenuOpen();
	if (bCursor != bShowMouseCursor)
	{
		SetShowMouseCursor(bCursor);
		if (bCursor)
		{
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			SetInputMode(Mode);
		}
		else
		{
			SetInputMode(FInputModeGameOnly());
		}
	}
}
