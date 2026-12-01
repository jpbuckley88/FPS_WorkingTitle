using UnrealBuildTool;

public class FPS_WorkingTitleEditorTarget : TargetRules
{
	public FPS_WorkingTitleEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FPSCore");
	}
}
