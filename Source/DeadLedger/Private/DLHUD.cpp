#include "DLHUD.h"
#include "DLInterior.h"
#include "Cop.h"
#include "Clue.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLIntro.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "DLTail.h"
#include "Interactable.h"
#include "RadioReceiver.h"
#include "Suspect.h"
#include "Application/SlateApplicationBase.h"
#include "CanvasItem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

using namespace DLUI;

// ---------------------------------------------------------------- text and shapes

float ADLHUD::Px(float AtTenEighty) const
{
	return AtTenEighty * S * UDLSettings::Get().TextScale();
}

// The one font, at its final size (a scaled DrawText blurs big titles). Drawing and measuring both use it.
static FSlateFontInfo FontAt(float SizePx)
{
	UFont* F = GEngine->GetMediumFont();
	return FSlateFontInfo(F, FMath::Max(1, FMath::RoundToInt(F->LegacyFontSize * SizePx / FMath::Max(1.f, (float)F->GetMaxCharHeight()))));
}

void ADLHUD::Label(const FString& T, float X, float Y, float SizePx, const FLinearColor& C, float AlignX)
{
	if (AlignX != 0.f) X -= LabelWidth(T, SizePx) * AlignX;
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(T), FontAt(SizePx), C);
	if (!InkText) Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, C.A * 0.85f), FVector2D(2.f * S, 2.f * S)); // readable over neon
	Canvas->DrawItem(Item);
}

float ADLHUD::LabelWidth(const FString& T, float SizePx)
{
	if (!FSlateApplicationBase::IsInitialized()) return 0.f;
	return FSlateApplicationBase::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(T), FontAt(SizePx)).X;
}

float ADLHUD::Paragraph(const FString& T, float X, float Y, float MaxW, float SizePx, const FLinearColor& C, bool bCentre, float* MeasureOnly)
{
	TArray<FString> Paragraphs;
	T.ParseIntoArrayLines(Paragraphs, false);
	for (const FString& P : Paragraphs)
	{
		TArray<FString> Words;
		P.ParseIntoArrayWS(Words);
		FString Line;
		auto Flush = [&]
		{
			if (MeasureOnly) *MeasureOnly = FMath::Max(*MeasureOnly, LabelWidth(Line, SizePx));
			else Label(Line, bCentre ? X + MaxW * 0.5f : X, Y, SizePx, C, bCentre ? 0.5f : 0.f);
			Y += SizePx * 1.35f;
			Line.Reset();
		};
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && LabelWidth(Try, SizePx) > MaxW) { Flush(); Line = Word; }
			else Line = Try;
		}
		Flush();
	}
	return Y;
}

void ADLHUD::Tri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Col)
{
	FCanvasTriangleItem Item(A, B, C, GWhiteTexture);
	Item.SetColor(Col);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ADLHUD::Ring(const FVector2D& C, float R, const FLinearColor& Col, float Thickness)
{
	constexpr int32 N = 24;
	for (int32 i = 0; i < N; ++i)
	{
		const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
		DrawLine(C.X + R * FMath::Cos(A0), C.Y + R * FMath::Sin(A0), C.X + R * FMath::Cos(A1), C.Y + R * FMath::Sin(A1), Col, Thickness);
	}
}

void ADLHUD::Bar(float X, float Y, float W, float Fraction, const FLinearColor& Fill, const FString& Caption)
{
	Label(Caption, X, Y - Px(22) - 4.f * S, Px(20), Paper);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y, W, 12.f * S);
	DrawRect(Fill, X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), 12.f * S);
}

void ADLHUD::Crosshair(float X, float Y, float Scale)
{
	const UDLSettings& Set = UDLSettings::Get();
	const FLinearColor C = Set.CrosshairTint(), Shadow(0.f, 0.f, 0.f, 0.7f);
	const float K = Scale * S;
	switch (Set.Options.CrosshairStyle)
	{
	case 1: // dot
		DrawRect(Shadow, X - 4.f * K, Y - 4.f * K, 8.f * K, 8.f * K);
		DrawRect(C, X - 3.f * K, Y - 3.f * K, 6.f * K, 6.f * K);
		break;
	case 2: // ring
		Ring(FVector2D(X, Y), 11.f * K, Shadow, 3.f * K);
		Ring(FVector2D(X, Y), 11.f * K, C, 1.5f * K);
		DrawRect(C, X - 1.5f * K, Y - 1.5f * K, 3.f * K, 3.f * K);
		break;
	default: // cross with a gap
		for (const FVector4f& R : { FVector4f(-1, -13, 2, 8), FVector4f(-1, 5, 2, 8), FVector4f(-13, -1, 8, 2), FVector4f(5, -1, 8, 2) })
		{
			DrawRect(Shadow, X + (R.X - 1) * K, Y + (R.Y - 1) * K, (R.Z + 2) * K, (R.W + 2) * K);
			DrawRect(C, X + R.X * K, Y + R.Y * K, R.Z * K, R.W * K);
		}
		break;
	}
}

