#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DLHUD.generated.h"

class ADLCharacter;
class ADLGameMode;
class UTexture2D;
enum class EDLMenuInput : uint8;

namespace DLUI
{
	// Text colours, all at least 4.5:1 on the near-black panels.
	inline const FLinearColor Gold(1.f, 0.78f, 0.35f);
	inline const FLinearColor Paper(0.88f, 0.88f, 0.84f);
	inline const FLinearColor Dim(0.6f, 0.6f, 0.6f);
	inline const FLinearColor Blood(0.95f, 0.2f, 0.2f);
	inline const FLinearColor Signal(0.3f, 1.f, 0.4f);
	// Canvas tiles come out much lighter than their linear value, so panels are plain black.
	inline const FLinearColor Panel(0.f, 0.f, 0.f, 0.84f);

	inline const FLinearColor Hot(1.f, 0.12f, 0.45f); // the route, your mark

	// What the picture from Tools/City/layout.py covers. +y (north) is up, +x is to the left.
	inline const FVector2D MapMin(-48000.f, -25000.f);
	inline constexpr float MapSize = 96000.f;

	struct FMapView
	{
		FBox2D Box = FBox2D(ForceInit);               // on screen
		FVector2D Pivot = FVector2D::ZeroVector;      // the screen point that shows Centre
		FVector2D Centre = FVector2D::ZeroVector;     // world
		float Scale = 0.01f;                          // pixels per cm
		float Yaw = HALF_PI;                          // the world direction that points up
		FVector2D ToScreen(const FVector2D& World) const;
		FVector2D ToWorld(const FVector2D& Point) const;
	};

	struct FTile // one thing in the satchel
	{
		FName Id;
		int32 Icon = 0, Count = 0, Section = 0;       // 0 supplies, 1 evidence, 2 tapes and conclusions
		FString Name, Text;
		FBox2D Box = FBox2D(ForceInit);
	};

	// Menu data (kept out of the UCLASS body so UHT never has to parse it).
	enum class EScreen : uint8 { Title, Options, Pause, Confirm, Cabs };
	enum class ERowKind : uint8 { Header, Button, Slider, Choice };
	struct FRow
	{
		ERowKind Kind = ERowKind::Button;
		FString Label;
		TFunction<void()> Press;
		TFunction<float()> GetF;
		TFunction<void(float)> SetF;
		float Min = 0.f, Max = 1.f, Step = 0.1f;
		TFunction<FString(float)> Show;
		TArray<FString> Options;
		TFunction<int32()> GetI;
		TFunction<void(int32)> SetI;
		FBox2D Box = FBox2D(ForceInit);       // whole row, for hover and click
		FBox2D ValueBox = FBox2D(ForceInit);  // slider track / choice value
	};
	struct FEntry { EScreen Screen = EScreen::Title; int32 Tab = 0; int32 Focus = 0; };
}

// Everything on screen, drawn with Canvas (no widget assets):
//  - DLHUD.cpp: the investigation HUD, the letterbox and captions of the opening, scenes and talks.
//  - DLMap.cpp: minimap, full map, route.   - DLSatchel.cpp: the satchel and the quick wheel.
//  - DLMenu.cpp: title, pause (tabs: case file, map, satchel, settings, customize), options, cabs, confirm.
// Menus are a screen stack: only the top screen takes input, and popping restores the screen
// below with its tab and focus. Keyboard, mouse and gamepad all drive the same rows.
// UI is laid out at 1080p and scaled by S = height / 1080; body text never goes below 22 px.
// ponytail: Canvas, not UMG/CommonUI. Fine for this many screens; move to CommonUI for
// localization, animation and console certification.
UCLASS()
class DEADLEDGER_API ADLHUD : public AHUD
{
	GENERATED_BODY()

public:
	ADLHUD();
	virtual void DrawHUD() override;

