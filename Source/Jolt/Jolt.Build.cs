// Jolt Physics v5.7.0 (MIT, jrouwe/JoltPhysics), compiled straight from source. Only the Jolt/ folder is kept;
// the debug renderer, GPU compute and profiler are left off. Used by DLJolt for the car, props and falls.
using UnrealBuildTool;

public class Jolt : ModuleRules
{
	public Jolt(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		IWYUSupport = IWYUSupport.None;
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		bDisableStaticAnalysis = true;
		PublicIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.Add("Core"); // only for the module boilerplate in JoltModule.cpp
		PublicDefinitions.AddRange(new[] { "JPH_USE_SSE4_1", "JPH_USE_SSE4_2" });
		if (Target.LinkType == TargetLinkType.Modular) // the editor: Jolt is its own DLL
		{
			PublicDefinitions.Add("JPH_SHARED_LIBRARY");
			PrivateDefinitions.Add("JPH_BUILD_SHARED_LIBRARY");
		}
	}
}
