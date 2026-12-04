using UnrealBuildTool;

public class DeadLedgerEditorTarget : TargetRules
{
	public DeadLedgerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadLedger");
	}
}
