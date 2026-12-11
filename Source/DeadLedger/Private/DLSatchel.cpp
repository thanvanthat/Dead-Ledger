// The satchel for ADLHUD: the full screen (supplies, evidence, conclusions, ciphers) and the quick wheel on Tab.
#include "DLHUD.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLPlayerController.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"

using namespace DLUI;

static void SatchelSound(const UObject* Context, const TCHAR* Name)
{
	if (UDLAudio* Audio = UDLAudio::Get(Context)) Audio->Ui(Name);
}

static const FDLCipher* CipherOn(FName Card)
{
	return DLStory::Ciphers().FindByPredicate([Card](const FDLCipher& C) { return C.Card == Card; });
}

void ADLHUD::FillSatchel(const ADLGameMode* GM)
{
	TArray<FTile> Old = MoveTemp(Tiles);
	Tiles.Reset();
	auto Add = [this](FName Id, int32 IconIndex, const TCHAR* Name, const TCHAR* Text, int32 Count, int32 Section)
	{
		FTile& T = Tiles.AddDefaulted_GetRef();
		T.Id = Id; T.Icon = IconIndex; T.Name = Name; T.Text = Text; T.Count = Count; T.Section = Section;
	};
	for (const FDLItem& I : DLStory::Items()) Add(I.Id, I.Icon, I.Name, I.Text, GM->Satchel.Num(I.Id), 0);
	for (const FName& Id : GM->Known) if (const FDLClue* C = DLStory::Clue(Id)) Add(Id, C->Icon, C->Name, C->Text, 1, 1);
	for (const FDLTape& T : DLStory::Tapes()) if (GM->Knows(T.Id)) Add(T.Id, 10, T.Name, T.Text, 1, 2);
	for (const FDLDeduction& D : DLStory::Deductions()) if (GM->Knows(D.Id)) Add(D.Id, 6, D.Name, D.Text, 1, 2);
	for (const FDLLie& L : DLStory::Lies()) // statements Locke has heard, and whether they held
	{
		if (!L.Heard.ContainsByPredicate([GM](FName H) { return GM->Knows(H); })) continue;
		const FDLAsk* Catch = DLStory::AsksFor(L.Talk)[0];
		const FDLClue* By = DLStory::Clue(Catch->Shows);
		const FDLClue* Got = DLStory::Clue(Catch->Gives);
		const FString State = GM->Knows(L.Talk) ? FString::Printf(TEXT("BROKEN by the %s. What they admitted is in your evidence: %s."), By->Name, Got->Name)
			: GM->Knows(By->Id) ? FString(TEXT("You have something that says otherwise. Talk to them again."))
			: FString(TEXT("Nothing says otherwise. Yet."));
		FTile& T = Tiles.AddDefaulted_GetRef();
		T.Id = L.Talk; T.Icon = 11; T.Name = TEXT("A statement"); T.Text = FString(L.Said) + TEXT("\n\n") + State; T.Count = 1; T.Section = 2;
	}
	for (FTile& T : Tiles) if (const FTile* Was = Old.FindByPredicate([&T](const FTile& O) { return O.Id == T.Id; })) T.Box = Was->Box;
}

