// Menus for ADLHUD: title, pause (case file / map / settings / customize), options, confirm.
#include "DLHUD.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLIntro.h"
#include "DLPlayerController.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Kismet/KismetSystemLibrary.h"

using namespace DLUI;

static void UiSound(const UObject* Context, const TCHAR* Name)
{
	if (UDLAudio* Audio = UDLAudio::Get(Context)) Audio->Ui(Name);
}

// ---------------------------------------------------------------- the stack

TArray<FString> ADLHUD::Tabs(EScreen Screen) const
{
	switch (Screen)
	{
	case EScreen::Options: return { TEXT("SETTINGS"), TEXT("CUSTOMIZE") };
	case EScreen::Pause:   return { TEXT("CASE FILE"), TEXT("MAP"), TEXT("SATCHEL"), TEXT("SETTINGS"), TEXT("CUSTOMIZE") };
	default:               return {};
	}
}

FString ADLHUD::TabName() const
{
	if (Stack.IsEmpty()) return FString();
	const TArray<FString> List = Tabs(Stack.Last().Screen);
	return List.IsValidIndex(Stack.Last().Tab) ? List[Stack.Last().Tab] : FString();
}

void ADLHUD::Push(EScreen Screen, int32 Tab)
{
	Stack.Add({ Screen, Tab, 0 });
	Scroll = 0.f;
	Rebuild();
}

void ADLHUD::Pop()
{
	if (Stack.IsEmpty()) return;
	const EScreen Was = Stack.Pop().Screen;
	UDLSettings::Get().SaveSettings();
	if ((Was == EScreen::Pause || Was == EScreen::Cabs) && PlayerOwner) PlayerOwner->SetPause(false);
	Scroll = 0.f;
	if (!Stack.IsEmpty()) Rebuild(); // the screen below gets its tab and focus back
}

void ADLHUD::OpenPause(int32 Tab)
{
	if (PlayerOwner) PlayerOwner->SetPause(true);
	OpenedAt = FPlatformTime::Seconds();
	MapZoom = 0.f;
	bDecoding = false;
	Board = NAME_None;
	SatchelNote.Reset();
	Push(EScreen::Pause, Tab);
	UiSound(this, TEXT("UI_Accept"));
}

void ADLHUD::CloseAll()
{
	const bool bPaused = Stack.ContainsByPredicate([](const FEntry& E) { return E.Screen == EScreen::Pause || E.Screen == EScreen::Cabs; });
	Stack.Reset();
	Rows.Reset();
	UDLSettings::Get().SaveSettings();
	if (bPaused && PlayerOwner) PlayerOwner->SetPause(false);
}

void ADLHUD::OpenCabs(const FString& From)
{
	CabFrom = From;
	MapZoom = 0.f;
	if (PlayerOwner) PlayerOwner->SetPause(true);
	Push(EScreen::Cabs);
	UiSound(this, TEXT("UI_Accept"));
}

void ADLHUD::Confirm(const FString& Question, TFunction<void()> Yes)
{
	ConfirmText = Question;
	ConfirmYes = MoveTemp(Yes);
	Push(EScreen::Confirm);
	Top().Focus = 1; // default to "No": the safe answer
}

// ---------------------------------------------------------------- rows

void ADLHUD::Rebuild()
{
	Rows.Reset();
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	auto Button = [this](const TCHAR* Label, TFunction<void()> Press)
	{
		FRow& R = Rows.AddDefaulted_GetRef();
		R.Label = Label;
		R.Press = MoveTemp(Press);
	};
	auto Quit = [this] { UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false); };

	const FString Tab = TabName();
	switch (Top().Screen)
	{
	case EScreen::Title:
		if (ADLGameMode::HasSave())
		{
			Button(TEXT("Continue"), [this, GM] { CloseAll(); if (GM) GM->Reload(TEXT("continue")); });
			Button(TEXT("New case"), [this, GM] { Confirm(TEXT("Begin again? The night you saved is thrown away."), [this, GM] { CloseAll(); if (GM) GM->StartNight(); }); });
		}
		else Button(TEXT("Begin the case"), [this, GM] { CloseAll(); if (GM) GM->StartNight(); });
		Button(TEXT("Settings"), [this] { Push(EScreen::Options, 0); });
		Button(TEXT("Customize"), [this] { Push(EScreen::Options, 1); });
		Button(TEXT("Quit"), [this, Quit] { Confirm(TEXT("Leave Saltreach?"), Quit); });
		break;
	case EScreen::Cabs:
		for (const FDLPlace& Stand : DLStory::Cabs())
		{
			if (CabFrom == Stand.Name) continue;
			Button(Stand.Name, [this, GM, At = Stand.At, Name = FString(Stand.Name)] { CloseAll(); if (GM) GM->Ride(At, Name); });
		}
		Button(TEXT("Stay here"), [this] { CloseAll(); });
		break;
	case EScreen::Confirm:
		Button(TEXT("Yes"), [this] { TFunction<void()> Yes = MoveTemp(ConfirmYes); Pop(); if (Yes) Yes(); });
		Button(TEXT("No"), [this] { Pop(); });
		break;
	default:
		if (Tab == TEXT("CASE FILE"))
		{
			Button(TEXT("Resume"), [this] { CloseAll(); });
			Button(TEXT("Restart the case"), [this, GM] { Confirm(TEXT("Restart the case? Everything you found tonight is thrown away."), [GM] { if (!GM) return; ADLGameMode::DeleteSave(); GM->Reload(TEXT("skipmenu")); }); });
			Button(TEXT("Quit to title"), [this, GM] { Confirm(TEXT("Quit to the title screen? The night is saved at the last thing you found."), [GM] { if (GM) GM->Reload(TEXT("")); }); });
			Button(TEXT("Quit game"), [this, Quit] { Confirm(TEXT("Quit the game? The night is saved at the last thing you found."), Quit); });
		}
		else if (Tab == TEXT("SETTINGS")) AddSettingsRows();
		else if (Tab == TEXT("CUSTOMIZE")) AddCustomizeRows();
		break;
	}

	int32& Focus = Top().Focus;
	if (!Rows.IsValidIndex(Focus) || Rows[Focus].Kind == DLUI::ERowKind::Header)
	{
		Focus = Rows.IndexOfByPredicate([](const FRow& R) { return R.Kind != DLUI::ERowKind::Header; });
	}
}

