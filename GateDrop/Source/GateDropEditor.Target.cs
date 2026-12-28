using UnrealBuildTool;

public class GateDropEditorTarget : TargetRules
{
	public GateDropEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GateDrop");
	}
}