// ---------------------------------------------------------------- frame

bool ADLHUD::WantsMenuInput() const
{
	const ADLGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ADLGameMode>() : nullptr;
	return IsMenuOpen() || (GM && (GM->Phase == EDLPhase::Intro || GM->Phase == EDLPhase::Scene || GM->Phase == EDLPhase::Talk));
}

ADLHUD::ADLHUD()
{
	// Drawn by Tools/City/layout.py and Tools/UI/make_icons.py.
	static ConstructorHelpers::FObjectFinder<UTexture2D> Map(TEXT("/Game/UI/T_CityMap.T_CityMap"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Sheet(TEXT("/Game/UI/T_Icons.T_Icons"));
	MapTexture = Map.Object;
	Icons = Sheet.Object;
}

void ADLHUD::DrawHUD()
{
	Super::DrawHUD();
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !Canvas) return;
	S = Canvas->ClipY / 1080.f;

	if (GM->Phase == EDLPhase::Title && Stack.IsEmpty()) Push(EScreen::Title);
	UpdatePreview(GM);

	if (IsMenuOpen()) {}
	else if (GM->Phase == EDLPhase::Intro || GM->Phase == EDLPhase::Scene) DrawIntro(GM);
	else if (GM->Phase == EDLPhase::Talk) DrawTalk(GM);
	else if (GM->Phase == EDLPhase::Playing) DrawPlaying(GM);
	DrawWheel(GM);
	if (IsMenuOpen()) DrawMenu(GM);
}

// ---------------------------------------------------------------- investigation HUD

void ADLHUD::DrawPlaying(ADLGameMode* GM)
{
	const ADLCharacter* Player = Cast<ADLCharacter>(GetOwningPawn());
	const UDLSettings& Set = UDLSettings::Get();
	const float W = Canvas->ClipX, H = Canvas->ClipY, M = 32.f * S;
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bFlash = FMath::Fmod(Now, 0.6f) < 0.3f;

	if (!GM->IsCaseOpen())
	{
		const bool bSolved = GM->State == ECaseState::Solved;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), 0.f, 0.f, W, H);
		Label(bSolved ? TEXT("CASE CLOSED") : TEXT("CASE FAILED"), W * 0.5f, H * 0.3f, 72.f * S, bSolved ? Gold : Blood, 0.5f);
		Paragraph(GM->EndReason, W * 0.2f, H * 0.3f + 110.f * S, W * 0.6f, Px(26), Paper, true);
		Label(bSolved ? TEXT("The end") : TEXT("Going back to the last thing you found..."), W * 0.5f, H * 0.82f, Px(20), Dim, 0.5f);
		return;
	}

	// What to do next, top left. The whole sentence only when a chapter starts; the rest is in the satchel.
	const bool bCard = Now < GM->ChapterCardUntil;
	if (!bCard)
	{
		const float CardW = 520.f * S;
		float Wide = 0.f;
		const float Bottom = Paragraph(GM->Objective(), M, M + Px(22) * 1.5f, CardW - 40.f * S, Px(20), Paper, false, &Wide);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.42f), M - 14.f * S, M - 12.f * S, CardW, Bottom - M + 30.f * S);
		DrawRect(Gold, M - 14.f * S, M - 12.f * S, 4.f * S, Bottom - M + 30.f * S);
		Label(GM->ChapterTitle(), M, M, Px(22), Gold);
		Paragraph(GM->Objective(), M, M + Px(22) * 1.5f, CardW - 40.f * S, Px(20), Paper, false);
		if (RouteLength > 1200.f) Label(FString::Printf(TEXT("%d m"), FMath::RoundToInt(RouteLength / 100.f)), M - 14.f * S + CardW - 12.f * S, M, Px(22), Hot, 1.f);
	}

	// The bar under the small map says how badly the police want you; this says when they come.
	if (GM->Heat.IsWanted()) Label(TEXT("The police are hunting you"), W - M, M, Px(22), Blood, 1.f);
	if (Player && Player->IsArmed())
	{
		Icon(0, FVector2D(W - M - 30.f * S, H - M - 26.f * S), 60.f * S, Paper);
		Label(FString::Printf(TEXT("%d"), Player->Magazine), W - M - 120.f * S, H - M - 50.f * S, Px(36), Player->Magazine == 0 ? Blood : FLinearColor::White, 1.f);
		Label(FString::Printf(TEXT("/ %d"), GM->Satchel.Num(TEXT("rounds"))), W - M - 112.f * S, H - M - 38.f * S, Px(22), Dim);
	}
	if (Player) DrawLens(Player);

	// Tailing: how wary the mark is, and whether you're falling behind.
	if (const ADLMark* Mark = ADLMark::Active(GetWorld()))
	{
		const float BarW = 360.f * S;
		FString Caption = FString::Printf(TEXT("Tailing %s"), *Mark->Name);
		if (Mark->bLookingBack) Caption += TEXT("  -  he's looking back");
		else if (Mark->Behind > 0.f) Caption += TEXT("  -  you're losing him");
		Bar((W - BarW) * 0.5f, M + Px(22), BarW, Mark->Wary, FMath::Lerp(Gold, Blood, Mark->Wary), Caption);
	}

	// The Night Caller is on air: countdown, and how far the nearest receiver is.
	if (GM->IsOnAir())
	{
		const bool bGot = GM->HasRecordedCurrent();
		const FString Banner = bGot ? TEXT("91.4 MHz  -  TRANSMISSION RECORDED")
			: FString::Printf(TEXT("((( PIRATE SIGNAL  91.4 MHz )))   reach a radio box   0:%02d"), FMath::CeilToInt(GM->AirTimeLeft()));
		Label(Banner, W * 0.5f, M, Px(26), bGot ? Gold : (bFlash ? Blood : Paper), 0.5f);
		if (!bGot && Player)
		{
			float Best = TNumericLimits<float>::Max();
			for (TActorIterator<ARadioReceiver> It(GetWorld()); It; ++It) Best = FMath::Min(Best, FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()));
			if (Best < TNumericLimits<float>::Max())
				Label(FString::Printf(TEXT("Nearest radio box  %d m  (green square on the map)"), FMath::RoundToInt(Best / 100.f)), W * 0.5f, M + Px(26) * 1.4f, Px(20), Signal, 0.5f);
		}
	}

	// Chapter title card.
	if (bCard)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, H * 0.28f - 24.f * S, W, 150.f * S);
		Label(GM->ChapterTitle(), W * 0.5f, H * 0.28f, 48.f * S, Gold, 0.5f);
		Paragraph(GM->Objective(), W * 0.2f, H * 0.28f + 66.f * S, W * 0.6f, Px(22), Paper, true);
	}

	Crosshair(W * 0.5f, H * 0.5f, 1.f);

	// Interaction prompt and story text.
	if (Player && Player->GetFocus())
	{
		Label(Player->GetFocus()->GetPrompt(), W * 0.5f, H * 0.66f, Px(26), Gold, 0.5f);
	}
	if (Now < GM->MessageUntil)
	{
		if (Set.Options.bCaptionBackground) // sized to the words
		{
			float TextW = 0.f;
			const float Top = H * 0.75f, Pad = 18.f * S;
			const float Bottom = Paragraph(GM->Message, 0.f, Top, W * 0.5f, Px(24), Paper, true, &TextW);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), (W - TextW) * 0.5f - Pad, Top - Pad * 0.6f, TextW + Pad * 2.f, Bottom - Top + Pad * 1.2f);
		}
		Paragraph(GM->Message, W * 0.25f, H * 0.75f, W * 0.5f, Px(24), Paper, true);
	}

	if (Set.Options.bShowMinimap && Player && !ADLBuildings::IsInside(this)) DrawMinimap(GM, Player); // no street map indoors
}

