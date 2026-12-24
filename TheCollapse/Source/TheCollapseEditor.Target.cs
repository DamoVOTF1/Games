using UnrealBuildTool;

public class TheCollapseEditorTarget : TargetRules
{
	public TheCollapseEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TheCollapse");
	}
}
