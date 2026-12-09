#include "DLClothTool.h"

#if WITH_EDITOR
#include "ClothingAsset.h"
#include "ClothingAssetFactory.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Rendering/SkeletalMeshModel.h"

int32 UDLClothTool::MakeCoatCloth(USkeletalMesh* Mesh, UPhysicsAsset* Collision, float HipZ, float HemZ, float MaxSwing, float Reach)
{
	if (!Mesh || !Mesh->GetImportedModel() || Mesh->GetImportedModel()->LODModels.IsEmpty() || HipZ <= HemZ) { UE_LOG(LogTemp, Warning, TEXT("[cloth] no mesh, or no LOD 0")); return 0; }
	FSkeletalMeshLODModel& Lod = Mesh->GetImportedModel()->LODModels[0];
	const int32 Section = Lod.Sections.IndexOfByPredicate([](const FSkelMeshSection& S) { return S.MaterialIndex == 0; });
	if (Section == INDEX_NONE) { UE_LOG(LogTemp, Warning, TEXT("[cloth] %s: no section uses slot 0"), *Mesh->GetName()); return 0; }
	for (UClothingAssetBase* Old : Mesh->GetMeshClothingAssets()) // an earlier run's: always LOD 0, the coat's section
		if (Old) Old->UnbindFromSkeletalMesh(Mesh, 0, Section);
	Mesh->GetMeshClothingAssets().Empty();

	FSkeletalMeshClothBuildParams Params;
	Params.AssetName = TEXT("CoatTails");
	Params.LodIndex = 0;
	Params.SourceSection = Section;
	Params.bRemoveFromMesh = false; // the coat section itself is the cloth
	Params.PhysicsAsset = Collision;
	// The factory turns down a section with any sliver of a triangle in it, and the mesh cutter in build_people.py
	// leaves a few. Show it the section without them (good triangles moved to the front, the count cut), then put
	// the index buffer back as it was: the render mesh keeps them, the cloth doesn't need them.
	FSkelMeshSection& Sec = Lod.Sections[Section];
	const TArray<uint32> Indices = Lod.IndexBuffer;
	const uint32 Tris = Sec.NumTriangles;
	uint32 Kept = 0;
	for (uint32 t = 0; t < Tris; ++t)
	{
		const uint32* I = &Indices[Sec.BaseIndex + t * 3];
		auto At = [&](int32 k) { return FVector(Sec.SoftVertices[I[k] - Sec.BaseVertexIndex].Position); };
		if (((At(1) - At(0)) ^ (At(2) - At(0))).SizeSquared() <= 1.e-6) continue; // the factory's limit is 1e-8
		for (int32 k = 0; k < 3; ++k) Lod.IndexBuffer[Sec.BaseIndex + Kept * 3 + k] = I[k];
		++Kept;
	}
	Sec.NumTriangles = Kept;
	UClothingAssetCommon* Cloth = Cast<UClothingAssetCommon>(NewObject<UClothingAssetFactory>()->CreateFromSkeletalMesh(Mesh, Params));
	Lod.IndexBuffer = Indices;
	Sec.NumTriangles = Tris;
	UE_LOG(LogTemp, Display, TEXT("[cloth] %s: %u of %u triangles were slivers"), *Mesh->GetName(), Tris - Kept, Tris);
	if (!Cloth || Cloth->LodData.IsEmpty()) { UE_LOG(LogTemp, Warning, TEXT("[cloth] %s: no cloth from section %d"), *Mesh->GetName(), Section); return 0; }
	Mesh->AddClothingAsset(Cloth);

	// Mesh space (Tools/People): +Z up, +Y the way he faces, the skirt hangs round (0, 2.5).
	// The painted mask, as the cloth editor keeps it; ApplyParameterMasks copies it to the sim mesh.
	FClothLODDataCommon& ClothLod = Cloth->LodData[0];
	const FClothPhysicalMeshData& Sim = ClothLod.PhysicalMeshData;
	FPointWeightMap* Mask = ClothLod.PointWeightMaps.FindByPredicate([](const FPointWeightMap& W) { return W.CurrentTarget == (uint8)EWeightMapTargetCommon::MaxDistance; });
	if (!Mask) { Mask = &ClothLod.PointWeightMaps.AddDefaulted_GetRef(); Mask->CurrentTarget = (uint8)EWeightMapTargetCommon::MaxDistance; }
	FPointWeightMap& Max = *Mask;
	Max.Initialize(Sim.Vertices.Num());
	Max.CurrentTarget = (uint8)EWeightMapTargetCommon::MaxDistance; // (Initialize clears it)
	Max.bEnabled = true;
	int32 Free = 0;
	for (int32 i = 0; i < Sim.Vertices.Num(); ++i)
	{
		const FVector3f P = Sim.Vertices[i];
		const float Down = FMath::Clamp((HipZ - P.Z) / (HipZ - HemZ), 0.f, 1.f);
		const bool bSkirt = FMath::Sqrt(P.X * P.X + FMath::Square(P.Y - 2.5f)) < Reach;
		Max[i] = bSkirt ? MaxSwing * Down * Down : 0.f; // held under the belt, freest at the hem
		Free += Max[i] > 0.f;
	}
	FBox3f Box(ForceInit);
	for (const FVector3f& P : Sim.Vertices) Box += P;
	UE_LOG(LogTemp, Display, TEXT("[cloth] %s: %d of %d points swing, bounds %s"), *Mesh->GetName(), Free, Sim.Vertices.Num(), *Box.ToString());
	Cloth->BindToSkeletalMesh(Mesh, 0, Section, 0);
	Cloth->ApplyParameterMasks(/*bUpdateFixedVertData*/ true);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return Free;
}
#endif