namespace
{
	FString Percent(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }
}

void ADLHUD::AddSettingsRows()
{
	UDLSettings* Set = &UDLSettings::Get();
	FDLOptions* O = &Set->Options;

	auto Header = [this](const TCHAR* Label) { FRow& R = Rows.AddDefaulted_GetRef(); R.Kind = DLUI::ERowKind::Header; R.Label = Label; };
	auto Slider = [this](const TCHAR* Label, float* Value, float Min, float Max, float Step, TFunction<FString(float)> Show, TFunction<void()> After = nullptr)
	{
		FRow& R = Rows.AddDefaulted_GetRef();
		R.Kind = DLUI::ERowKind::Slider; R.Label = Label; R.Min = Min; R.Max = Max; R.Step = Step; R.Show = MoveTemp(Show);
		R.GetF = [Value] { return *Value; };
		R.SetF = [Value, After](float V) { *Value = V; if (After) After(); };
	};
	auto Choice = [this](const TCHAR* Label, TArray<FString> Options, TFunction<int32()> Get, TFunction<void(int32)> Set)
	{
		FRow& R = Rows.AddDefaulted_GetRef();
		R.Kind = DLUI::ERowKind::Choice; R.Label = Label; R.Options = MoveTemp(Options); R.GetI = MoveTemp(Get); R.SetI = MoveTemp(Set);
	};
	auto Toggle = [&Choice](const TCHAR* Label, bool* Value, TFunction<void()> After = nullptr)
	{
		Choice(Label, { TEXT("Off"), TEXT("On") }, [Value] { return *Value ? 1 : 0; }, [Value, After](int32 I) { *Value = I == 1; if (After) After(); });
	};

	Header(TEXT("AUDIO"));
	Slider(TEXT("Master volume"), &O->MasterVolume, 0.f, 1.f, 0.05f, Percent);
	Slider(TEXT("Voices"), &O->VoiceVolume, 0.f, 1.f, 0.05f, Percent);
	Slider(TEXT("Music"), &O->MusicVolume, 0.f, 1.f, 0.05f, Percent);
	Slider(TEXT("Effects"), &O->SfxVolume, 0.f, 1.f, 0.05f, Percent);
	Slider(TEXT("Ambience"), &O->AmbienceVolume, 0.f, 1.f, 0.05f, Percent);
	Slider(TEXT("Interface"), &O->UiVolume, 0.f, 1.f, 0.05f, Percent);

	Header(TEXT("DISPLAY"));
	Choice(TEXT("Window mode"), { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed") },
		[Set] { return (int32)Set->GetFullscreenMode(); },
		[Set](int32 I) { Set->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(I)); Set->ApplyResolutionSettings(false); });

	TArray<FIntPoint> Sizes;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
	Sizes.AddUnique(Set->GetScreenResolution());
	Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	TArray<FString> SizeNames;
	for (const FIntPoint& R : Sizes) SizeNames.Add(FString::Printf(TEXT("%d x %d"), R.X, R.Y));
	Choice(TEXT("Resolution"), SizeNames,
		[Set, Sizes] { return Sizes.IndexOfByKey(Set->GetScreenResolution()); },
		[Set, Sizes](int32 I) { Set->SetScreenResolution(Sizes[I]); Set->ApplyResolutionSettings(false); });

	Choice(TEXT("Graphics quality"), { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") },
		[Set] { const int32 L = Set->GetOverallScalabilityLevel(); return L < 0 ? 3 : L; },
		[Set](int32 I) { Set->SetOverallScalabilityLevel(I); Set->ApplyNonResolutionSettings(); });
	Choice(TEXT("V-Sync"), { TEXT("Off"), TEXT("On") },
		[Set] { return Set->IsVSyncEnabled() ? 1 : 0; },
		[Set](int32 I) { Set->SetVSyncEnabled(I == 1); Set->ApplyNonResolutionSettings(); });
	static const float Caps[] = { 30.f, 60.f, 120.f, 0.f };
	Choice(TEXT("Frame rate limit"), { TEXT("30"), TEXT("60"), TEXT("120"), TEXT("Unlimited") },
		[Set] { for (int32 i = 0; i < 4; ++i) if (FMath::IsNearlyEqual(Set->GetFrameRateLimit(), Caps[i])) return i; return 3; },
		[Set](int32 I) { Set->SetFrameRateLimit(Caps[I]); Set->ApplyNonResolutionSettings(); });
	Slider(TEXT("Brightness"), &O->Brightness, 0.f, 1.f, 0.05f, Percent, [Set] { Set->ApplyBrightness(); });
	Toggle(TEXT("Film grain"), &O->bFilmGrain);

	Header(TEXT("CONTROLS"));
	Slider(TEXT("Look sensitivity"), &O->LookSensitivity, 0.2f, 3.f, 0.1f, [](float V) { return FString::Printf(TEXT("x%.1f"), V); });
	Toggle(TEXT("Invert look up/down"), &O->bInvertY);
	Slider(TEXT("Field of view"), &O->FieldOfView, 70.f, 110.f, 5.f, [](float V) { return FString::Printf(TEXT("%d°"), FMath::RoundToInt(V)); });

	Header(TEXT("ACCESSIBILITY"));
	Choice(TEXT("Text size"), { TEXT("100%"), TEXT("125%"), TEXT("150%") },
		[O] { return O->TextSize; }, [O](int32 I) { O->TextSize = I; });
	Toggle(TEXT("Caption background"), &O->bCaptionBackground);
	Toggle(TEXT("Minimap"), &O->bShowMinimap);
	Toggle(TEXT("Skip the opening"), &O->bSkipIntro);

	FRow& Reset = Rows.AddDefaulted_GetRef();
	Reset.Label = TEXT("Reset settings to defaults");
	Reset.Press = [Set]
	{
		const FDLOptions Keep = Set->Options; // customize choices are not settings
		Set->Options = FDLOptions();
		Set->Options.BodyType = Keep.BodyType;
		Set->Options.CoatColor = Keep.CoatColor;
		Set->Options.CrosshairStyle = Keep.CrosshairStyle;
		Set->Options.CrosshairColor = Keep.CrosshairColor;
		Set->ApplyBrightness();
	};

	// Credits: name on the left, licence on the right. Full licence texts ship in Content/Licenses.
	Header(TEXT("CREDITS"));
	auto Credit = [&Choice](const TCHAR* Who, const TCHAR* Licence) { Choice(Who, { Licence }, [] { return 0; }, [](int32) {}); };
	Credit(TEXT("Unreal Engine 5.8, Epic Games"), TEXT("Epic EULA"));
	Credit(TEXT("Car model by NimZeWarhog (Fab)"), TEXT("CC BY"));
	Credit(TEXT("Jolt Physics 5.7.0, Jorrit Rouwe"), TEXT("MIT"));
	Credit(TEXT("Animations by Quaternius"), TEXT("CC0"));
	Credit(TEXT("Voices: Kokoro-82M"), TEXT("Apache 2.0"));
	Credit(TEXT("Title music: ACE-Step 1.5"), TEXT("MIT"));
}

void ADLHUD::AddCustomizeRows()
{
	FDLOptions* O = &UDLSettings::Get().Options;
	auto Header = [this](const TCHAR* Label) { FRow& R = Rows.AddDefaulted_GetRef(); R.Kind = DLUI::ERowKind::Header; R.Label = Label; };
	auto Choice = [this](const TCHAR* Label, const TArray<FString>& Options, int32* Value, bool bRedress)
	{
		FRow& R = Rows.AddDefaulted_GetRef();
		R.Kind = DLUI::ERowKind::Choice; R.Label = Label; R.Options = Options;
		R.GetI = [Value] { return *Value; };
		R.SetI = [this, Value, bRedress](int32 I)
		{
			*Value = I;
			if (ADLCharacter* Detective = Cast<ADLCharacter>(GetOwningPawn()); Detective && bRedress) Detective->ApplyLook();
		};
	};

	Header(TEXT("THE DETECTIVE"));
	Choice(TEXT("Build"), { TEXT("Broad"), TEXT("Slim") }, &O->BodyType, true);
	Choice(TEXT("Coat"), UDLSettings::CoatNames, &O->CoatColor, true);
	Header(TEXT("SIGHTS"));
	Choice(TEXT("Crosshair"), UDLSettings::CrosshairNames, &O->CrosshairStyle, false);
	Choice(TEXT("Crosshair colour"), UDLSettings::CrosshairColorNames, &O->CrosshairColor, false);
}

// ---------------------------------------------------------------- input

void ADLHUD::MoveFocus(int32 Dir)
{
	const int32 N = Rows.Num();
	int32& Focus = Top().Focus;
	for (int32 Step = 1; Step <= N; ++Step)
	{
		const int32 I = ((Focus + Dir * Step) % N + N) % N;
		if (Rows[I].Kind != DLUI::ERowKind::Header)
		{
			if (I != Focus) UiSound(this, TEXT("UI_Move"));
			Focus = I;
			return;
		}
	}
}

void ADLHUD::Change(FRow& Row, int32 Dir)
{
	switch (Row.Kind)
	{
	case DLUI::ERowKind::Button:
		if (Dir == 0 && Row.Press)
		{
			// Copy first: pressing may rebuild the rows and free this one.
			const TFunction<void()> Press = Row.Press;
			UiSound(this, TEXT("UI_Accept"));
			Press();
		}
		break;
	case DLUI::ERowKind::Slider:
		if (Dir != 0)
		{
			Row.SetF(FMath::Clamp(FMath::GridSnap(Row.GetF() + Dir * Row.Step, Row.Step), Row.Min, Row.Max));
			UiSound(this, TEXT("UI_Move"));
		}
		break;
	case DLUI::ERowKind::Choice:
		if (const int32 N = Row.Options.Num())
		{
			Row.SetI((FMath::Max(0, Row.GetI()) + (Dir == 0 ? 1 : Dir) + N) % N);
			UiSound(this, TEXT("UI_Move"));
		}
		break;
	default:
		break;
	}
}

void ADLHUD::Click(const FVector2D& Mouse)
{
	const FString Tab = TabName();
	for (int32 i = 0; i < TabBoxes.Num(); ++i)
	{
		if (!TabBoxes[i].IsInside(Mouse)) continue;
		if (Top().Tab != i)
		{
			Top().Tab = i;
			Top().Focus = 0;
			bDecoding = false;
			Scroll = 0.f;
			Rebuild();
			UiSound(this, TEXT("UI_Move"));
		}
		return;
	}
	if (Tab == TEXT("MAP")) { MapMark(); return; }
	if (Tab == TEXT("SATCHEL"))
	{
		for (int32 i = 0; i < Tiles.Num() && !bDecoding; ++i)
		{
			if (!Tiles[i].Box.bIsValid || !Tiles[i].Box.IsInside(Mouse)) continue;
			Top().Focus = i;
			SatchelAccept(GetWorld()->GetAuthGameMode<ADLGameMode>());
			break;
		}
		return;
	}
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		FRow& R = Rows[i];
		if (R.Kind == DLUI::ERowKind::Header || !R.Box.bIsValid || !R.Box.IsInside(Mouse)) continue;
		Top().Focus = i;
		if (R.Kind == DLUI::ERowKind::Slider && R.ValueBox.bIsValid && R.ValueBox.IsInside(Mouse))
		{
			const float A = (Mouse.X - R.ValueBox.Min.X) / FMath::Max(1.0, R.ValueBox.GetSize().X);
			R.SetF(FMath::Clamp(FMath::GridSnap(FMath::Lerp(R.Min, R.Max, A), R.Step), R.Min, R.Max));
			UiSound(this, TEXT("UI_Move"));
		}
		else if (R.Kind == DLUI::ERowKind::Choice)
		{
			Change(R, R.ValueBox.bIsValid && Mouse.X < R.ValueBox.GetCenter().X ? -1 : 1);
		}
		else if (R.Kind == DLUI::ERowKind::Button)
		{
			Change(R, 0);
		}
		return;
	}
}

