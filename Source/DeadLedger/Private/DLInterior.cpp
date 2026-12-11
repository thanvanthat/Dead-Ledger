#include "DLInterior.h"
#include "DLAudio.h"
#include "DLCharacter.h"
#include "DLGameMode.h"
#include "DLStory.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Somewhere no clue, cab or cop is: the doorway waits here when you aren't at a door.
	const FVector Parked(-90000.0, 90000.0, 0.0);

	struct FBuildingKind { const TCHAR* Mesh; const TCHAR* Name; EDLRoom Room; };
	// The Pier 9 warehouse and the lighthouse are story places with their own insides; they aren't listed.
	const FBuildingKind Kinds[] = {
		{ TEXT("SM_Tenement"), TEXT("the tenement"), EDLRoom::Home }, { TEXT("SM_Walkup"), TEXT("the walk-up"), EDLRoom::Home },
		{ TEXT("SM_Apartments"), TEXT("the apartments"), EDLRoom::Home }, { TEXT("SM_House"), TEXT("the house"), EDLRoom::Home },
		{ TEXT("SM_Hotel"), TEXT("the hotel"), EDLRoom::Home }, { TEXT("SM_GrandHotel"), TEXT("the Grand Hotel"), EDLRoom::Home },
		{ TEXT("SM_Office"), TEXT("the offices"), EDLRoom::Office }, { TEXT("SM_Tower"), TEXT("the tower offices"), EDLRoom::Office },
		{ TEXT("SM_Courthouse"), TEXT("the Courthouse"), EDLRoom::Office }, { TEXT("SM_Precinct9"), TEXT("Precinct 9"), EDLRoom::Office },
		{ TEXT("SM_ShopRow"), TEXT("the shop"), EDLRoom::Shop }, { TEXT("SM_HarborDiner"), TEXT("the Harbor Diner"), EDLRoom::Bar },
		{ TEXT("SM_VelvetRoom"), TEXT("the Velvet Room"), EDLRoom::Bar }, { TEXT("SM_Shed"), TEXT("the shed"), EDLRoom::Store },
		{ TEXT("SM_Church"), TEXT("St. Brannoc's"), EDLRoom::Chapel },
	};

	// What a drawer can hold. Everything here is invented for Saltreach; none of it describes a real person or case.
	struct FPaper { EDLRoom Room; const TCHAR* Title; const TCHAR* Text; };
	const FPaper Papers[] = {
		{ EDLRoom::Home, TEXT("Rent card, Crane House"), TEXT("Paid in full every week since March. In the margin, in pencil: \"too much\", underlined twice.") },
		{ EDLRoom::Home, TEXT("An unsent letter"), TEXT("Ma, the pier work dried up again. Don't send money. There's a doctor at the Infirmary who sees us for nothing on Tuesdays.") },
		{ EDLRoom::Home, TEXT("Pawn receipt"), TEXT("One wedding ring, one wireless set. Redeem by the 30th. The 30th was last month.") },
		{ EDLRoom::Home, TEXT("Newspaper cutting"), TEXT("SLEEPER CASE CLOSED. Confession signed, Inspector praised. Someone has written \"nineteen hours\" beside the photograph.") },
		{ EDLRoom::Home, TEXT("A child's drawing"), TEXT("A lighthouse, a boat, and a tall man carrying a black bag. Under him, in crayon: THE DOCTOR.") },
		{ EDLRoom::Home, TEXT("Telegram"), TEXT("ARRIVING THURSDAY STOP TELL NOBODY AT THE CLUB STOP BURN THIS STOP. It wasn't burned.") },
		{ EDLRoom::Office, TEXT("Unpaid invoice, V. Hale"), TEXT("Bookkeeping, eleven months, unpaid. Victor Hale's signature, and a second one under it, scratched out hard.") },
		{ EDLRoom::Office, TEXT("Typed memo"), TEXT("Re: Crane House accounts. Do not discuss with tenants. Refer all questions to the landlord's physician.") },
		{ EDLRoom::Office, TEXT("Desk diary"), TEXT("Tuesday: Infirmary board, 4 PM. Wednesday: lunch, Velvet Room. Thursday is blank but for two red lines across it.") },
		{ EDLRoom::Office, TEXT("Carbon copy"), TEXT("Three death papers sent on to the coroner. Each says \"accidental drowning\". The same hand signed all three.") },
		{ EDLRoom::Office, TEXT("Ledger slip"), TEXT("\"Line 41, see the second book.\" Payments every month to a badge number. The number has been torn off.") },
		{ EDLRoom::Office, TEXT("Business card"), TEXT("Silas Crane, Property. On the back: \"He knows about the beds. Burn this.\"") },
		{ EDLRoom::Shop, TEXT("Order book"), TEXT("Plain white cards, a box of five hundred, and a bottle of red ink. Collected by a gentleman with a black bag. No name taken.") },
		{ EDLRoom::Shop, TEXT("IOU"), TEXT("Eddie R. owes four weeks of tobacco. Says the pier pays Friday. The pier has said that before.") },
		{ EDLRoom::Shop, TEXT("Lost-and-found tag"), TEXT("One brass pocket watch, engraved \"T. Reyes\". Handed in by a constable. Never collected.") },
		{ EDLRoom::Bar, TEXT("Booking sheet"), TEXT("Victor Hale, table six, every Wednesday. Last Wednesday has been crossed out in red.") },
		{ EDLRoom::Bar, TEXT("A napkin"), TEXT("A telephone number, and under it: \"Pier 9, after close. Bring the books.\"") },
		{ EDLRoom::Bar, TEXT("Set list"), TEXT("Marla Voss, midnight to three. Every song ticked off, as if somebody had been counting the hours for her.") },
		{ EDLRoom::Bar, TEXT("Bar tab"), TEXT("\"Lt. C.\" Eleven months. Never paid. Never asked for.") },
		{ EDLRoom::Store, TEXT("Shipping manifest"), TEXT("Crates for Pier 9. One stamped MEDICAL, DO NOT OPEN, signed for by a doctor.") },
		{ EDLRoom::Store, TEXT("Tide table"), TEXT("High water at 2:10. Three dates are circled: the nights the Sleepers were pulled out of the harbour.") },
		{ EDLRoom::Store, TEXT("Night rota"), TEXT("Eddie Rusk: nights. Tomas Reyes: struck off, \"in custody\". Nobody has been put in his place.") },
		{ EDLRoom::Chapel, TEXT("Collection ledger"), TEXT("Tithes in careful columns. Every week is closed with two red lines, the way a bookkeeper closes a sum.") },
		{ EDLRoom::Chapel, TEXT("Prayer card"), TEXT("For the Sleepers, who had no names in the papers. Three names are written on it by hand.") },
		{ EDLRoom::Chapel, TEXT("Parish notice"), TEXT("The Infirmary thanks the parish for forty beds that winter, and Dr. Ashby for his tireless care.") },
	};
	const TCHAR* Nothing[] = { TEXT("Nothing here but dust."), TEXT("Old newspapers and a dead moth."), TEXT("Empty. Somebody got here first."), TEXT("Buttons, string, a bent spoon. Nothing that matters.") };
	struct FStash { const TCHAR* Item; int32 Count; };
	const FStash Stashes[] = { { TEXT("rounds"), 7 }, { TEXT("bandage"), 1 }, { TEXT("coffee"), 1 }, { TEXT("notes"), 1 } };

	UMaterialInterface* Mat(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/City/Materials/%s.%s"), Name, Name));
	}
}