void ADLHUD::DrawSatchel(ADLGameMode* GM, const FBox2D& Area)
{
	FillSatchel(GM);
	int32& Focus = Top().Focus;
	Focus = FMath::Clamp(Focus, 0, Tiles.Num() - 1);

	const float Cell = 104.f * S, Gap = 10.f * S;
	const int32 Cols = 8;
	const float GridW = Cols * (Cell + Gap);
	static const TCHAR* Titles[] = { TEXT("SUPPLIES"), TEXT("EVIDENCE"), TEXT("TAPES, STATEMENTS AND CONCLUSIONS") };
	float Y = Area.Min.Y;
	for (int32 Section = 0; Section < 3; ++Section)
	{
		Label(Titles[Section], Area.Min.X, Y, Px(20), Gold);
		Y += Px(20) * 1.6f;
		int32 N = 0;
		for (int32 i = 0; i < Tiles.Num(); ++i)
		{
			FTile& T = Tiles[i];
			if (T.Section != Section) continue;
			const FVector2D At(Area.Min.X + (N % Cols) * (Cell + Gap), Y + (N / Cols) * (Cell + Gap));
			T.Box = FBox2D(At, At + FVector2D(Cell));
			++N;
			const bool bFocus = i == Focus, bEmpty = T.Count == 0, bPicked = T.Id == Board;
			DrawRect(FLinearColor(0.075f, 0.055f, 0.035f, bEmpty ? 0.35f : 0.9f), At.X, At.Y, Cell, Cell); // worn leather
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), At.X + 4.f * S, At.Y + 4.f * S, Cell - 8.f * S, Cell - 8.f * S);
			Icon(T.Icon, At + FVector2D(Cell * 0.5f), Cell * 0.62f, bEmpty ? Dim.CopyWithNewOpacity(0.25f) : bFocus ? Gold : Paper);
			if (T.Section == 0 && DLStory::Item(T.Id)->Max > 1)
			{
				const FString Count = FString::FromInt(T.Count);
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), At.X + Cell - LabelWidth(Count, Px(20)) - 14.f * S, At.Y + Cell - Px(20) * 1.4f, LabelWidth(Count, Px(20)) + 14.f * S, Px(20) * 1.4f);
				Label(Count, At.X + Cell - 7.f * S, At.Y + Cell - Px(20) * 1.3f, Px(20), bEmpty ? Dim : Paper, 1.f);
			}
			const FDLCipher* Code = CipherOn(T.Id);
			if (Code && !GM->Knows(Code->Id)) // a card still in cipher
			{
				DrawRect(Blood, At.X + Cell - 26.f * S, At.Y, 26.f * S, 26.f * S);
				Label(TEXT("?"), At.X + Cell - 13.f * S, At.Y, 22.f * S, FLinearColor::White, 0.5f);
			}
			if (bFocus || bPicked)
			{
				const FLinearColor C = bFocus ? Gold : Hot;
				const float B = 3.f * S;
				DrawRect(C, At.X, At.Y, Cell, B); DrawRect(C, At.X, At.Y + Cell - B, Cell, B);
				DrawRect(C, At.X, At.Y, B, Cell); DrawRect(C, At.X + Cell - B, At.Y, B, Cell);
			}
		}
		if (N == 0)
		{
			Label(Section == 1 ? TEXT("Nothing yet.") : TEXT("Record the Night Caller, and put two clues together."), Area.Min.X, Y, Px(20), Dim);
			Y += Px(20) * 2.f;
		}
		else Y += ((N - 1) / Cols + 1) * (Cell + Gap) + 10.f * S;
	}

	// The page on the right: what you're looking at.
	const float X = Area.Min.X + GridW + 40.f * S, W = Area.Max.X - X;
	DrawRect(FLinearColor(0.62f, 0.54f, 0.40f, 0.95f), X, Area.Min.Y, W, Area.GetSize().Y); // old paper
	DrawRect(FLinearColor(0.35f, 0.02f, 0.02f), X + 24.f * S, Area.Min.Y + Px(30) * 1.9f, W - 48.f * S, 2.f * S); // ruled twice, in red
	DrawRect(FLinearColor(0.35f, 0.02f, 0.02f), X + 24.f * S, Area.Min.Y + Px(30) * 1.9f + 6.f * S, W - 48.f * S, 2.f * S);
	if (!Tiles.IsValidIndex(Focus)) return;
	const FTile& T = Tiles[Focus];
	const FLinearColor Ink(0.02f, 0.015f, 0.01f), Soft(0.10f, 0.07f, 0.04f);
	const float PX = X + 28.f * S, PW = W - 56.f * S;
	auto Write = [&](const FString& Text, float& At, float Size, const FLinearColor& C) { InkText = true; At = Paragraph(Text, PX, At, PW, Size, C, false); InkText = false; };
	float PY = Area.Min.Y + 22.f * S;
	Write(T.Name, PY, Px(28), Ink);
	PY = Area.Min.Y + Px(30) * 1.9f + 30.f * S;
	const FDLCipher* Code = CipherOn(T.Id);
	if (!Code || GM->Knows(Code->Id) || !bDecoding) Write(T.Text, PY, Px(22), Ink);
	PY += 14.f * S;

	if (Code)
	{
		const bool bSolved = GM->Knows(Code->Id);
		const FString Cipher = DLStory::Caesar(Code->Plain, Code->Shift);
		if (bDecoding && !bSolved)
		{
			// The wheel: the alphabet outside, yours inside, turned by Shift.
			const FVector2D C(X + W * 0.5f, PY + 200.f * S);
			Ring(C, 178.f * S, Soft, 3.f * S); Ring(C, 138.f * S, Soft, 3.f * S); Ring(C, 98.f * S, Soft, 3.f * S);
			for (int32 k = 0; k < 26; ++k)
			{
				const float A = 2.f * PI * k / 26.f - HALF_PI;
				const FVector2D D(FMath::Cos(A), FMath::Sin(A));
				InkText = true;
				Label(FString::Chr('A' + k), C.X + D.X * 158.f * S, C.Y + D.Y * 158.f * S - 12.f * S, 24.f * S, Ink, 0.5f);
				Label(FString::Chr('A' + (k - Shift + 26) % 26), C.X + D.X * 118.f * S, C.Y + D.Y * 118.f * S - 11.f * S, 22.f * S, FLinearColor(0.35f, 0.02f, 0.02f), 0.5f);
				InkText = false;
			}
			InkText = true;
			Label(FString::FromInt(Shift), C.X, C.Y - 26.f * S, 54.f * S, Ink, 0.5f);
			InkText = false;
			PY = C.Y + 200.f * S;
			Write(DLStory::Caesar(Cipher, -Shift), PY, Px(24), Ink);
			PY += 10.f * S;
			Write(Code->Hint, PY, Px(20), Soft);
		}
		else
		{
			Write(bSolved ? FString(Code->Plain) : Cipher, PY, Px(24), bSolved ? FLinearColor(0.35f, 0.02f, 0.02f) : Ink);
			if (!bSolved) { PY += 12.f * S; Write(Code->Hint, PY, Px(20), Soft); }
		}
	}

	// What it can do, at the foot of the page.
	FString Do;
	if (bDecoding) Do = TEXT("A D  turn the wheel      Esc / B  leave it");
	else if (T.Section == 0) Do = T.Count > 0 && DLStory::Item(T.Id)->bUse ? TEXT("Enter / click  use") : TEXT("");
	else if (Code && !GM->Knows(Code->Id)) Do = TEXT("Enter / click  work the cipher");
	else if (T.Section == 1) Do = Board.IsNone() ? TEXT("Enter / click  hold this up against another clue") : Board == T.Id ? TEXT("Pick a second clue that explains this one") : TEXT("Enter / click  put these two together");
	float Foot = Area.Max.Y - Px(20) * 2.2f;
	InkText = true;
	Label(Do, PX, Foot, Px(20), FLinearColor(0.35f, 0.02f, 0.02f));
	InkText = false;
	if (!SatchelNote.IsEmpty()) { Foot -= Px(22) * 4.2f; Write(SatchelNote, Foot, Px(22), Ink); }
}