void ADLHUD::MenuInput(EDLMenuInput In)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || FPlatformTime::Seconds() - OpenedAt < 0.3) return;

	if (GM->Phase == EDLPhase::Intro)
	{
		if (In == EDLMenuInput::Accept || In == EDLMenuInput::Back || In == EDLMenuInput::Pause || In == EDLMenuInput::Click) GM->BeginCase();
		return;
	}

	if (GM->Phase == EDLPhase::Scene || GM->Phase == EDLPhase::Talk)
	{
		const bool bGo = In == EDLMenuInput::Accept || In == EDLMenuInput::Click || In == EDLMenuInput::TabNext;
		if (GM->Phase == EDLPhase::Scene) { if (bGo || In == EDLMenuInput::Back || In == EDLMenuInput::Pause) GM->EndScene(); }
		else if (GM->IsChoosing()) // Locke's choice: W/S or the D-pad, then E / A
		{
			if (In == EDLMenuInput::Up || In == EDLMenuInput::Down)
			{
				GM->MoveChoice(In == EDLMenuInput::Up ? -1 : 1);
				UiSound(this, TEXT("UI_Move"));
			}
			else if (bGo && GetWorld()->GetTimeSeconds() - TalkSince > 0.4f) GM->Choose();
		}
		else if (bGo && GetWorld()->GetTimeSeconds() - TalkSince > 0.4f) GM->NextLine();
		return;
	}

	if (In == EDLMenuInput::Pause)
	{
		if (IsMenuOpen() && TabName() == TEXT("SATCHEL") && SatchelBack()) return;
		if (!IsMenuOpen()) { if (GM->IsPlaying()) OpenPause(0); }
		else if (Top().Screen == EScreen::Pause) { UiSound(this, TEXT("UI_Back")); CloseAll(); }
		else if (Top().Screen != EScreen::Title) { UiSound(this, TEXT("UI_Back")); Pop(); }
		return;
	}
	if (In == EDLMenuInput::Map)
	{
		if (!IsMenuOpen()) { if (GM->IsPlaying()) OpenPause(1); }
		else if (Top().Screen == EScreen::Pause && Top().Tab == 1) CloseAll();
		else if (Top().Screen == EScreen::Pause) { Top().Tab = 1; Top().Focus = 0; bDecoding = false; Rebuild(); }
		return;
	}
	if (In == EDLMenuInput::Satchel)
	{
		if (!IsMenuOpen()) { if (GM->IsPlaying()) OpenPause(2); }
		else if (Top().Screen == EScreen::Pause && Top().Tab == 2) CloseAll();
		else if (Top().Screen == EScreen::Pause) { Top().Tab = 2; Top().Focus = 0; Rebuild(); }
		return;
	}
	if (!IsMenuOpen()) return;

	const FString Tab = TabName();
	if (Tab == TEXT("MAP") && In == EDLMenuInput::Accept) { MapMark(); return; }
	if (In == EDLMenuInput::ZoomIn || In == EDLMenuInput::ZoomOut)
	{
		if (Tab == TEXT("MAP")) MapZoom = FMath::Clamp(MapZoom * (In == EDLMenuInput::ZoomIn ? 1.3f : 1.f / 1.3f), 1.f, 12.f);
		return;
	}
	if (Tab == TEXT("SATCHEL"))
	{
		switch (In)
		{
		case EDLMenuInput::Up:     SatchelMove(0, -1, GM); return;
		case EDLMenuInput::Down:   SatchelMove(0, 1, GM); return;
		case EDLMenuInput::Left:   SatchelMove(-1, 0, GM); return;
		case EDLMenuInput::Right:  SatchelMove(1, 0, GM); return;
		case EDLMenuInput::Accept: if (!bDecoding) SatchelAccept(GM); return;
		case EDLMenuInput::Back:   if (SatchelBack()) return; break;
		default: break;
		}
		if (bDecoding && In != EDLMenuInput::Click) return;
	}

	FRow* Row = Rows.IsValidIndex(Top().Focus) ? &Rows[Top().Focus] : nullptr;
	const int32 NumTabs = Tabs(Top().Screen).Num();
	switch (In)
	{
	case EDLMenuInput::Up:    if (Rows.Num()) MoveFocus(-1); break;
	case EDLMenuInput::Down:  if (Rows.Num()) MoveFocus(1); break;
	case EDLMenuInput::Left:
	case EDLMenuInput::Right: if (Row && Row->Kind != DLUI::ERowKind::Button) Change(*Row, In == EDLMenuInput::Left ? -1 : 1); break;
	case EDLMenuInput::Accept: if (Row) Change(*Row, 0); break;
	case EDLMenuInput::Back:
		if (Top().Screen == EScreen::Title) break;
		UiSound(this, TEXT("UI_Back"));
		if (Top().Screen == EScreen::Pause || Top().Screen == EScreen::Cabs) CloseAll(); else Pop();
		break;
	case EDLMenuInput::TabPrev:
	case EDLMenuInput::TabNext:
		if (NumTabs > 1)
		{
			Top().Tab = (Top().Tab + (In == EDLMenuInput::TabNext ? 1 : -1) + NumTabs) % NumTabs;
			Top().Focus = 0;
			Scroll = 0.f;
			Rebuild();
			UiSound(this, TEXT("UI_Move"));
		}
		break;
	case EDLMenuInput::Click:
	{
		float X = 0.f, Y = 0.f;
		if (PlayerOwner && PlayerOwner->GetMousePosition(X, Y)) Click(FVector2D(X, Y));
		break;
	}
	default: break;
	}
}