	bool IsMenuOpen() const { return Stack.Num() > 0; }
	bool WantsMenuInput() const;   // menu open, or a scene is playing (skip, next line)
	bool IsWheelOpen() const { return bWheel; }
	void OpenCabs(const FString& From);
	void MenuInput(EDLMenuInput In);

private:
	// ---- text and shapes (DLHUD.cpp)
	float S = 1.f;
	float Px(float AtTenEighty) const;        // body-text size: UI scale x the player's text size
	void Label(const FString& T, float X, float Y, float SizePx, const FLinearColor& C, float AlignX = 0.f);
	float LabelWidth(const FString& T, float SizePx);
	float Paragraph(const FString& T, float X, float Y, float MaxW, float SizePx, const FLinearColor& C, bool bCentre, float* MeasureOnly = nullptr); // MeasureOnly: draws nothing, gets the widest line
	void Tri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Col);
	void Bar(float X, float Y, float W, float Fraction, const FLinearColor& Fill, const FString& Caption);
	void Crosshair(float X, float Y, float Scale);

	void DrawPlaying(ADLGameMode* GM);
	void DrawIntro(ADLGameMode* GM);
	void DrawTalk(ADLGameMode* GM);
	void DrawLens(const ADLCharacter* Player);
	void Typewriter(int32 Letters);
	void Ring(const FVector2D& C, float R, const FLinearColor& Col, float Thickness);
	void Icon(int32 Index, const FVector2D& At, float Size, const FLinearColor& C);  // a cell of T_Icons
	void Blip(int32 Index, const FVector2D& At, float Size, const FLinearColor& C);  // the same with a dark edge
	bool InkText = false;                     // dark text on paper: no shadow
	float TalkSince = 0.f;
	FString TalkShown;

	// ---- map (DLMap.cpp)
	void MapPicture(const DLUI::FMapView& View, const FLinearColor& Tint);
	void MapMarks(const DLUI::FMapView& View, const ADLGameMode* GM, bool bFull);
	void DrawMinimap(const ADLGameMode* GM, const ADLCharacter* Player);
	void DrawFullMap(const ADLGameMode* GM, const FBox2D& Box, bool bFree); // bFree: pan, zoom and mark
	void UpdateRoute(const ADLGameMode* GM);
	void MapMark();
	UPROPERTY() TObjectPtr<UTexture2D> MapTexture;
	UPROPERTY() TObjectPtr<UTexture2D> Icons;
	TArray<FVector2D> RoutePoints;
	float RouteAt = 0.f, RouteLength = 0.f, MapZoom = 0.f, MiniScale = 0.f;
	FVector2D Waypoint = FVector2D::ZeroVector, MapCentre = FVector2D::ZeroVector, MapMouse = FVector2D::ZeroVector;
	FVector2D MapCursor = FVector2D::ZeroVector, MapPointed = FVector2D::ZeroVector, HoverAt = FVector2D::ZeroVector;
	FString HoverName;
	bool bWaypoint = false, bMapMouse = false;

	// ---- satchel (DLSatchel.cpp)
	void FillSatchel(const ADLGameMode* GM);
	void DrawSatchel(ADLGameMode* GM, const FBox2D& Area);
	void SatchelAccept(ADLGameMode* GM);
	void SatchelMove(int32 DX, int32 DY, ADLGameMode* GM);
	bool SatchelBack();            // true if there was something to put away
	void DrawWheel(ADLGameMode* GM);
	TArray<DLUI::FTile> Tiles;
	FName Board;                   // the clue held up against another
	bool bDecoding = false, bWheel = false;
	double OpenedAt = 0.;        // the press that opens a screen must not also move in it
	int32 Shift = 0, WheelPick = INDEX_NONE;
	FVector2D WheelAim = FVector2D::ZeroVector;
	FString SatchelNote, CabFrom;

	// ---- menus (DLMenu.cpp)
	using EScreen = DLUI::EScreen;
	using FRow = DLUI::FRow;
	using FEntry = DLUI::FEntry;
	using FTile = DLUI::FTile;

	TArray<FEntry> Stack;
	TArray<FRow> Rows;
	TArray<FBox2D> TabBoxes;
	float Scroll = 0.f;
	FVector2D LastMouse = FVector2D::ZeroVector;
	FString ConfirmText;
	TFunction<void()> ConfirmYes;
	bool bPreviewing = false;
	int32 TypedChars = 0;

	FEntry& Top() { return Stack.Last(); }
	TArray<FString> Tabs(EScreen Screen) const;
	FString TabName() const;
	void Push(EScreen Screen, int32 Tab = 0);
	void Pop();
	void OpenPause(int32 Tab);
	void CloseAll();
	void Confirm(const FString& Question, TFunction<void()> Yes);
	void Rebuild();
	void AddSettingsRows();
	void AddCustomizeRows();
	void MoveFocus(int32 Dir);
	void Change(FRow& Row, int32 Dir); // Dir 0 = accept, -1/+1 = left/right
	void Click(const FVector2D& Mouse);
	void UpdatePreview(ADLGameMode* GM);
	void DrawMenu(ADLGameMode* GM);
	void DrawRows(const FBox2D& Area);
	void DrawCaseFile(ADLGameMode* GM, const FBox2D& Area);
};