// Through the lens: what's worth a look within 20 m and in plain sight. Evidence gets a ring but no name:
// the player still has to walk over and see what it is.
void ADLHUD::DrawLens(const ADLCharacter* Player)
{
	if (Player->LensLeft() <= 0.f) return;
	const float Fade = FMath::Clamp(Player->LensLeft(), 0.f, 1.f);
	const FVector Eye = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	for (TActorIterator<AInteractable> It(GetWorld()); It; ++It)
	{
		if (It->IsHidden()) continue;
		const float D = FVector::Dist(It->GetActorLocation(), Player->GetActorLocation());
		if (D > 2000.f) continue;
		FHitResult Wall;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Lens), false, Player);
		Q.AddIgnoredActor(*It);
		if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, It->GetActorLocation(), ECC_Visibility, Q) && FVector::Dist(Wall.ImpactPoint, It->GetActorLocation()) > 100.f) continue; // behind something (a door sits in its wall: allow 1 m)
		const FVector P = Project(It->GetActorLocation() + FVector(0.f, 0.f, It->IsA<ASuspect>() ? 20.f : 0.f));
		if (P.Z <= 0.f || P.X < 0.f || P.Y < 0.f || P.X > Canvas->ClipX || P.Y > Canvas->ClipY) continue;
		const AClue* Clue = Cast<AClue>(*It);
		const FLinearColor C = (Clue && Clue->IsEvidence() ? Gold : It->IsA<ASuspect>() ? FLinearColor::White : It->IsA<ARadioReceiver>() ? Signal : FLinearColor(0.5f, 0.8f, 1.f)).CopyWithNewOpacity(Fade);
		const FVector2D At(P.X, P.Y);
		const float R = FMath::Clamp(9000.f / FMath::Max(D, 1.f), 9.f, 34.f) * S;
		Ring(At, R, C, 2.f * S);
		if (!(Clue && Clue->IsEvidence())) Label(FString::Printf(TEXT("%s  %d m"), *It->DisplayName, FMath::RoundToInt(D / 100.f)), At.X, At.Y + R + 4.f * S, Px(18), C, 0.5f);
	}
}

