using UnrealBuildTool;

public class DeadLedger : ModuleRules
{
	public DeadLedger(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem", "AssetRegistry",
			"HairStrandsCore", // MetaHuman brows and hair
			"RenderCore", // GWhiteTexture for filled Canvas triangles (map markers)
			"SlateCore"   // FSlateFontInfo: HUD text rasterized at its real size
		});
	}
}
