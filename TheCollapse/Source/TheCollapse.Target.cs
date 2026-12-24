using UnrealBuildTool;

public class TheCollapseTarget : TargetRules
{
	public TheCollapseTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TheCollapse");
	}
}