// ---------------------------------------------------------------- the door

void ADLDoorway::BeginPlay()
{
	AActor::BeginPlay(); // no paint: the doorway is invisible, the building already drew the door
	Mesh->SetVisibility(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FString ADLDoorway::GetPrompt() const
{
	if (bExit) return TEXT("[E] Go back outside");
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	return GM && GM->Heat.IsWanted() ? TEXT("Locked. Not with the police this close.") : TEXT("[E] Go into ") + DisplayName;
}

void ADLDoorway::Interact(ADLCharacter* By, bool bAccuse)
{
	ADLBuildings* B = ADLBuildings::Get(this);
	if (!B || bAccuse) return;
	if (bExit) B->Leave();
	else B->Enter();
}

// ---------------------------------------------------------------- a drawer, a desk, a cupboard

void ADLSearchSpot::BeginPlay()
{
	AActor::BeginPlay();
	Mesh->SetVisibility(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FString ADLSearchSpot::GetPrompt() const
{
	const ADLBuildings* B = ADLBuildings::Get(this);
	static const TCHAR* Verbs[] = { TEXT("[E] Search "), TEXT("[E] Rest on "), TEXT("[E] Read "), TEXT("[E] Open ") };
	if (Use) return Verbs[Use] + DisplayName;
	return (B && B->Searched(Key) ? TEXT("Searched: ") : TEXT("[E] Search ")) + DisplayName;
}

void ADLSearchSpot::Interact(ADLCharacter* By, bool bAccuse)
{
	if (ADLBuildings* B = ADLBuildings::Get(this); B && !bAccuse) B->Search(this);
}

// ---------------------------------------------------------------- the city's doors

ADLBuildings::ADLBuildings()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cube = CubeMesh.Object;
}

ADLBuildings* ADLBuildings::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	for (TActorIterator<ADLBuildings> It(const_cast<UWorld*>(World)); It; ++It) return *It;
	return nullptr;
}

bool ADLBuildings::IsInside(const UObject* WorldContext)
{
	const ADLBuildings* B = Get(WorldContext);
	return B && B->bInside;
}

bool ADLBuildings::Home(const UObject* WorldContext, FVector2D& Out)
{
	const ADLBuildings* B = Get(WorldContext);
	if (!B || !B->bHomeFound) return false;
	Out = B->HomeAt;
	return true;
}

void ADLBuildings::FindHome()
{
	// The lodging house nearest Precinct 9: a short walk to work, and to the car.
	const FVector2D Precinct(-2000.f, -400.f);
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Comps(*It);
		for (const UStaticMeshComponent* C : Comps)
		{
			const FString Mesh = C->GetStaticMesh() ? C->GetStaticMesh()->GetName() : FString();
			if (!Mesh.StartsWith(TEXT("SM_Tenement")) && !Mesh.StartsWith(TEXT("SM_Walkup")) && !Mesh.StartsWith(TEXT("SM_Apartments"))) continue;
			auto Try = [&](const FVector& Where) { if (const float D = FVector2D::Distance(FVector2D(Where), Precinct); D < Best) { Best = D; HomeAt = FVector2D(Where); bHomeFound = true; } };
			if (const UInstancedStaticMeshComponent* Copies = Cast<UInstancedStaticMeshComponent>(C))
				for (int32 i = 0; i < Copies->GetInstanceCount(); ++i) { FTransform T; Copies->GetInstanceTransform(i, T, true); Try(T.GetLocation()); }
			else Try(C->Bounds.Origin); // a hand-built block's pivot can be anywhere
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Locke's rooms: %s"), bHomeFound ? *HomeAt.ToString() : TEXT("none"));
}

void ADLBuildings::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Door)
	{
		Door = GetWorld()->SpawnActor<ADLDoorway>(Parked, FRotator::ZeroRotator);
		return;
	}
	if (!bHomeLooked && GetWorld()->GetTimeSeconds() > 1.f) { bHomeLooked = true; FindHome(); } // once, when the city is in
	if (bInside || (NextLook -= DeltaSeconds) > 0.f) return;
	NextLook = 0.1f;

	// Reach out at waist height, the way the detective faces and the way the camera looks.
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!Player || !PC || !GM || !GM->IsPlaying()) { Door->SetActorLocation(Parked); return; }
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DLDoor), /*complex: the door is a face of the building*/ true, Player);
	Q.bReturnFaceIndex = true;
	const FVector From = Player->GetActorLocation();
	const FVector Ways[] = { Player->GetActorForwardVector(), FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() };
	for (const FVector& Way : Ways)
	{
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way * 190.f, ECC_Visibility, Q);
		if (!bHit) continue;
		const UStaticMeshComponent* Wall = Cast<UStaticMeshComponent>(Hit.GetComponent());
		if (!Wall || !Wall->GetStaticMesh()) continue;
		const FString MeshName = Wall->GetStaticMesh()->GetName();
		const FBuildingKind* Found = nullptr;
		for (const FBuildingKind& K : Kinds) if (MeshName.StartsWith(K.Mesh)) Found = &K;
		int32 Section = 0;
		const UMaterialInterface* Painted = Found ? Wall->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
		if (!Painted || !Painted->GetName().Contains(TEXT("Door"))) continue;

		// One building, one inside, wherever on it you knock: the seed is where the building stands.
		FVector Where = Wall->Bounds.Origin;
		if (const UInstancedStaticMeshComponent* Copies = Cast<UInstancedStaticMeshComponent>(Wall); Copies && Hit.Item != INDEX_NONE)
		{
			FTransform T;
			Copies->GetInstanceTransform(Hit.Item, T, true);
			Where = T.GetLocation();
		}
		Seed = HashCombine(GetTypeHash(FMath::RoundToInt(Where.X / 10.0)), GetTypeHash(FMath::RoundToInt(Where.Y / 10.0)));
		Name = Found->Name;
		Kind = Found->Room;
		if (bHomeFound && FVector2D::Distance(FVector2D(Where), HomeAt) < 50.f) { Name = TEXT("your rooms"); Kind = EDLRoom::Locke; }
		const FVector Out = Hit.ImpactNormal.GetSafeNormal2D();
		OutsideAt = FVector(FVector2D(Hit.ImpactPoint + Out * 110.f), From.Z);
		OutsideYaw = Out.Rotation().Yaw;
		Door->bExit = false;
		Door->DisplayName = Name;
		Door->SetActorLocation(FVector(FVector2D(Hit.ImpactPoint + Out * 30.f), From.Z));
		return;
	}
	Door->SetActorLocation(Parked);
}

