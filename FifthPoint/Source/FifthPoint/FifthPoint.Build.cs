using UnrealBuildTool;

public class FifthPoint : ModuleRules
{
	public FifthPoint(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageCore", "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore", "AudioMixer" });

		// Several areas have files with helpers of the same name in them, so each is compiled by itself.
		bUseUnity = false;

		// Lets every area include another as "Area/File.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
