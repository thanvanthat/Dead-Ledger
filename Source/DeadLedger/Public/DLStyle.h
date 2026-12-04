#pragma once

#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// Tints every material slot. Engine BasicShapes expose "Color"; the UE5 mannequins expose "Paint Tint".
// ponytail: flat colours; swap in real materials when art exists.
inline void DLPaint(UMeshComponent* Comp, const FLinearColor& Color, FName Param = TEXT("Color"))
{
	if (!Comp) return;
	for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(Slot))
		{
			MID->SetVectorParameterValue(Param, Color);
		}
	}
}

// Shots and AI sight lines (Visibility channel) hit it, nothing else does.
inline void DLMakeHittableBody(UPrimitiveComponent* Comp)
{
	Comp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
	Comp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}