void ADLBuildings::Enter()
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!Player || !PC || !GM || GM->Heat.IsWanted()) return;
	Build();
	bInside = true;
	const FVector Base(RoomX, RoomY, RoomZ);
	Player->SetActorLocationAndRotation(Base + FVector(0.f, 130.f, 100.f), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator(-10.f, 90.f, 0.f));
	Door->bExit = true;
	Door->SetActorLocation(Base + FVector(0.f, 25.f, 90.f));
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.6f, FLinearColor::Black);
	if (UDLAudio* Audio = UDLAudio::Get(this)) Audio->Ui(TEXT("UI_Accept"));
}

void ADLBuildings::Leave()
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Player || !PC) return;
	bInside = false;
	Player->SetActorLocationAndRotation(OutsideAt, FRotator(0.f, OutsideYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator(-10.f, OutsideYaw, 0.f));
	Door->bExit = false;
	Door->SetActorLocation(Parked);
	NextLook = 1.f; // don't offer the same door again the moment you're back out
	for (AActor* S : Spots) if (S) S->Destroy();
	Spots.Reset();
	if (Room) Room->Destroy();
	Room = nullptr;
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.6f, FLinearColor::Black);
}

void ADLBuildings::Search(ADLSearchSpot* Place)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	if (!GM || !GM->IsPlaying()) return;
	if (Done.Contains(Place->Key))
	{
		GM->ShowMessage(TEXT("You've already been through it."), 2.f);
		return;
	}
	if (Place->Use) { AtHome(Place); return; }
	Done.Add(Place->Key);
	UDLAudio* Audio = UDLAudio::Get(this);

	// Half the places hold a paper, a quarter something useful, the rest nothing. Papers are picked from this kind
	// of room first, so an office gives you office papers.
	FRandomStream R(int32(Place->Key));
	const int32 Roll = R.RandRange(0, 99);
	if (Roll < 50)
	{
		TArray<const FPaper*> Here;
		for (const FPaper& P : Papers) if (P.Room == Kind) Here.Add(&P);
		const FPaper* P = Here.IsEmpty() ? &Papers[R.RandRange(0, UE_ARRAY_COUNT(Papers) - 1)] : Here[R.RandRange(0, Here.Num() - 1)];
		GM->ShowMessage(FString::Printf(TEXT("FOUND: %s\n%s"), P->Title, P->Text), 10.f);
		if (Audio) Audio->Stinger(TEXT("STG_Clue"));
		return;
	}
	if (Roll < 75)
	{
		const FStash& S = Stashes[R.RandRange(0, UE_ARRAY_COUNT(Stashes) - 1)];
		const FDLItem* Item = DLStory::Item(S.Item);
		if (Item && GM->Satchel.Add(S.Item, S.Count, Item->Max) > 0)
		{
			GM->ShowMessage(FString::Printf(TEXT("%s  (%d)\n%s"), Item->Name, GM->Satchel.Num(S.Item), Item->Text), 4.f);
			if (Audio) Audio->Ui(TEXT("UI_Accept"));
			return;
		}
		if (Item)
		{
			Done.Remove(Place->Key); // leave it for when there's room
			GM->ShowMessage(FString::Printf(TEXT("%s, but you can't carry any more."), Item->Name), 3.f);
			return;
		}
	}
	GM->ShowMessage(Nothing[R.RandRange(0, UE_ARRAY_COUNT(Nothing) - 1)], 3.f);
}

