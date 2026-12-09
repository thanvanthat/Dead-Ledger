// Editor only: makes the skirt of a coat (Tools/People) Chaos Cloth, so it swings when Locke turns and runs.
// Run by Tools/People/coat_cloth.py after import_people.py (which rebuilds the bodies, and their cloth with them).
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DLClothTool.generated.h"

class USkeletalMesh;
class UPhysicsAsset;

UCLASS()
class DEADLEDGER_API UDLClothTool : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	// The coat is material slot 0. Its points below HipZ, within Reach of the body's axis (so not the sleeves), may
	// swing away from where the skin puts them, up to MaxSwing cm at the hem; everything above stays skinned. The
	// legs and hips of Collision keep it out of the body. Replaces any cloth from an earlier run. Returns how many
	// points swing (0: nothing done).
	UFUNCTION(BlueprintCallable, Category = "Dead Ledger|Editor")
	static int32 MakeCoatCloth(USkeletalMesh* Mesh, UPhysicsAsset* Collision, float HipZ = 104.f, float HemZ = 56.f, float MaxSwing = 22.f, float Reach = 34.f);
#endif
};
