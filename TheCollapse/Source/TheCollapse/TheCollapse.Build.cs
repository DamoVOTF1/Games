using UnrealBuildTool;

public class TheCollapse : ModuleRules
{
	public TheCollapse(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore" });

		// Lets every area include another as "Area/File.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
