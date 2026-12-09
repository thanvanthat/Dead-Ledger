using UnrealBuildTool;

public class DeadLedger : ModuleRules
{
	public DeadLedger(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false; // the HUD files say "using namespace DLUI"; merged with others, its names would clash
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem", "AssetRegistry", "Jolt", "Chaos", "PhysicsCore", "AnimationCore",
			"HairStrandsCore", // MetaHuman brows and hair
			"RenderCore", // GWhiteTexture for filled Canvas triangles (map markers)
			"SlateCore"   // FSlateFontInfo: HUD text rasterized at its real size
		});
		if (Target.bBuildEditor) // UDLClothTool: makes the coat skirts cloth (Tools/People/coat_cloth.py)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "ClothingSystemEditor", "ClothingSystemEditorInterface", "ClothingSystemRuntimeCommon", "ClothingSystemRuntimeInterface" });
		}
	}
}
