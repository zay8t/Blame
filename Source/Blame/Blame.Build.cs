using UnrealBuildTool;

public class Blame : ModuleRules
{
	public Blame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;      // each file on its own, so helpers with the same name never meet
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "MediaAssets", "AudioMixer" });
	}
}
