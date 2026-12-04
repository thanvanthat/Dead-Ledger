// The map for ADLHUD: the minimap in play, the full map in the pause menu, and the route along the streets.
#include "DLHUD.h"
#include "Cop.h"
#include "Clue.h"
#include "DLCar.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLSettings.h"
#include "DLStory.h"
#include "RadioReceiver.h"
#include "Suspect.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "TextureResource.h"

using namespace DLUI;

namespace
{
	const FLinearColor CabYellow(1.f, 0.82f, 0.1f), Law(0.35f, 0.62f, 1.f), Night(0.62f, 0.66f, 0.78f), CarGreen(0.3f, 1.f, 0.55f);

	struct FKind { const TCHAR* Kind; const TCHAR* Name; int32 Icon; FLinearColor Color; };
	const FKind GKinds[] = {
		{ TEXT("case"), TEXT("Crime scene"), 29, FLinearColor(1.f, 0.35f, 0.3f) }, { TEXT("police"), TEXT("Police"), 27, Law },
		{ TEXT("law"), TEXT("Courthouse"), 18, Paper }, { TEXT("press"), TEXT("Newspaper"), 19, Paper }, { TEXT("medic"), TEXT("Infirmary"), 20, FLinearColor(1.f, 0.4f, 0.4f) },
		{ TEXT("church"), TEXT("Church"), 21, Paper }, { TEXT("works"), TEXT("Ironworks"), 22, FLinearColor(1.f, 0.6f, 0.25f) }, { TEXT("light"), TEXT("Lighthouse"), 23, Paper },
		{ TEXT("park"), TEXT("Park"), 24, FLinearColor(0.45f, 0.9f, 0.4f) }, { TEXT("rail"), TEXT("Station"), 25, Paper }, { TEXT("bar"), TEXT("Bar"), 26, FLinearColor(1.f, 0.4f, 0.8f) },
		{ TEXT("food"), TEXT("Food"), 28, FLinearColor(1.f, 0.65f, 0.3f) }, { TEXT("home"), TEXT("Lodgings"), 16, Paper }, { TEXT("shop"), TEXT("Shops"), 17, FLinearColor(0.5f, 0.9f, 0.9f) },
		{ TEXT("cab"), TEXT("Cab stand"), 30, CabYellow },
	};
	const FKind& KindOf(const TCHAR* Kind)
	{
		for (const FKind& K : GKinds) if (FCString::Strcmp(K.Kind, Kind) == 0) return K;
		return GKinds[0];
	}

	// Cuts a line down to the part inside Box. False if none of it is.
	bool ClipLine(const FBox2D& Box, FVector2D& A, FVector2D& B)
	{
		double T0 = 0., T1 = 1.;
		const FVector2D D = B - A;
		const double P[4] = { -D.X, D.X, -D.Y, D.Y };
		const double Q[4] = { A.X - Box.Min.X, Box.Max.X - A.X, A.Y - Box.Min.Y, Box.Max.Y - A.Y };
		for (int32 i = 0; i < 4; ++i)
		{
			if (FMath::IsNearlyZero(P[i])) { if (Q[i] < 0.) return false; continue; }
			const double R = Q[i] / P[i];
			if (P[i] < 0.) T0 = FMath::Max(T0, R); else T1 = FMath::Min(T1, R);
		}
		if (T0 > T1) return false;
		B = A + D * T1;
		A = A + D * T0;
		return true;
	}
}

FVector2D FMapView::ToScreen(const FVector2D& World) const
{
	const FVector2D Up(FMath::Cos(Yaw), FMath::Sin(Yaw)), Right(-Up.Y, Up.X), D = World - Centre;
	return Pivot + FVector2D(D | Right, -(D | Up)) * Scale;
}

FVector2D FMapView::ToWorld(const FVector2D& Point) const
{
	const FVector2D Up(FMath::Cos(Yaw), FMath::Sin(Yaw)), Right(-Up.Y, Up.X), D = (Point - Pivot) / Scale;
	return Centre + Right * D.X - Up * D.Y;
}

void ADLHUD::Icon(int32 Index, const FVector2D& At, float Size, const FLinearColor& C)
{
	if (!Icons) return;
	const float U = (Index % 8) / 8.f, V = (Index / 8) / 4.f;
	DrawTexture(Icons, At.X - Size * 0.5f, At.Y - Size * 0.5f, Size, Size, U, V, 1.f / 8.f, 1.f / 4.f, C, BLEND_Translucent);
}