void ADLBuildings::AtHome(ADLSearchSpot* Place)
{
	ADLGameMode* GM = GetWorld()->GetAuthGameMode<ADLGameMode>();
	ADLCharacter* Locke = Cast<ADLCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GM || !Locke) return;
	UDLAudio* Audio = UDLAudio::Get(this);
	switch (Place->Use)
	{
	case 1: // rest: patched up, and the night so far is kept
		Locke->Health = 100.f;
		GM->Save();
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0); PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.f, FLinearColor::Black);
		GM->ShowMessage(TEXT("You lie down in your coat for an hour. Nobody knocks.\nHealth restored. The case is saved."), 5.f);
		break;
	case 2: // the case board: how much Locke has on each of them
	{
		FString Text = TEXT("THE CASE BOARD\n");
		for (const FDLCast& Who : DLStory::Cast())
		{
			const int32 N = GM->Case.EvidenceAgainst(Who.Id);
			if (N <= 0) continue;
			Text += FString::Printf(TEXT("%s: %d of %d%s\n"), Who.Name, FMath::Min(N, FCaseFile::EvidenceToArrest), FCaseFile::EvidenceToArrest, N >= FCaseFile::EvidenceToArrest ? TEXT("  - enough to arrest") : TEXT(""));
		}
		if (Text.Len() < 20) Text += TEXT("Nothing pinned against anyone yet.\n");
		GM->ShowMessage(Text + TEXT("Three pieces against one name and you can make the arrest. You only get one."), 10.f);
		if (Audio) Audio->Ui(TEXT("UI_Accept"));
		break;
	}
	case 3: // the drawer: a box of rounds, once a chapter
	{
		const uint32 Key = HashCombine(0x10CCEu, uint32(GM->Chapter));
		const FDLItem* Rounds = DLStory::Item(TEXT("rounds"));
		const int32 Got = !Done.Contains(Key) && Rounds ? GM->Satchel.Add(TEXT("rounds"), 14, Rounds->Max) : 0;
		if (Got > 0)
		{
			Done.Add(Key);
			GM->ShowMessage(FString::Printf(TEXT("The box of .45s you keep for bad nights.  (+%d rounds)"), Got), 4.f);
			if (Audio) Audio->Ui(TEXT("UI_Accept"));
		}
		else GM->ShowMessage(Done.Contains(Key) ? TEXT("The box is empty until you buy more.") : TEXT("You can't carry any more rounds."), 3.f);
		break;
	}
	default: break;
	}
}

