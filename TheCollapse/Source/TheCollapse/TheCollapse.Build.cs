using System.IO;
using UnrealBuildTool;

public class TheCollapse : ModuleRules
{
	public TheCollapse(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageCore", "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore", "AudioMixer", "HTTP", "Sockets" });

		// Friends, invitations and packets by way of Steam. What that needs comes with Unreal, and without it the game does without.
		bool bSteam = Target.Platform == UnrealTargetPlatform.Win64 && Directory.Exists(Path.Combine(Target.UEThirdPartySourceDirectory, "Steamworks"));
		PublicDefinitions.Add("COLLAPSE_STEAM=" + (bSteam ? "1" : "0"));
		if (bSteam)
		{
			AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
		}

		// Lets every area include another as "Area/File.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