void ADLHUD::Blip(int32 Index, const FVector2D& At, float Size, const FLinearColor& C)
{
	Icon(Index, At, Size * 1.28f, FLinearColor(0.f, 0.f, 0.f, 0.85f)); // dark edge, so it reads on cream streets
	Icon(Index, At + FVector2D(0.f, Size * 0.06f), Size * 1.15f, FLinearColor(0.f, 0.f, 0.f, 0.7f));
	Icon(Index, At, Size, C);
}

void ADLHUD::MapPicture(const FMapView& View, const FLinearColor& Tint)
{
	if (!MapTexture || !MapTexture->GetResource()) return;
	auto Corner = [&](const FVector2D& P) // picture: +y up, +x to the left
	{
		const FVector2D W = View.ToWorld(P);
		return FVector2D((MapMin.X + MapSize - W.X) / MapSize, (MapMin.Y + MapSize - W.Y) / MapSize);
	};
	const FVector2D P[4] = { View.Box.Min, FVector2D(View.Box.Max.X, View.Box.Min.Y), View.Box.Max, FVector2D(View.Box.Min.X, View.Box.Max.Y) };
	TArray<FCanvasUVTri> Tris;
	for (const FIntVector& T : { FIntVector(0, 1, 2), FIntVector(0, 2, 3) })
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = P[T.X]; Tri.V1_Pos = P[T.Y]; Tri.V2_Pos = P[T.Z];
		Tri.V0_UV = Corner(P[T.X]); Tri.V1_UV = Corner(P[T.Y]); Tri.V2_UV = Corner(P[T.Z]);
		Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = Tint;
		Tris.Add(Tri);
	}
	FCanvasTriangleItem Item(Tris, MapTexture->GetResource());
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
}

void ADLHUD::UpdateRoute(const ADLGameMode* GM)
{
	const APawn* Player = GetOwningPawn();
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (!Player || Now < RouteAt) return;
	RouteAt = Now + 0.5f;
	const FVector2D Me(Player->GetActorLocation());
	if (bWaypoint && FVector2D::Distance(Me, Waypoint) < 600.f) bWaypoint = false; // there
	const FVector2D Goal = bWaypoint ? Waypoint : GM->ObjectiveAt();
	RoutePoints.Reset();
	RouteLength = FVector2D::Distance(Me, Goal);
	if (RouteLength < 1200.f) return;
	RoutePoints = DLStory::Route(Me, Goal);
	RouteLength = 0.f;
	for (int32 i = 1; i < RoutePoints.Num(); ++i) RouteLength += FVector2D::Distance(RoutePoints[i - 1], RoutePoints[i]);
}

