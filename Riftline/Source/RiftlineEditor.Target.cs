using UnrealBuildTool;

public class RiftlineEditorTarget : TargetRules
{
	public RiftlineEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Riftline");
	}
}
