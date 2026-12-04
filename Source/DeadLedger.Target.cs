using UnrealBuildTool;

public class DeadLedgerTarget : TargetRules
{
	public DeadLedgerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DeadLedger");
	}
}