// ---------------------------------------------------------------- drawing

void ADLHUD::UpdatePreview(ADLGameMode* GM)
{
	// Customize shows the detective from the front, posed and breathing even while paused.
	const bool bWant = IsMenuOpen() && TabName() == TEXT("CUSTOMIZE");
	if (bWant == bPreviewing || !PlayerOwner || !GM->Cinematic) return;
	bPreviewing = bWant;
	ACharacter* Detective = Cast<ACharacter>(GetOwningPawn());
	if (Detective) Detective->GetMesh()->SetTickableWhenPaused(bWant);
	if (bWant)
	{
		GM->Cinematic->FrameDetective(Detective);
		PlayerOwner->SetViewTarget(GM->Cinematic);
	}
	else
	{
		GM->Cinematic->Orbit(); // also turns the preview's key light off
		if (GM->Phase == EDLPhase::Title) PlayerOwner->SetViewTarget(GM->Cinematic);
		else if (Detective) PlayerOwner->SetViewTarget(Detective);
	}
}

void ADLHUD::DrawRows(const FBox2D& Area)
{
	const float RowH = Px(50), TextPx = Px(24), AreaH = Area.GetSize().Y;
	const float Total = Rows.Num() * RowH;
	const int32 Focus = Top().Focus;

	// Keep the focused row in view.
	if (Rows.IsValidIndex(Focus))
	{
		const float FY = Focus * RowH;
		if (FY < Scroll) Scroll = FY - (Focus > 0 && Rows[Focus - 1].Kind == DLUI::ERowKind::Header ? RowH : 0.f);
		if (FY + RowH > Scroll + AreaH) Scroll = FY + RowH - AreaH;
	}
	Scroll = FMath::Clamp(Scroll, 0.f, FMath::Max(0.f, Total - AreaH));

	const float ValueX = Area.Min.X + Area.GetSize().X * 0.5f, ValueW = Area.Max.X - ValueX - 18.f * S;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		FRow& R = Rows[i];
		const float Y = Area.Min.Y + i * RowH - Scroll;
		R.Box = R.ValueBox = FBox2D(ForceInit);
		if (Y < Area.Min.Y - 1.f || Y + RowH > Area.Max.Y + 1.f) continue;
		R.Box = FBox2D(FVector2D(Area.Min.X, Y), FVector2D(Area.Max.X, Y + RowH));
		const float TextY = Y + (RowH - TextPx) * 0.42f;

		if (R.Kind == DLUI::ERowKind::Header)
		{
			Label(R.Label, Area.Min.X, TextY + 8.f * S, Px(20), Gold);
			DrawRect(Gold.CopyWithNewOpacity(0.35f), Area.Min.X, Y + RowH - 4.f * S, Area.GetSize().X, 1.5f * S);
			continue;
		}

		// Focus: a gold bar and a tinted row, not just a colour change.
		const bool bFocus = i == Focus;
		if (bFocus)
		{
			DrawRect(Gold.CopyWithNewOpacity(0.12f), Area.Min.X, Y + 2.f * S, Area.GetSize().X, RowH - 4.f * S);
			DrawRect(Gold, Area.Min.X, Y + 8.f * S, 5.f * S, RowH - 16.f * S);
		}
		Label(R.Label, Area.Min.X + 22.f * S, TextY, TextPx, bFocus ? Gold : Paper);

		if (R.Kind == DLUI::ERowKind::Slider)
		{
			const float V = R.GetF(), A = (V - R.Min) / FMath::Max(0.001f, R.Max - R.Min);
			const float TrackW = ValueW * 0.7f, TrackY = Y + RowH * 0.5f - 4.f * S;
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.15f), ValueX, TrackY, TrackW, 8.f * S);
			DrawRect(bFocus ? Gold : Paper, ValueX, TrackY, TrackW * A, 8.f * S);
			DrawRect(Paper, ValueX + TrackW * A - 4.f * S, TrackY - 7.f * S, 8.f * S, 22.f * S);
			Label(R.Show ? R.Show(V) : FString::SanitizeFloat(V), Area.Max.X - 18.f * S, TextY, TextPx, Paper, 1.f);
			R.ValueBox = FBox2D(FVector2D(ValueX, Y), FVector2D(ValueX + TrackW, Y + RowH));
		}
		else if (R.Kind == DLUI::ERowKind::Choice)
		{
			const int32 I = R.GetI();
			Label(TEXT("<"), ValueX, TextY, TextPx, bFocus ? Gold : Dim);
			Label(R.Options.IsValidIndex(I) ? R.Options[I] : TEXT("Custom"), ValueX + ValueW * 0.5f, TextY, TextPx, Paper, 0.5f);
			Label(TEXT(">"), ValueX + ValueW, TextY, TextPx, bFocus ? Gold : Dim, 1.f);
			R.ValueBox = FBox2D(FVector2D(ValueX, Y), FVector2D(ValueX + ValueW, Y + RowH));
		}
	}

	if (Total > AreaH) // scrollbar
	{
		const float X = Area.Max.X + 10.f * S;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.1f), X, Area.Min.Y, 4.f * S, AreaH);
		DrawRect(Gold, X, Area.Min.Y + AreaH * Scroll / Total, 4.f * S, AreaH * AreaH / Total);
	}
}