// ---------------------------------------------------------------- talking

void ADLHUD::Typewriter(int32 Letters)
{
	if (Letters >= TypedChars + 3)
	{
		if (UDLAudio* Audio = UDLAudio::Get(this); Audio && Audio->SpeechLeft() <= 0.f) Audio->Ui(TEXT("UI_Type"), 0.5f); // no clatter under a voice
		TypedChars = Letters;
	}
	else if (Letters < TypedChars) TypedChars = Letters;
}

void ADLHUD::DrawTalk(ADLGameMode* GM)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY, Now = GetWorld()->GetTimeSeconds();
	const FString Line = GM->TalkText();
	if (Line != TalkShown) { TalkShown = Line; TalkSince = Now; }
	const float Bar = FMath::Max(0.f, (H - W / 2.39f) * 0.5f);
	DrawRect(FLinearColor::Black, 0.f, 0.f, W, Bar);
	DrawRect(FLinearColor::Black, 0.f, H - Bar, W, Bar);

	if (GM->IsChoosing())
	{
		const TArray<FDLChoice> Options = GM->Choices();
		TArray<float> Tall;
		float Sum = 0.f;
		for (const FDLChoice& C : Options)
		{
			float Unused = 0.f;
			Sum += Tall.Add_GetRef(Paragraph(C.Text, 0.f, 0.f, W * 0.62f, Px(26), Paper, false, &Unused) + Px(26) * 0.7f);
		}
		float Y = H - Bar - Sum - 30.f * S;
		if (UDLSettings::Get().Options.bCaptionBackground)
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.19f - 50.f * S, Y - 14.f * S, W * 0.62f + 80.f * S, Sum + 20.f * S);
		for (int32 i = 0; i < Options.Num(); ++i)
		{
			const bool bOn = i == GM->Choice;
			if (bOn) Label(TEXT(">"), W * 0.19f - 28.f * S, Y, Px(26), Gold);
			Paragraph(Options[i].Text, W * 0.19f, Y, W * 0.62f, Px(26), !Options[i].bOpen ? Dim : bOn ? Gold : Paper, false);
			Y += Tall[i];
		}
		Label(TEXT("W / S   choose        E / A   say it"), W - 48.f * S, H - Bar * 0.5f - Px(20) * 0.6f, Px(20), Dim, 1.f);
		return;
	}

	float Wide = 0.f;
	const float LineH = Paragraph(Line, 0.f, 0.f, W * 0.62f, Px(28), Paper, true, &Wide);
	const float Top = H - Bar - LineH - Px(24) * 2.2f - 20.f * S;
	if (UDLSettings::Get().Options.bCaptionBackground)
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), (W - Wide) * 0.5f - 30.f * S, Top - 12.f * S, Wide + 60.f * S, LineH + Px(24) * 1.5f + 24.f * S);
	Label(GM->TalkSpeaker().ToUpper(), W * 0.5f, Top, Px(22), Gold, 0.5f);
	Paragraph(Line, W * 0.19f, Top + Px(24) * 1.5f, W * 0.62f, Px(28), Paper, true);
	if (Now - TalkSince > 0.4f) Label(TEXT("E / A   next"), W - 48.f * S, H - Bar * 0.5f - Px(20) * 0.6f, Px(20), Dim, 1.f);
}

