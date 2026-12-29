using UnrealBuildTool;

public class FullCircuit : ModuleRules
{
	public FullCircuit(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageCore", "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore", "AudioMixer" });

		// For playing with a friend. Straight to Steam, which comes with the engine.
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
		}

		// Several files have small helpers of the same name, so each is compiled by itself.
		bUseUnity = false;

		// Lets every area include another as "Area/File.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
