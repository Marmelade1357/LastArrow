using UnrealBuildTool;

public class LastArrowEditorTarget : TargetRules
{
	public LastArrowEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LastArrow");
		ExtraModuleNames.Add("LastArrowEditor");
	}
}