void ADLHUD::SatchelAccept(ADLGameMode* GM)
{
	if (!Tiles.IsValidIndex(Top().Focus)) return;
	const FTile T = Tiles[Top().Focus];
	SatchelNote.Reset();
	if (T.Section == 0)
	{
		if (!DLStory::Item(T.Id)->bUse || T.Count == 0) return;
		const bool bUsed = GM->UseItem(T.Id);
		SatchelNote = bUsed ? TEXT("Done.") : GM->Message;
		GM->MessageUntil = 0.f;
		return;
	}
	const FDLCipher* Code = CipherOn(T.Id);
	if (Code && !GM->Knows(Code->Id))
	{
		bDecoding = true;
		Shift = 0;
		SatchelSound(this, TEXT("UI_Accept"));
		return;
	}
	if (T.Section != 1) return;
	if (Board.IsNone()) Board = T.Id;
	else if (Board == T.Id) Board = NAME_None;
	else
	{
		if (GM->Deduce(Board, T.Id)) SatchelNote = GM->Message;
		else SatchelNote = DLStory::Deduce(Board, T.Id) ? TEXT("You have already worked that out.") : TEXT("Those two have nothing to say to each other.");
		Board = NAME_None;
		return;
	}
	SatchelSound(this, TEXT("UI_Move"));
}

void ADLHUD::SatchelMove(int32 DX, int32 DY, ADLGameMode* GM)
{
	if (bDecoding)
	{
		if (DX == 0 || !Tiles.IsValidIndex(Top().Focus)) return;
		Shift = (Shift + DX + 26) % 26;
		SatchelSound(this, TEXT("UI_Type"));
		if (GM->SolveCipher(Tiles[Top().Focus].Id, Shift)) { bDecoding = false; SatchelNote.Reset(); }
		return;
	}
	if (!Tiles.IsValidIndex(Top().Focus)) return;
	const FVector2D From = Tiles[Top().Focus].Box.GetCenter();
	int32 Best = INDEX_NONE;
	double BestCost = TNumericLimits<double>::Max();
	for (int32 i = 0; i < Tiles.Num(); ++i)
	{
		const FVector2D D = Tiles[i].Box.GetCenter() - From;
		const double Along = D.X * DX + D.Y * DY, Off = FMath::Abs(D.X * DY) + FMath::Abs(D.Y * DX);
		if (i == Top().Focus || Along < 1. || (DX != 0 && Off > 1.)) continue;
		const double Cost = Along + Off * 0.4;
		if (Cost < BestCost) { BestCost = Cost; Best = i; }
	}
	if (Best == INDEX_NONE) return;
	Top().Focus = Best;
	SatchelNote.Reset();
	SatchelSound(this, TEXT("UI_Move"));
}

