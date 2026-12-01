using UnrealBuildTool;

public class FPS_WorkingTitleTarget : TargetRules
{
	public FPS_WorkingTitleTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FPSCore");
	}
}
