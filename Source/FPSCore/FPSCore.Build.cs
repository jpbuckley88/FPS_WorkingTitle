using UnrealBuildTool;

public class FPSCore : ModuleRules
{
	public FPSCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"AnimationCore",
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"NetCore"
		});

		// Menus are Slate widgets built in code. EngineSettings is for the project's name,
		// ApplicationCore for the clipboard, HTTP and the Json modules for the back end.
		PrivateDependencyModuleNames.AddRange(new string[] {
			"ApplicationCore",
			"HTTP",
			"Json",
			"JsonUtilities",
			"EngineSettings",
			"Slate",
			"SlateCore"
		});
	}
}