void ADLHUD::DrawCaseFile(ADLGameMode* GM, const FBox2D& Area)
{
	const float X = Area.Min.X, W = Area.GetSize().X;
	float Y = Area.Min.Y;
	Label(GM->ChapterTitle(), X, Y, Px(26), Gold); Y += Px(26) * 1.6f;
	Y = Paragraph(GM->Objective(), X, Y, W, Px(22), Paper, false) + 12.f * S;
	Y = Paragraph(FString::Printf(TEXT("One arrest. It needs %d pieces of evidence against the same suspect. An alibi takes evidence away."),
		FCaseFile::EvidenceToArrest), X, Y, W, Px(22), Dim, false) + 12.f * S;
	Label(FString::Printf(TEXT("Heat %d / %d  (wanted at %d)"), FMath::RoundToInt(GM->Heat.Value), (int32)FHeat::Max, (int32)FHeat::WantedAt),
		X, Y, Px(22), GM->Heat.IsWanted() ? Blood : Paper);
	Y += Px(22) * 2.f;
	Label(TEXT("WHO THE EVIDENCE POINTS AT"), X, Y, Px(20), Gold); Y += Px(20) * 1.6f;
	bool bAny = false;
	for (const FDLCast& Who : DLStory::Cast())
	{
		const int32 N = GM->Case.EvidenceAgainst(Who.Id);
		if (N <= 0) continue;
		bAny = true;
		Label(Who.Name, X, Y, Px(22), Paper);
		for (int32 i = 0; i < N; ++i) DrawRect(N >= FCaseFile::EvidenceToArrest ? Blood : Gold, X + 300.f * S + i * 30.f * S, Y + 4.f * S, 22.f * S, Px(22));
		Y += Px(22) * 1.5f;
	}
	if (!bAny) { Label(TEXT("Nobody yet."), X, Y, Px(22), Dim); Y += Px(22) * 1.5f; }
	Y += Px(22);
	Paragraph(TEXT("Evidence can be planted, and tapes can be faked. Everything you found is in the satchel: hold one clue up against another to see what they prove together, and work the killer's ciphers on the wheel."),
		X, Y, W, Px(22), Dim, false);
}

