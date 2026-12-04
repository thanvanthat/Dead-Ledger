#pragma once

#include "CoreMinimal.h"
#include "DLAnimInstance.h"
#include "DLFace.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

// Epic's UE5 mannequins, copied from the engine's template resources into Content/Characters,
// and the pistol from Tools/build_m1911.py. Constructor-only: ConstructorHelpers also makes the
// assets cook with the game.
// ponytail: one mannequin skeleton drives everyone; MetaHumans follow its pose (see WearMetaHuman).
namespace DLMannequin
{
	// The tip of SM_M1911's barrel (it points along +Y). Not the body's weapon_r_muzzle socket: its
	// bone isn't animated, so that sits on the floor between the feet.
	inline FVector Muzzle(const UStaticMeshComponent* Gun)
	{
		return Gun->GetComponentTransform().TransformPosition(FVector(0.f, 21.f, 9.f));
	}

	// Clothed bodies without a head, made by Tools/People. Constructor-only, like everything using ConstructorHelpers.
	enum class EOutfit { CoatBroad, CoatSlim, Uniform, WorkJacket };
	inline USkeletalMesh* BodyMesh(EOutfit Outfit)
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> CoatBroad(TEXT("/Game/People/SK_CoatBroad.SK_CoatBroad"));
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> CoatSlim(TEXT("/Game/People/SK_CoatSlim.SK_CoatSlim"));
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> Uniform(TEXT("/Game/People/SK_Uniform.SK_Uniform"));
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> WorkJacket(TEXT("/Game/People/SK_WorkJacket.SK_WorkJacket"));
		USkeletalMesh* const All[] = { CoatBroad.Object, CoatSlim.Object, Uniform.Object, WorkJacket.Object };
		return All[int32(Outfit)];
	}

	inline void SetupBody(USkeletalMeshComponent* Mesh, EOutfit Outfit, float CapsuleHalfHeight)
	{
		Mesh->SetSkeletalMeshAsset(BodyMesh(Outfit));
		Mesh->SetAnimInstanceClass(UDLAnimInstance::StaticClass());   // 8-way walk/jog, fall, upper-body aim
		Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -CapsuleHalfHeight), FRotator(0.f, -90.f, 0.f));
	}

	// Put Who's MetaHuman head (/Game/MetaHumans/<folder>/: a ready-made one, or one built by
	// Tools/make_metahumans.py) on this mannequin, with its brows and hair, and hide the mannequin's
	// own head. No-op if there isn't one. Call from BeginPlay.
	inline USkeletalMeshComponent* WearMetaHumanFace(USkeletalMeshComponent* Body, const FString& Who)
	{
		// Who wears which ready-made MetaHuman, and its clothes (made for its body, so they fit).
		// Anyone else: a folder of their own name, head only.
		struct FGarment { const TCHAR* Mesh; const TCHAR* Fabric; };
		struct FReadyMade { const TCHAR* Folder; TArray<FGarment> Outfit; };
		static const TMap<FString, FReadyMade> ReadyMade = {
			{ TEXT("Eddie"), { TEXT("Kellan"), {
				{ TEXT("/Game/MetaHumans/Common/Male/Medium/NormalWeight/Tops/Hoodie/Meshes/m_med_nrw_top_hoodie_nrm_High.m_med_nrw_top_hoodie_nrm_High"), TEXT("/Game/MetaHumans/Kellan/Shared/Materials/MI_Fabric_Torso_Simplified.MI_Fabric_Torso_Simplified") },
				{ TEXT("/Game/MetaHumans/Common/Male/Medium/NormalWeight/Bottoms/Cargopants/m_med_nrw_btm_cargopants_High.m_med_nrw_btm_cargopants_High"), TEXT("/Game/MetaHumans/Kellan/Shared/Materials/MI_Fabric_Legs_Simplified.MI_Fabric_Legs_Simplified") },
				{ TEXT("/Game/MetaHumans/Common/Male/Medium/NormalWeight/Shoes/RunningShoes/m_med_nrw_shs_runningshoes_High.m_med_nrw_shs_runningshoes_High"), TEXT("/Game/MetaHumans/Kellan/Shared/Materials/MI_Fabric_Feet_Simplified.MI_Fabric_Feet_Simplified") } } } } };
		const FReadyMade* Made = ReadyMade.Find(Who);
		const FString Folder = TEXT("/Game/MetaHumans/") + (Made ? FString(Made->Folder) : Who);
		IAssetRegistry& Registry = IAssetRegistry::GetChecked();
#if WITH_EDITOR
		Registry.ScanPathsSynchronous({ Folder }); // uncooked runs may still be scanning at Begin Play
#endif
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(Folder), Assets, /*bRecursive*/ true);
		const FAssetData* FaceAsset = Assets.FindByPredicate([](const FAssetData& A)
		{
			return A.IsInstanceOf<USkeletalMesh>() && A.AssetName.ToString().Contains(TEXT("Face"));
		});
		USkeletalMesh* FaceMesh = FaceAsset ? Cast<USkeletalMesh>(FaceAsset->GetAsset()) : nullptr;
		if (!FaceMesh) return nullptr;

		UDLFaceComponent* Face = NewObject<UDLFaceComponent>(Body->GetOwner(), TEXT("MetaHumanFace"));
		Face->SetSkeletalMeshAsset(FaceMesh);
		Face->SetAnimInstanceClass(UDLCopyPoseAnimInstance::StaticClass());
		Face->SetupAttachment(Body);   // same component space as the mannequin
		Face->AddTickPrerequisiteComponent(Body);
		Face->RegisterComponent();
		for (const FAssetData& A : Assets)
		{
			UGroomBindingAsset* Binding = A.IsInstanceOf<UGroomBindingAsset>() ? Cast<UGroomBindingAsset>(A.GetAsset()) : nullptr;
			if (!Binding || !Binding->GetGroom()) continue;
			UGroomComponent* Hair = NewObject<UGroomComponent>(Body->GetOwner());
			Hair->SetGroomAsset(Binding->GetGroom(), Binding);
			for (const FName Slot : Hair->GetMaterialSlotNames()) // its own colour, not the shared one
			{
				const FAssetData* Dye = Assets.FindByPredicate([Slot](const FAssetData& M) { return M.AssetName == Slot; });
				if (Dye) Hair->SetMaterial(Hair->GetMaterialIndex(Slot), Cast<UMaterialInterface>(Dye->GetAsset()));
			}
			Hair->SetupAttachment(Face);
			Hair->RegisterComponent();
		}
		Body->HideBoneByName(TEXT("head"), PBO_None);

		// Its own body and clothes, if it has them: the mannequin still moves, unseen, and they copy it.
		const FAssetData* BodyAsset = Assets.FindByPredicate([](const FAssetData& A)
		{
			return A.IsInstanceOf<USkeletalMesh>() && A.AssetName.ToString().EndsWith(TEXT("_body"));
		});
		if (USkeletalMesh* BodyMesh = Made && BodyAsset ? Cast<USkeletalMesh>(BodyAsset->GetAsset()) : nullptr)
		{
			USkeletalMeshComponent* Skin = NewObject<USkeletalMeshComponent>(Body->GetOwner(), TEXT("MetaHumanBody"));
			Skin->SetSkeletalMeshAsset(BodyMesh);
			Skin->SetAnimInstanceClass(UDLCopyPoseAnimInstance::StaticClass());
			Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Skin->SetupAttachment(Body);
			Skin->AddTickPrerequisiteComponent(Body);
			Skin->RegisterComponent();
			for (const FGarment& Piece : Made->Outfit)
			{
				USkeletalMesh* Garment = LoadObject<USkeletalMesh>(nullptr, Piece.Mesh);
				if (!Garment) continue;
				USkeletalMeshComponent* Wear = NewObject<USkeletalMeshComponent>(Body->GetOwner());
				Wear->SetSkeletalMeshAsset(Garment);
				if (UMaterialInterface* Fabric = LoadObject<UMaterialInterface>(nullptr, Piece.Fabric))
				{
					for (int32 Slot = 0; Slot < Wear->GetNumMaterials(); ++Slot) Wear->SetMaterial(Slot, Fabric);
				}
				Wear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Wear->SetupAttachment(Skin);
				Wear->SetLeaderPoseComponent(Skin);
				Wear->RegisterComponent();
			}
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->SetVisibility(false);
		}
		UE_LOG(LogTemp, Log, TEXT("%s wears MetaHuman face %s"), *GetNameSafe(Body->GetOwner()), *FaceMesh->GetName());
		return Face;
	}

	// The head, hair and hat for Who: a built MetaHuman if there is one, else /Game/People/SK_Head_<Who>.
	// Call from BeginPlay.
	inline void WearHead(USkeletalMeshComponent* Body, const FString& Who)
	{
		if (WearMetaHumanFace(Body, Who)) return;
		USkeletalMesh* Head = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/People/SK_Head_%s.SK_Head_%s"), *Who, *Who));
		if (!Head) return;
		UDLFaceComponent* Comp = NewObject<UDLFaceComponent>(Body->GetOwner(), TEXT("Head"));
		Comp->SetSkeletalMeshAsset(Head); // modelled around the head bone
		Comp->SetupAttachment(Body, TEXT("head"));
		Comp->RegisterComponent();
	}

	// The moving face WearHead gave this body, if any.
	inline UDLFaceComponent* Face(const USkeletalMeshComponent* Body)
	{
		return Body->GetOwner()->FindComponentByClass<UDLFaceComponent>();
	}

	// Tell the locomotion which way the gun points. Pitch in degrees, + is up.
	inline void SetAim(USkeletalMeshComponent* Mesh, bool bAiming, float Pitch)
	{
		if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(Mesh->GetAnimInstance()))
		{
			Anim->bAiming = bAiming;
			Anim->AimPitch = FRotator::NormalizeAxis(Pitch);
		}
	}

	// Play one of UDLAnimInstance::Actions on this body (no-op on a body without the locomotion).
	inline void Act(USkeletalMeshComponent* Mesh, TObjectPtr<UAnimSequence> FDLActionClips::* Clip, bool bUpperBody, float Duration = 0.f)
	{
		if (UDLAnimInstance* Anim = Cast<UDLAnimInstance>(Mesh->GetAnimInstance())) Anim->Play(Anim->Actions.*Clip, bUpperBody, Duration);
	}

	inline void Flinch(USkeletalMeshComponent* Mesh)
	{
		Act(Mesh, FMath::RandBool() ? &FDLActionClips::HitChest : &FDLActionClips::HitHead, /*bUpperBody*/ true);
		if (UDLFaceComponent* F = Face(Mesh)) F->Feel(TEXT("Pain"), 1.f, 0.6f);
	}

	inline void Shoot(USkeletalMeshComponent* Mesh)
	{
		Act(Mesh, &FDLActionClips::Recoil, /*bUpperBody*/ true);
	}

	inline UStaticMeshComponent* AddPistol(AActor* Owner, USkeletalMeshComponent* Hand)
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Pistol(TEXT("/Game/Weapons/M1911/SM_M1911.SM_M1911"));
		UStaticMeshComponent* Gun = Owner->CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pistol"));
		Gun->SetStaticMesh(Pistol.Object);
		Gun->SetupAttachment(Hand, TEXT("HandGrip_R"));
		Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Gun;
	}
}