void ADLHUD::MapMarks(const FMapView& View, const ADLGameMode* GM, bool bFull)
{
	const APawn* Player = GetOwningPawn();
	const float Now = GetWorld()->GetRealTimeSeconds();
	const float K = S * (bFull ? 1.25f : 1.f);
	const FBox2D Inside = View.Box.ExpandBy(-12.f * S);
	auto On = [&](const FVector2D& P) { return Inside.IsInside(P); };
	auto Edge = [&](const FVector2D& P) { return FVector2D(FMath::Clamp(P.X, Inside.Min.X, Inside.Max.X), FMath::Clamp(P.Y, Inside.Min.Y, Inside.Max.Y)); };
	auto Arrow = [&](const FVector2D& P, float YawDegrees, float Len, const FLinearColor& C)
	{
		const float A = FMath::DegreesToRadians(YawDegrees);
		const FVector2D Up(FMath::Cos(View.Yaw), FMath::Sin(View.Yaw)), Right(-Up.Y, Up.X), W(FMath::Cos(A), FMath::Sin(A));
		const FVector2D D(W | Right, -(W | Up)), N(-D.Y, D.X), Back = P - D * Len * 0.35f;
		Tri(P + D * Len, P - D * Len * 0.75f + N * Len * 0.7f, Back, C); // a dart with a notch
		Tri(P + D * Len, P - D * Len * 0.75f - N * Len * 0.7f, Back, C);
	};

	// The way there.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 i = 1; i < RoutePoints.Num(); ++i)
		{
			FVector2D A = View.ToScreen(RoutePoints[i - 1]), B = View.ToScreen(RoutePoints[i]);
			if (!ClipLine(View.Box, A, B)) continue;
			DrawLine(A.X, A.Y, B.X, B.Y, Pass ? Hot : FLinearColor(0.12f, 0.f, 0.06f), (Pass ? 5.f : 8.f) * K);
		}
	}

	HoverName.Reset();
	const FVector2D Cursor = bFull ? MapCursor : FVector2D(-1.e6f);
	float HoverBest = 30.f * S;
	auto Hover = [&](const FVector2D& P, const FString& Name, const FVector2D& Where)
	{
		const float D = FVector2D::Distance(P, Cursor);
		if (D < HoverBest) { HoverBest = D; HoverName = Name; HoverAt = Where; }
	};

	for (TConstArrayView<FDLPlace> List : { DLStory::Places(), DLStory::Cabs() })
	{
		for (const FDLPlace& Place : List)
		{
			const FVector2D P = View.ToScreen(Place.At);
			if (!On(P)) continue;
			const FKind& Kind = KindOf(Place.Kind);
			Blip(Kind.Icon, P, (bFull ? 26.f : 20.f) * S, Kind.Color);
			Hover(P, Kind.Icon == 30 ? FString::Printf(TEXT("Cab stand: %s"), Place.Name) : FString(Place.Name), Place.At);
		}
	}

	// Radio boxes: green; a pulse marks them while a tape is waiting.
	const bool bCalling = GM->IsOnAir() && !GM->HasRecordedCurrent();
	for (TActorIterator<ARadioReceiver> It(GetWorld()); It; ++It)
	{
		const FVector2D P = View.ToScreen(FVector2D(It->GetActorLocation()));
		if (!On(P)) continue;
		DrawRect(FLinearColor::Black, P.X - 6.f * K, P.Y - 6.f * K, 12.f * K, 12.f * K);
		DrawRect(Signal, P.X - 4.5f * K, P.Y - 4.5f * K, 9.f * K, 9.f * K);
		if (bCalling) Ring(P, (8.f + 16.f * FMath::Frac(Now)) * K, Signal.CopyWithNewOpacity(1.f - FMath::Frac(Now)), 2.f * K);
		Hover(P, TEXT("Radio box"), FVector2D(It->GetActorLocation()));
	}

	// People in the story: white diamonds.
	for (TActorIterator<ASuspect> It(GetWorld()); It; ++It)
	{
		const FVector2D P = View.ToScreen(FVector2D(It->GetActorLocation()));
		if (!On(P)) continue;
		for (const float R : { 10.f * K, 7.f * K })
		{
			const FLinearColor C = R > 8.f * K ? FLinearColor::Black : FLinearColor::White;
			Tri(P + FVector2D(0, -R), P + FVector2D(R, 0), P + FVector2D(0, R), C);
			Tri(P + FVector2D(0, -R), P + FVector2D(-R, 0), P + FVector2D(0, R), C);
		}
		Hover(P, It->DisplayName, FVector2D(It->GetActorLocation()));
	}

	if (Player)
	{
		const ADLCharacter* Me = Cast<ADLCharacter>(Player);
		const float ClueRange = Me && Me->LensLeft() > 0.f ? 4000.f : 1500.f;
		for (TActorIterator<AClue> It(GetWorld()); It; ++It) // a clue glints once you're close
		{
			const FVector2D P = View.ToScreen(FVector2D(It->GetActorLocation()));
			if (It->IsEvidence() && On(P) && FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()) < ClueRange) Blip(6, P, 18.f * K, Gold);
		}
	}

	for (TActorIterator<ACop> It(GetWorld()); It; ++It)
	{
		const FVector2D P = View.ToScreen(FVector2D(It->GetActorLocation()));
		const bool bShow = Player && FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()) < (GM->Heat.IsWanted() ? 9000.f : 3000.f);
		if (!bShow || It->IsDead() || !On(P)) continue;
		Arrow(P, It->GetActorRotation().Yaw, 10.f * K, FLinearColor::Black);
		Arrow(P, It->GetActorRotation().Yaw, 8.f * K, GM->Heat.IsWanted() && FMath::Frac(Now * 2.f) < 0.5f ? Blood : Law);
	}

	// Your car while you're out of it: always on the map, at its edge if need be.
	const ADLCharacter* Me = Cast<ADLCharacter>(Player);
	for (TActorIterator<ADLCar> It(GetWorld()); It; ++It)
	{
		if (Me && Me->GetCar() == *It) continue; // you're in it: your arrow is the car
		const FVector2D P = View.ToScreen(FVector2D(It->GetActorLocation()));
		Blip(30, Edge(P), (bFull ? 26.f : 22.f) * S, CarGreen);
		Hover(P, TEXT("Your car"), FVector2D(It->GetActorLocation()));
	}

	// Where the story goes next, and your own mark: always on the map, at its edge if need be.
	const FVector2D Goal = View.ToScreen(GM->ObjectiveAt());
	Ring(Edge(Goal), 17.f * K, FLinearColor::Black, 6.f * K);
	Ring(Edge(Goal), 17.f * K, Gold, 3.f * K);
	Blip(29, Edge(Goal), 22.f * K, Gold);
	Hover(Goal, GM->ChapterTitle(), GM->ObjectiveAt());
	if (bWaypoint) Blip(31, Edge(View.ToScreen(Waypoint)) - FVector2D(0.f, 12.f * K), 30.f * K, Hot);

	if (Player)
	{
		const FVector2D P = View.ToScreen(FVector2D(Player->GetActorLocation()));
		const float Yaw = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Player->GetActorRotation().Yaw;
		if (!bFull || On(P))
		{
			Arrow(P, Yaw, 16.f * K, FLinearColor::Black);
			Arrow(P, Yaw, 12.5f * K, FLinearColor::White);
		}
	}
}

