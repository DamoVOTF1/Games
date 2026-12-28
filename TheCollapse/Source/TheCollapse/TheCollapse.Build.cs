using UnrealBuildTool;

public class TheCollapse : ModuleRules
{
	public TheCollapse(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageCore", "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore", "AudioMixer", "HTTP", "Sockets" });

		// Lets every area include another as "Area/File.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