bool ADLHUD::SatchelBack()
{
	if (!bDecoding && Board.IsNone()) return false;
	bDecoding = false;
	Board = NAME_None;
	SatchelSound(this, TEXT("UI_Back"));
	return true;
}

// ---------------------------------------------------------------- the wheel

void ADLHUD::DrawWheel(ADLGameMode* GM)
{
	const bool bHeld = PlayerOwner && GM->IsPlaying() && !IsMenuOpen() && (PlayerOwner->IsInputKeyDown(EKeys::Tab) || PlayerOwner->IsInputKeyDown(EKeys::Gamepad_LeftShoulder));
	TArray<const FDLItem*> Choices;
	for (const FDLItem& I : DLStory::Items()) if (I.bUse) Choices.Add(&I);
	const int32 N = Choices.Num();

	if (bHeld != bWheel)
	{
		bWheel = bHeld;
		UGameplayStatics::SetGlobalTimeDilation(this, bHeld ? 0.12f : 1.f);
		if (bHeld) { WheelPick = INDEX_NONE; WheelAim = FVector2D::ZeroVector; SatchelSound(this, TEXT("UI_Move")); }
		else if (Choices.IsValidIndex(WheelPick) && GM->IsPlaying() && !IsMenuOpen()) GM->UseItem(Choices[WheelPick]->Id);
	}
	if (!bWheel) return;

	float DX = 0.f, DY = 0.f;
	PlayerOwner->GetInputMouseDelta(DX, DY);
	WheelAim = (WheelAim + FVector2D(DX, -DY) * 0.25f).GetClampedToMaxSize(1.f);
	const FVector2D Stick(PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_RightX), -PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
	if (Stick.Size() > 0.4f) WheelAim = Stick;
	if (WheelAim.Size() > 0.35f)
	{
		const float A = FMath::Fmod(FMath::Atan2(WheelAim.Y, WheelAim.X) + HALF_PI + 4.f * PI, 2.f * PI);
		const int32 Pick = FMath::RoundToInt(A / (2.f * PI) * N) % N;
		if (Pick != WheelPick) SatchelSound(this, TEXT("UI_Move"));
		WheelPick = Pick;
	}

	const FVector2D C(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const float R0 = 150.f * S, R1 = 330.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	for (int32 i = 0; i < N; ++i)
	{
		const bool bOn = i == WheelPick, bHave = GM->Satchel.Num(Choices[i]->Id) > 0;
		const float Mid = 2.f * PI * i / N - HALF_PI, Half = PI / N - 0.02f, Out = bOn ? R1 + 14.f * S : R1;
		const FLinearColor Fill = bOn ? FLinearColor(0.42f, 0.06f, 0.05f, 0.92f) : FLinearColor(0.03f, 0.025f, 0.02f, 0.85f);
		for (int32 k = 0; k < 8; ++k)
		{
			const float A0 = Mid - Half + 2.f * Half * k / 8.f, A1 = Mid - Half + 2.f * Half * (k + 1) / 8.f;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			Tri(C + D0 * R0, C + D0 * Out, C + D1 * Out, Fill);
			Tri(C + D0 * R0, C + D1 * Out, C + D1 * R0, Fill);
		}
		const FVector2D P = C + FVector2D(FMath::Cos(Mid), FMath::Sin(Mid)) * (R0 + R1) * 0.5f;
		Icon(Choices[i]->Icon, P, (bOn ? 92.f : 78.f) * S, bHave ? (bOn ? FLinearColor::White : Paper) : Dim.CopyWithNewOpacity(0.3f));
		if (Choices[i]->Max > 1) Label(FString::FromInt(GM->Satchel.Num(Choices[i]->Id)), P.X + 40.f * S, P.Y + 20.f * S, Px(22), bHave ? Gold : Dim, 0.5f);
	}
	if (Choices.IsValidIndex(WheelPick))
	{
		const float Y = Paragraph(Choices[WheelPick]->Name, C.X - 130.f * S, C.Y - 50.f * S, 260.f * S, Px(24), Gold, true);
		Paragraph(Choices[WheelPick]->Text, C.X - 360.f * S, C.Y + R1 + 40.f * S, 720.f * S, Px(22), Paper, true);
		if (Choices[WheelPick]->Id == TEXT("pistol"))
			if (const ADLCharacter* Me = Cast<ADLCharacter>(GetOwningPawn())) Label(FString::Printf(TEXT("%d / %d"), Me->Magazine, GM->Satchel.Num(TEXT("rounds"))), C.X, Y + 4.f * S, Px(24), Paper, 0.5f);
	}
}