// ---------------------------------------------------------------- the opening

void ADLHUD::DrawIntro(ADLGameMode* GM)
{
	const ADLCinematic* Cam = GM->Cinematic;
	if (!Cam) return;
	const float T = Cam->GetTime(), W = Canvas->ClipX, H = Canvas->ClipY, M = 48.f * S;
	const FLinearColor Black = FLinearColor::Black;

	const bool bScene = GM->Phase == EDLPhase::Scene;
	if (!bScene && T >= ADLCinematic::TitleCardAt)
	{
		DrawRect(Black.CopyWithNewOpacity(FMath::Clamp((T - ADLCinematic::TitleCardAt) / 0.15f, 0.f, 1.f)), 0.f, 0.f, W, H);
		const float A = FMath::Clamp(FMath::Min(T - ADLCinematic::TitleCardAt - 0.2f, ADLCinematic::IntroLength - T) / 0.6f, 0.f, 1.f);
		Label(TEXT("DEAD LEDGER"), W * 0.5f, H * 0.42f, 130.f * S, Gold.CopyWithNewOpacity(A), 0.5f);
		return;
	}

	if (T < 2.f) DrawRect(Black.CopyWithNewOpacity(1.f - T / 2.f), 0.f, 0.f, W, H); // fade in from black

	// 2.39:1 letterbox, sliding in over the first second.
	const float Bar = FMath::Max(0.f, (H - W / 2.39f) * 0.5f) * FMath::Clamp(T, 0.f, 1.f);
	DrawRect(Black, 0.f, 0.f, W, Bar);
	DrawRect(Black, 0.f, H - Bar, W, Bar);

	int32 Typed = 0;
	if (bScene) // the chapter's name, and out to black
	{
		const float A = FMath::Clamp(FMath::Min(T - 0.4f, 4.6f - T) / 0.5f, 0.f, 1.f);
		Label(GM->ChapterTitle(), W * 0.5f, H * 0.4f, 62.f * S, Gold.CopyWithNewOpacity(A), 0.5f);
	}
	for (const FDLCaption& C : Cam->Captions())
	{
		if (T < C.Start || T > C.End) continue;
		const float Alpha = FMath::Clamp(FMath::Min(T - C.Start, C.End - T) / 0.4f, 0.f, 1.f);
		const FString Text(C.Text);
		if (C.bSuper)
		{
			// Place and time cards, top left inside the frame.
			Label(Text.ToUpper(), M * 1.5f, Bar + 40.f * S, Px(28), Gold.CopyWithNewOpacity(Alpha));
			continue;
		}
		// Narration types itself out, like a report on a typewriter.
		const int32 N = FMath::Min(Text.Len(), FMath::FloorToInt((T - C.Start) * 38.f));
		Typed += N;
		const float Top = H - Bar - 150.f * S;
		if (UDLSettings::Get().Options.bCaptionBackground)
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * Alpha), W * 0.17f, Top - 14.f * S, W * 0.66f, 120.f * S);
		Paragraph(Text.Left(N), W * 0.2f, Top, W * 0.6f, Px(28), Paper.CopyWithNewOpacity(Alpha), true);
	}
	Typewriter(Typed);
	if (bScene) DrawRect(Black.CopyWithNewOpacity(FMath::Clamp((T - (Cam->GetSceneLength() - 0.7f)) / 0.6f, 0.f, 1.f)), 0.f, 0.f, W, H);
	if (T > 1.f) Label(TEXT("Skip   Space / A"), W - M, H - Bar * 0.5f - Px(20) * 0.6f, Px(20), Dim, 1.f);
}