void ADLHUD::DrawMinimap(const ADLGameMode* GM, const ADLCharacter* Player)
{
	UpdateRoute(GM);
	const float M = 32.f * S, BarH = 10.f * S, Now = GetWorld()->GetTimeSeconds();
	const FVector2D Size(390.f * S, 236.f * S);
	FMapView View;
	View.Box = FBox2D(FVector2D(M, Canvas->ClipY - M - Size.Y - BarH * 2.f), FVector2D(M + Size.X, Canvas->ClipY - M - BarH * 2.f));
	View.Pivot = FVector2D(View.Box.GetCenter().X, View.Box.Min.Y + Size.Y * 0.62f); // you see further ahead than behind
	View.Centre = FVector2D(Player->GetActorLocation());
	View.Scale = Size.Y / (Player->GetVelocity().Size2D() > 450.f ? 9500.f : 7500.f);
	View.Scale = MiniScale = MiniScale <= 0.f ? View.Scale : FMath::FInterpTo(MiniScale, View.Scale, GetWorld()->GetDeltaSeconds(), 2.f);
	View.Yaw = FMath::DegreesToRadians(PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : 90.f);

	const bool bWanted = GM->Heat.IsWanted();
	const float B = 4.f * S;
	const FLinearColor Frame = bWanted && FMath::Frac(Now * 1.5f) < 0.5f ? Blood : bWanted ? Law : FLinearColor(0.f, 0.f, 0.f, 0.9f);
	DrawRect(Frame, View.Box.Min.X - B, View.Box.Min.Y - B, Size.X + B * 2.f, Size.Y + B * 2.f + BarH + 6.f * S);
	MapPicture(View, Night);
	MapMarks(View, GM, false);

	// North, on the edge.
	const FVector2D N = View.ToScreen(View.Centre + FVector2D(0.f, 1.e5f)) - View.Pivot;
	const FVector2D NDir = N.GetSafeNormal();
	const FBox2D Rim = View.Box.ExpandBy(-11.f * S);
	double T = 1.e9;
	if (FMath::Abs(NDir.X) > 0.001f) T = FMath::Min(T, ((NDir.X > 0.f ? Rim.Max.X : Rim.Min.X) - View.Pivot.X) / NDir.X);
	if (FMath::Abs(NDir.Y) > 0.001f) T = FMath::Min(T, ((NDir.Y > 0.f ? Rim.Max.Y : Rim.Min.Y) - View.Pivot.Y) / NDir.Y);
	const FVector2D NP = View.Pivot + NDir * T;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), NP.X - 10.f * S, NP.Y - 10.f * S, 20.f * S, 20.f * S);
	Label(TEXT("N"), NP.X, NP.Y - 11.f * S, 19.f * S, FLinearColor::White, 0.5f);

	// Health (green) and heat (red), under the map.
	const float BY = View.Box.Max.Y + 4.f * S, Half = Size.X * 0.5f - 2.f * S;
	const bool bHurt = Player->Health < 35.f;
	DrawRect(FLinearColor(0.03f, 0.08f, 0.04f), View.Box.Min.X, BY, Half, BarH);
	DrawRect(bHurt && FMath::Frac(Now * 2.f) < 0.5f ? Blood : FLinearColor(0.35f, 0.75f, 0.4f), View.Box.Min.X, BY, Half * FMath::Clamp(Player->Health / 100.f, 0.f, 1.f), BarH);
	DrawRect(FLinearColor(0.08f, 0.03f, 0.03f), View.Box.Max.X - Half, BY, Half, BarH);
	DrawRect(bWanted ? Blood : FLinearColor(0.9f, 0.6f, 0.2f), View.Box.Max.X - Half, BY, Half * GM->Heat.Value / FHeat::Max, BarH);
}

