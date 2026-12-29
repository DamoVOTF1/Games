using UnrealBuildTool;

public class FullCircuitTarget : TargetRules
{
	public FullCircuitTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("FullCircuit");
	}
}
