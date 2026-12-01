using UnrealBuildTool;

public class FPSCore : ModuleRules
{
	public FPSCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"NetCore"
		});

		// Menus are Slate widgets built in code. EngineSettings is for the project's name.
		PrivateDependencyModuleNames.AddRange(new string[] {
			"EngineSettings",
			"Slate",
			"SlateCore"
		});
	}
}