void ADLHUD::DrawMenu(ADLGameMode* GM)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY, M = 48.f * S;
	const EScreen Screen = Top().Screen;
	const FString Tab = TabName();
	TabBoxes.Reset();

	if (Screen == EScreen::Title)
	{
		for (int32 i = 0; i < 24; ++i) // dark gradient on the left so the menu reads over the city
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f * (1.f - i / 24.f)), W * 0.55f * i / 24.f, 0.f, W * 0.55f / 24.f + 1.f, H);
		}
		Label(TEXT("DEAD LEDGER"), M * 2.f, H * 0.18f, 110.f * S, Gold);
		Label(TEXT("Seven debts. One arrest. Somebody is keeping the book."), M * 2.f + 6.f * S, H * 0.18f + 130.f * S, Px(26), Paper);
		DrawRows(FBox2D(FVector2D(M * 2.f, H * 0.42f), FVector2D(M * 2.f + 520.f * S, H * 0.82f)));
		Label(TEXT("W S / D-pad  Move      Enter / A  Select"), M * 2.f, H - M - Px(20), Px(20), Dim);
		Label(TEXT("Saltreach  ·  2:13 AM"), W - M, H - M - Px(20), Px(20), Dim, 1.f);
		Label(TEXT("Car: \"1930s vintage car\" by NimZeWarhog (Fab), CC BY"), W - M, H - M - Px(20) * 2.4f, Px(16), Dim, 1.f); // the licence asks for this credit
	}
	else if (Screen == EScreen::Cabs)
	{
		const TArrayView<const FDLPlace> Stands = DLStory::Cabs();
		const FRow* At = Rows.IsValidIndex(Top().Focus) ? &Rows[Top().Focus] : nullptr;
		MapZoom = 3.2f;
		for (const FDLPlace& Stand : Stands) if (At && At->Label == Stand.Name) MapCentre = FVector2D(Stand.At);
		const float LeftW = 560.f * S;
		DrawFullMap(GM, FBox2D(FVector2D(LeftW, 0.f), FVector2D(W, H)), false);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.93f), 0.f, 0.f, LeftW, H);
		DrawRect(Hot, LeftW - 4.f * S, 0.f, 4.f * S, H);
		Label(TEXT("WHERE TO?"), M, M, 54.f * S, Gold);
		DrawRows(FBox2D(FVector2D(M, M + 110.f * S), FVector2D(LeftW - M, H - M - Px(20) * 2.f)));
		Label(TEXT("Enter / A  Ride      Esc / B  Stay"), M, H - M - Px(20), Px(20), Dim);
	}
	else if (Screen == EScreen::Confirm)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), 0.f, 0.f, W, H);
		const FVector2D Size(720.f * S, Px(50) * 2.f + 200.f * S);
		const FVector2D Min = FVector2D(W, H) * 0.5f - Size * 0.5f;
		DrawRect(Panel, Min.X, Min.Y, Size.X, Size.Y);
		DrawRect(Gold, Min.X, Min.Y, Size.X, 3.f * S);
		Paragraph(ConfirmText, Min.X + 40.f * S, Min.Y + 36.f * S, Size.X - 80.f * S, Px(26), Paper, false);
		DrawRows(FBox2D(Min + FVector2D(40.f * S, 130.f * S), Min + Size - FVector2D(40.f * S, 30.f * S)));
	}
	else
	{
		// Options (from the title) and Pause share one tabbed panel. Customize leaves the right side
		// clear so the detective shows through.
		const bool bCustomize = Tab == TEXT("CUSTOMIZE"), bMap = Tab == TEXT("MAP");
		if (bMap) DrawFullMap(GM, FBox2D(FVector2D(0.f, 0.f), FVector2D(W, H)), true); // the whole screen
		else if (!bCustomize) DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, W, H);
		const FBox2D PanelBox(FVector2D(M, M), FVector2D(bCustomize ? FMath::Max(W * 0.42f, 760.f * S) : W - M, H - M));
		if (bMap)
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), 0.f, 0.f, W, M + 76.f * S);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), 0.f, H - M - 60.f * S, W, M + 60.f * S);
		}
		else DrawRect(Panel, PanelBox.Min.X, PanelBox.Min.Y, PanelBox.GetSize().X, PanelBox.GetSize().Y);
		DrawRect(Gold, PanelBox.Min.X, PanelBox.Min.Y, PanelBox.GetSize().X, 3.f * S);

		// Tabs: click them, or Q/E, LB/RB.
		const TArray<FString> List = Tabs(Screen);
		float TX = PanelBox.Min.X + 40.f * S;
		const float TY = PanelBox.Min.Y + 30.f * S;
		Label(TEXT("Q"), TX, TY, Px(20), Dim); TX += 40.f * S;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			const bool bOn = i == Top().Tab;
			const float TW = LabelWidth(List[i], Px(26));
			Label(List[i], TX, TY, Px(26), bOn ? Gold : Dim);
			if (bOn) DrawRect(Gold, TX, TY + Px(26) * 1.35f, TW, 3.f * S);
			TabBoxes.Add(FBox2D(FVector2D(TX - 10.f * S, TY - 10.f * S), FVector2D(TX + TW + 10.f * S, TY + Px(26) * 1.6f)));
			TX += TW + 44.f * S;
		}
		Label(TEXT("E"), TX, TY, Px(20), Dim);
		if (Screen == EScreen::Pause) Label(TEXT("PAUSED"), PanelBox.Max.X - 40.f * S, TY, Px(20), Dim, 1.f);

		const FBox2D Content(PanelBox.Min + FVector2D(40.f * S, 110.f * S), PanelBox.Max - FVector2D(40.f * S, 80.f * S));
		if (Tab == TEXT("CASE FILE"))
		{
			DrawRows(FBox2D(Content.Min, FVector2D(Content.Min.X + 420.f * S, Content.Max.Y)));
			DrawCaseFile(GM, FBox2D(FVector2D(Content.Min.X + 500.f * S, Content.Min.Y), Content.Max));
		}
		else if (bMap) {}
		else if (Tab == TEXT("SATCHEL")) DrawSatchel(GM, Content);
		else
		{
			const float RowsW = bCustomize ? Content.GetSize().X : FMath::Min(Content.GetSize().X, 980.f * S);
			const float RowsBottom = bCustomize ? Content.Min.Y + Px(50) * Rows.Num() : Content.Max.Y;
			DrawRows(FBox2D(Content.Min, FVector2D(Content.Min.X + RowsW, FMath::Min(RowsBottom, Content.Max.Y))));
			if (bCustomize)
			{
				// Crosshair preview, over a mid-grey street-like swatch.
				const FVector2D Box(Content.Min.X, RowsBottom + 30.f * S);
				const float BW = Content.GetSize().X, BH = 140.f * S;
				if (Box.Y + BH < Content.Max.Y)
				{
					Label(TEXT("PREVIEW"), Box.X, Box.Y, Px(20), Gold);
					DrawRect(FLinearColor(0.02f, 0.02f, 0.022f, 1.f), Box.X, Box.Y + Px(20) * 1.6f, BW, BH);
					Crosshair(Box.X + BW * 0.5f, Box.Y + Px(20) * 1.6f + BH * 0.5f, 2.f);
				}
			}
		}

		Label(bMap ? TEXT("W A S D / stick / right-drag  Move     Wheel / triggers  Zoom     Click / A  Mark a place     M  Close")
			: TEXT("Q E / LB RB  Tabs     W S  Move     A D  Change     Enter / A  Select     Esc / B  Back"),
			PanelBox.Min.X + 40.f * S, PanelBox.Max.Y - 50.f * S, Px(20), Dim);
	}

	// The mouse moves focus only when it moves, so it never fights the gamepad.
	float MX = 0.f, MY = 0.f;
	if (PlayerOwner && PlayerOwner->GetMousePosition(MX, MY))
	{
		const FVector2D Mouse(MX, MY);
		if (!Mouse.Equals(LastMouse, 1.f))
		{
			for (int32 i = 0; i < Rows.Num(); ++i)
			{
				if (Rows[i].Kind != DLUI::ERowKind::Header && Rows[i].Box.bIsValid && Rows[i].Box.IsInside(Mouse) && i != Top().Focus)
				{
					Top().Focus = i;
					UiSound(this, TEXT("UI_Move"));
				}
			}
		}
		LastMouse = Mouse;
	}
}
