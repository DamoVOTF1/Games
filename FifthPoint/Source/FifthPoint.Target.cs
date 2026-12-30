using UnrealBuildTool;

public class FifthPointTarget : TargetRules
{
	public FifthPointTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("FifthPoint");
	}
}