// ---------------------------------------------------------------- the room

UStaticMeshComponent* ADLBuildings::Box(const FVector& Min, const FVector& Max, UMaterialInterface* M, bool bSolid)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Room);
	C->SetStaticMesh(Cube);
	C->SetupAttachment(Room->GetRootComponent());
	C->SetRelativeLocation((Min + Max) * 0.5);
	C->SetRelativeScale3D((Max - Min) / 100.0);
	if (M) C->SetMaterial(0, M);
	C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->RegisterComponent();
	return C;
}

void ADLBuildings::Spot(const FVector& At, const TCHAR* What, uint8 Use)
{
	ADLSearchSpot* S = GetWorld()->SpawnActor<ADLSearchSpot>(Room->GetActorLocation() + At, FRotator::ZeroRotator);
	S->DisplayName = What;
	S->Key = HashCombine(Seed, uint32(SpotCount++));
	S->Use = Use;
	Spots.Add(S);
}

void ADLBuildings::Build()
{
	for (AActor* S : Spots) if (S) S->Destroy();
	Spots.Reset();
	if (Room) Room->Destroy();
	Room = GetWorld()->SpawnActor<AActor>(FVector(RoomX, RoomY, RoomZ), FRotator::ZeroRotator);
	USceneComponent* Root = NewObject<USceneComponent>(Room, TEXT("Root"));
	Room->SetRootComponent(Root);
	Root->SetWorldLocation(FVector(RoomX, RoomY, RoomZ)); // a bare actor has no root to keep its spawn spot
	Root->RegisterComponent();
	SpotCount = 0;
	FRandomStream R(static_cast<int32>(Seed));

	UMaterialInterface *Floor = Mat(TEXT("M_Planks")), *Wall = Mat(TEXT("M_Wall")), *Ceiling = Mat(TEXT("MI_White")), *Wood = Mat(TEXT("MI_Door")),
		*Iron = Mat(TEXT("MI_Iron")), *Brass = Mat(TEXT("MI_Brass")), *PaperMat = Mat(TEXT("MI_Paper")), *Red = Mat(TEXT("MI_CanvasRed")),
		*Green = Mat(TEXT("MI_CanvasGreen")), *Stone = Mat(TEXT("MI_Stone")), *Glow = Mat(TEXT("MI_LampGlow")), *Night = Mat(TEXT("MI_FarDark")),
		*Glass = Mat(TEXT("MI_Glass")), *Paving = Mat(TEXT("MI_Paving"));

	const bool bStore = Kind == EDLRoom::Store, bChapel = Kind == EDLRoom::Chapel;
	const double W = bChapel ? 900 : Kind == EDLRoom::Home || Kind == EDLRoom::Locke ? 820 : 1000, D = bChapel ? 1100 : Kind == EDLRoom::Home || Kind == EDLRoom::Locke ? 720 : 820, H = bChapel ? 520 : bStore ? 420 : 310;
	const double L = -W / 2, Rt = W / 2, T = 30;

	// The shell: floor, ceiling, four walls, a skirting board, the door you came in by and a window onto the night.
	Box({ L - T, -T, -T }, { Rt + T, D + T, 0 }, bStore ? Paving : Floor);
	Box({ L - T, -T, H }, { Rt + T, D + T, H + T }, Ceiling);
	Box({ L - T, -T, 0 }, { L, D + T, H }, Wall);
	Box({ Rt, -T, 0 }, { Rt + T, D + T, H }, Wall);
	Box({ L, D, 0 }, { Rt, D + T, H }, Wall);
	Box({ L, -T, 0 }, { Rt, 0, H }, Wall);
	Box({ L, 0, 0 }, { L + 3, D, 14 }, Wood, false);
	Box({ Rt - 3, 0, 0 }, { Rt, D, 14 }, Wood, false);
	Box({ L, D - 3, 0 }, { Rt, D, 14 }, Wood, false);
	Box({ -65, 0, 0 }, { 65, 6, 235 }, Wood, false);
	Box({ 40, 6, 100 }, { 52, 12, 108 }, Brass, false);
	for (double X : { -W * 0.25, W * 0.25 })
	{
		Box({ X - 80, D - 4, 110 }, { X + 80, D, FMath::Min(H - 40, 270.0) }, Night, false);
		Box({ X - 3, D - 8, 110 }, { X + 3, D - 4, FMath::Min(H - 40, 270.0) }, Iron, false);
		Box({ X - 90, D - 22, 104 }, { X + 90, D - 4, 112 }, Wood, false);
	}

	// One lamp under the ceiling, a dim fill so the corners aren't black.
	Box({ -10, D / 2 - 10, H - 46 }, { 10, D / 2 + 10, H - 30 }, Glow, false);
	Box({ -1, D / 2 - 1, H - 30 }, { 1, D / 2 + 1, H }, Iron, false);
	auto Lamp = [&](const FVector& At, float Candelas, float Radius, bool bShadow)
	{
		UPointLightComponent* P = NewObject<UPointLightComponent>(Room);
		P->SetupAttachment(Root);
		P->SetRelativeLocation(At);
		P->SetIntensityUnits(ELightUnits::Candelas);
		P->SetIntensity(Candelas);
		P->SetAttenuationRadius(Radius);
		P->SetLightColor(FLinearColor(1.f, 0.72f, 0.42f));
		P->SetCastShadows(bShadow);
		P->RegisterComponent();
	};
	Lamp({ 0, D / 2, H - 60 }, 26.f, 1800.f, true);
	Lamp({ 0, 70, 220 }, 14.f, 1400.f, false); // by the door, so you are not a silhouette

	auto Table = [&](double X0, double Y0, double X1, double Y1, double Top, UMaterialInterface* M)
	{
		Box({ X0, Y0, Top - 5 }, { X1, Y1, Top }, M);
		for (double X : { X0 + 4, X1 - 10 }) for (double Y : { Y0 + 4, Y1 - 10 }) Box({ X, Y, 0 }, { X + 6, Y + 6, Top - 5 }, M);
	};
	auto Chair = [&](double X, double Y)
	{
		Table(X - 22, Y - 22, X + 22, Y + 22, 46, Wood);
		Box({ X - 22, Y + 18, 46 }, { X + 22, Y + 22, 95 }, Wood);
	};
	auto Clutter = [&](double X0, double Y0, double X1, double Y1, double Z, int32 N)
	{
		UMaterialInterface* Mix[] = { PaperMat, Red, Green, Brass, Iron };
		for (int32 i = 0; i < N; ++i)
		{
			const double X = R.FRandRange(X0, X1), Y = R.FRandRange(Y0, Y1), S = R.FRandRange(8, 22), Hh = R.FRandRange(10, 30);
			Box({ X - S / 2, Y - S / 2, Z }, { X + S / 2, Y + S / 2, Z + Hh }, Mix[R.RandRange(0, 4)], false);
		}
	};

	switch (Kind)
	{
	case EDLRoom::Home:
		Box({ -200, 200, 0 }, { 200, 500, 2 }, Red, false);                                  // rug
		Box({ 200, 430, 0 }, { 400, 710, 40 }, Wood); Box({ 205, 435, 40 }, { 395, 705, 62 }, PaperMat);
		Box({ 200, 690, 0 }, { 400, 710, 115 }, Wood); Box({ 230, 640, 62 }, { 370, 688, 78 }, PaperMat);
		Spot({ 300, 380, 60 }, TEXT("the mattress"));
		Box({ -400, 600, 0 }, { -280, 710, 210 }, Wood); Box({ -341, 597, 15 }, { -339, 600, 200 }, Iron, false);
		Spot({ -340, 530, 60 }, TEXT("the wardrobe"));
		Box({ -410, 290, 0 }, { -350, 440, 90 }, Wood); Box({ -409, 320, 120 }, { -404, 410, 205 }, Glass, false);
		Spot({ -320, 365, 60 }, TEXT("the dresser drawers"));
		Table(-80, 280, 100, 400, 76, Wood); Chair(-120, 340); Chair(140, 340);
		Box({ -20, 310, 76 }, { 20, 340, 78 }, PaperMat, false);
		Spot({ 10, 345, 60 }, TEXT("the letters on the table"));
		Box({ 340, 30, 0 }, { 400, 300, 90 }, Wood); Box({ 335, 30, 90 }, { 405, 300, 95 }, Stone); Box({ 345, 60, 95 }, { 395, 130, 110 }, Iron);
		Spot({ 290, 170, 60 }, TEXT("the kitchen cupboard"));
		break;

	case EDLRoom::Locke:
		// His own two rooms: the bed he hardly uses, the desk he does, and the wall where the case lives.
		Box({ -160, 150, 0 }, { 160, 420, 2 }, Green, false);                                // worn rug
		Box({ 200, 430, 0 }, { 400, 710, 40 }, Wood); Box({ 205, 435, 40 }, { 395, 705, 62 }, PaperMat);
		Box({ 200, 690, 0 }, { 400, 710, 115 }, Wood); Box({ 230, 640, 62 }, { 370, 688, 78 }, PaperMat);
		Box({ 215, 445, 62 }, { 385, 520, 68 }, Red, false);                                 // the blanket, folded
		Spot({ 300, 380, 60 }, TEXT("the bed"), 1);
		Box({ -409, 230, 100 }, { -403, 560, 250 }, Wood, false);                            // the case board
		for (int32 i = 0; i < 9; ++i)
		{
			const double Y = 255 + (i % 3) * 100 + R.FRandRange(-10, 10), Z = 120 + (i / 3) * 42 + R.FRandRange(-6, 6);
			Box({ -403, Y, Z }, { -401, Y + 60, Z + 34 }, PaperMat, false);
		}
		Box({ -400, 280, 205 }, { -399, 480, 207 }, Red, false); Box({ -400, 300, 160 }, { -399, 500, 162 }, Red, false); // the red string
		Box({ -400, 380, 130 }, { -399, 382, 230 }, Red, false);
		Spot({ -330, 395, 60 }, TEXT("the case board"), 2);
		Table(-130, 560, 130, 680, 76, Wood); Chair(0, 520);                                 // the desk, under the windows
		Box({ -50, 600, 76 }, { 30, 650, 100 }, Iron, false); Box({ -40, 590, 76 }, { 20, 600, 80 }, PaperMat, false); // typewriter
		Box({ 80, 620, 76 }, { 88, 628, 125 }, Brass, false); Box({ 70, 610, 125 }, { 98, 638, 140 }, Glow, false);    // lamp
		Box({ -110, 600, 76 }, { -96, 614, 104 }, Glass, false);                             // the bottle
		Lamp({ 84, 624, 150 }, 10.f, 700.f, false);
		Spot({ 0, 470, 60 }, TEXT("the desk drawer"), 3);
		Box({ -380, 40, 0 }, { -370, 50, 180 }, Iron, false); Box({ -395, 25, 160 }, { -355, 65, 175 }, Iron, false); // coat stand
		Box({ 280, 120, 0 }, { 380, 220, 45 }, Red); Box({ 280, 200, 45 }, { 380, 220, 100 }, Red);                    // armchair
		break;

	case EDLRoom::Office:
		for (double X0 : { -300.0, 80.0 })
		{
			Box({ X0, 420, 0 }, { X0 + 240, 540, 74 }, Wood); Box({ X0 - 5, 415, 74 }, { X0 + 245, 545, 78 }, Green);
			Box({ X0 + 20, 470, 78 }, { X0 + 40, 490, 120 }, Brass, false); Box({ X0 + 5, 455, 115 }, { X0 + 55, 505, 135 }, Green, false);
			Clutter(X0 + 80, 440, X0 + 220, 520, 78, 4); Chair(X0 + 120, 590);
		}
		Spot({ -180, 370, 60 }, TEXT("the desk drawers"));
		Spot({ 200, 370, 60 }, TEXT("the second desk"));
		for (int32 i = 0; i < 4; ++i) Box({ -480 + i * 64.0, 740, 0 }, { -420 + i * 64.0, 800, 135 }, Iron);
		Spot({ -350, 680, 60 }, TEXT("the filing cabinets"));
		Box({ 460, 200, 0 }, { 495, 600, 220 }, Wood);
		for (double Z : { 50.0, 100.0, 150.0, 200.0 }) { Box({ 440, 200, Z - 4 }, { 460, 600, Z }, Wood, false); Clutter(445, 210, 458, 590, Z, 6); }
		Spot({ 400, 400, 60 }, TEXT("the bookcase"));
		Box({ 400, 40, 0 }, { 480, 120, 95 }, Iron); Box({ 395, 60, 30 }, { 400, 100, 70 }, Brass, false);
		Spot({ 360, 150, 60 }, TEXT("the safe (the door is ajar)"));
		break;

	case EDLRoom::Shop:
		Box({ -300, 300, 0 }, { 300, 360, 100 }, Wood); Box({ -305, 295, 100 }, { 305, 365, 105 }, Stone);
		Box({ 150, 310, 105 }, { 220, 350, 145 }, Brass);
		Spot({ 180, 250, 60 }, TEXT("the till"));
		for (double X0 : { -450.0, 410.0 })
		{
			Box({ X0, 80, 0 }, { X0 + 40, 600, 220 }, Wood);
			for (double Z : { 50.0, 100.0, 150.0, 200.0 }) Clutter(X0 + (X0 < 0 ? 40 : -30), 90, X0 + (X0 < 0 ? 70 : 0), 590, Z, 7);
		}
		Spot({ -370, 340, 60 }, TEXT("the shelves"));
		for (int32 i = 0; i < 5; ++i) { const double X = -320 + i * 120.0, Z = (i % 2) * 90.0; Box({ X, 590, Z }, { X + 90, 680, Z + 90 }, Wood); }
		Spot({ 360, 520, 60 }, TEXT("the stockroom crates"));
		break;

	case EDLRoom::Bar:
		Box({ -400, 560, 0 }, { 300, 620, 105 }, Wood); Box({ -405, 555, 105 }, { 305, 625, 110 }, Brass);
		Box({ -400, 770, 120 }, { 300, 800, 124 }, Wood, false); Clutter(-390, 772, 290, 798, 124, 18);
		for (int32 i = 0; i < 6; ++i) { const double X = -360 + i * 110.0; Box({ X - 3, 507, 0 }, { X + 3, 513, 70 }, Iron); Box({ X - 18, 492, 70 }, { X + 18, 528, 76 }, Red); }
		Spot({ -100, 470, 60 }, TEXT("behind the bar"));
		Spot({ 330, 520, 60 }, TEXT("the cash box"));
		for (double Y : { 150.0, 330.0 }) { Table(-330, Y - 40, -250, Y + 40, 75, Wood); Chair(-370, Y); Chair(-210, Y); }
		Box({ -480, 40, 0 }, { -440, 180, 180 }, Wood); Clutter(-475, 50, -445, 170, 140, 4);
		Spot({ -410, 110, 60 }, TEXT("the coat check"));
		Box({ 250, 60, 0 }, { 480, 300, 40 }, Wood); Box({ 360, 170, 40 }, { 364, 174, 190 }, Iron, false);
		break;

	case EDLRoom::Store:
		for (int32 i = 0; i < 9; ++i)
		{
			const double X = R.FRandRange(-420, 300), Y = R.FRandRange(260, 720), S = R.FRandRange(80, 120);
			Box({ X, Y, 0 }, { X + S, Y + S, S }, Wood);
			if (R.FRand() < 0.4f) Box({ X + 10, Y + 10, S }, { X + S - 10, Y + S - 10, S * 1.8 }, Wood);
		}
		Spot({ -100, 220, 60 }, TEXT("the crates"));
		for (int32 i = 0; i < 4; ++i) Box({ 400, 120 + i * 80.0, 0 }, { 470, 190 + i * 80.0, 110 }, Iron);
		Spot({ 350, 250, 60 }, TEXT("the oil drums"));
		Box({ -490, 80, 0 }, { -400, 400, 90 }, Wood); Box({ -480, 150, 90 }, { -420, 230, 120 }, Red);
		Spot({ -360, 190, 60 }, TEXT("the toolbox"));
		Box({ 300, 700, 0 }, { 480, 800, 76 }, Wood); Clutter(310, 710, 470, 790, 76, 5); Chair(390, 660);
		Spot({ 390, 600, 60 }, TEXT("the foreman's desk"));
		break;

	case EDLRoom::Chapel:
		for (int32 Row = 0; Row < 6; ++Row)
			for (double X0 : { -400.0, 60.0 })
			{
				const double Y = 220 + Row * 120.0;
				Box({ X0, Y, 40 }, { X0 + 340, Y + 45, 46 }, Wood); Box({ X0, Y + 40, 46 }, { X0 + 340, Y + 46, 100 }, Wood);
				Box({ X0, Y, 0 }, { X0 + 8, Y + 45, 40 }, Wood); Box({ X0 + 332, Y, 0 }, { X0 + 340, Y + 45, 40 }, Wood);
			}
		Box({ -300, 960, 0 }, { 300, 1100, 30 }, Stone); Box({ -40, 960, 30 }, { 40, 1000, 140 }, Wood);
		Spot({ 0, 900, 60 }, TEXT("the lectern"));
		for (double X : { -200.0, 200.0 }) { Box({ X - 6, 1040, 30 }, { X + 6, 1052, 180 }, Brass, false); Box({ X - 4, 1042, 180 }, { X + 4, 1050, 196 }, Glow, false); }
		Box({ 300, 30, 0 }, { 380, 80, 110 }, Wood); Box({ 330, 40, 110 }, { 350, 70, 114 }, Brass, false);
		Spot({ 300, 130, 60 }, TEXT("the collection box"));
		Box({ 380, 900, 0 }, { 445, 1080, 220 }, Wood);
		Spot({ 330, 990, 60 }, TEXT("the vestry cupboard"));
		break;
	}
}