void ADLHUD::DrawFullMap(const ADLGameMode* GM, const FBox2D& Box, bool bFree)
{
	const APawn* Player = GetOwningPawn();
	RouteAt = 0.f;
	UpdateRoute(GM);
	if (MapZoom <= 0.f) // just opened: on you
	{
		MapZoom = 2.4f;
		if (Player) MapCentre = FVector2D(Player->GetActorLocation());
	}
	FMapView View;
	View.Box = Box;
	View.Pivot = Box.GetCenter();
	View.Yaw = HALF_PI; // north up
	View.Scale = Box.GetSize().Y / MapSize * MapZoom;
	float MX = 0.f, MY = 0.f;
	const bool bMouse = PlayerOwner && PlayerOwner->GetMousePosition(MX, MY);
	if (bFree && PlayerOwner)
	{
		const float Dt = FMath::Min(0.1f, FApp::GetDeltaTime());
		auto Down = [this](const FKey& Key) { return PlayerOwner->IsInputKeyDown(Key) ? 1.f : 0.f; };
		FVector2D Pan(Down(EKeys::D) + Down(EKeys::Right) - Down(EKeys::A) - Down(EKeys::Left), Down(EKeys::W) + Down(EKeys::Up) - Down(EKeys::S) - Down(EKeys::Down));
		const FVector2D Stick(PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
		if (Stick.Size() > 0.2f) { Pan += Stick; bMapMouse = false; }
		if (bMouse && !FVector2D(MX, MY).Equals(MapMouse, 1.f))
		{
			bMapMouse = true;
			if (Down(EKeys::RightMouseButton) > 0.f || Down(EKeys::MiddleMouseButton) > 0.f)
				MapCentre += FVector2D(MX - MapMouse.X, MY - MapMouse.Y) / View.Scale; // drag: +x is to the left, +y is up
		}
		MapCentre += FVector2D(-Pan.X, Pan.Y) * (900.f * S * Dt / View.Scale);
		MapMouse = FVector2D(MX, MY);
	}
	const FVector2D MapMax = MapMin + FVector2D(MapSize);
	MapCentre = FVector2D(FMath::Clamp(MapCentre.X, MapMin.X, MapMax.X), FMath::Clamp(MapCentre.Y, MapMin.Y, MapMax.Y));
	View.Centre = MapCentre;
	MapCursor = bFree && bMapMouse && bMouse ? FVector2D(MX, MY) : View.Pivot;
	MapPointed = View.ToWorld(MapCursor);

	DrawRect(FLinearColor(0.01f, 0.06f, 0.09f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
	MapPicture(View, FLinearColor::White);

	for (const FDLPlace& D : DLStory::Districts())
	{
		const FVector2D P = View.ToScreen(D.At);
		if (!Box.IsInside(P)) continue;
		const float Size = FMath::Clamp(22.f * MapZoom / 1.6f, 18.f, 44.f) * S;
		const FString Name = FString(D.Name).ToUpper();
		for (const FVector2D& O : { FVector2D(-1, -1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(1, 1) }) Label(Name, P.X + O.X * 2.f * S, P.Y - Size * 0.5f + O.Y * 2.f * S, Size, FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.5f);
		Label(Name, P.X, P.Y - Size * 0.5f, Size, FLinearColor(1.f, 0.97f, 0.9f), 0.5f);
	}
	MapMarks(View, GM, true);

	if (!bFree) return;
	if (!bMapMouse) // the gamepad's cross
	{
		const FVector2D C = View.Pivot;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FLinearColor Col = Pass ? FLinearColor::White : FLinearColor::Black;
			const float W = (Pass ? 2.f : 5.f) * S;
			DrawLine(C.X - 26.f * S, C.Y, C.X - 8.f * S, C.Y, Col, W); DrawLine(C.X + 8.f * S, C.Y, C.X + 26.f * S, C.Y, Col, W);
			DrawLine(C.X, C.Y - 26.f * S, C.X, C.Y - 8.f * S, Col, W); DrawLine(C.X, C.Y + 8.f * S, C.X, C.Y + 26.f * S, Col, W);
		}
	}
	if (!HoverName.IsEmpty())
	{
		const float D = Player ? FVector2D::Distance(FVector2D(Player->GetActorLocation()), HoverAt) / 100.f : 0.f;
		const FString Text = FString::Printf(TEXT("%s   %d m"), *HoverName, FMath::RoundToInt(D));
		const float W = LabelWidth(Text, Px(22)) + 28.f * S;
		const FVector2D At(FMath::Min(MapCursor.X + 22.f * S, Box.Max.X - W), MapCursor.Y + 16.f * S);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), At.X, At.Y, W, Px(22) * 1.7f);
		DrawRect(Hot, At.X, At.Y, 4.f * S, Px(22) * 1.7f);
		Label(Text, At.X + 16.f * S, At.Y + Px(22) * 0.28f, Px(22), FLinearColor::White);
	}

	// What the signs mean, and what to do next.
	const float LW = 330.f * S, LX = Box.Max.X - LW - 28.f * S, Row = Px(20) * 1.5f;
	float LY = Box.Min.Y + 130.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), LX, LY, LW, Row * (UE_ARRAY_COUNT(GKinds) + 5.4f));
	DrawRect(Hot, LX, LY, LW, 4.f * S);
	LY += Row * 0.5f;
	auto Entry = [&](int32 Index, const TCHAR* Name, const FLinearColor& C)
	{
		Blip(Index, FVector2D(LX + 34.f * S, LY + Px(20) * 0.55f), 22.f * S, C);
		Label(Name, LX + 66.f * S, LY, Px(20), Paper);
		LY += Row;
	};
	Entry(29, TEXT("Where the case goes next"), Gold);
	Entry(31, TEXT("Your mark"), Hot);
	Entry(30, TEXT("Your car"), CarGreen);
	for (const FKind& K : GKinds) Entry(K.Icon, K.Name, K.Color);
	DrawRect(Signal, LX + 29.f * S, LY + Px(20) * 0.3f, 11.f * S, 11.f * S); Label(TEXT("Radio box"), LX + 66.f * S, LY, Px(20), Paper); LY += Row;
	const FVector2D P(LX + 34.f * S, LY + Px(20) * 0.55f);
	Tri(P + FVector2D(0, -8.f * S), P + FVector2D(8.f * S, 0), P + FVector2D(0, 8.f * S), FLinearColor::White); Tri(P + FVector2D(0, -8.f * S), P + FVector2D(-8.f * S, 0), P + FVector2D(0, 8.f * S), FLinearColor::White);
	Label(TEXT("Someone to talk to"), LX + 66.f * S, LY, Px(20), Paper);

	const float CW = 560.f * S, CX = Box.Min.X + 28.f * S, CY = Box.Min.Y + 130.f * S;
	float Wide = 0.f;
	const float Bottom = Paragraph(GM->Objective(), CX + 22.f * S, CY + Px(24) * 2.f, CW - 44.f * S, Px(20), Paper, false, &Wide);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), CX, CY, CW, Bottom - CY + Px(20) * 2.2f);
	DrawRect(Gold, CX, CY, CW, 4.f * S);
	Label(GM->ChapterTitle(), CX + 22.f * S, CY + 16.f * S, Px(22), Gold);
	Paragraph(GM->Objective(), CX + 22.f * S, CY + Px(24) * 2.f, CW - 44.f * S, Px(20), Paper, false);
	Label(FString::Printf(TEXT("%s: %d m by road"), bWaypoint ? TEXT("Your mark") : TEXT("Next"), FMath::RoundToInt(RouteLength / 100.f)), CX + 22.f * S, Bottom + Px(20) * 0.4f, Px(20), Hot);
}

void ADLHUD::MapMark()
{
	// Marking the same spot again takes the mark away.
	if (bWaypoint && FVector2D::Distance(Waypoint, MapPointed) < 1200.f) bWaypoint = false;
	else { bWaypoint = true; Waypoint = HoverName.IsEmpty() ? MapPointed : HoverAt; }
	RouteAt = 0.f;
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Ui(TEXT("UI_Accept"));
}
