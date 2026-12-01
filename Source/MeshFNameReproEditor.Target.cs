using UnrealBuildTool;

public class MeshFNameReproEditorTarget : TargetRules
{
	public MeshFNameReproEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MeshFNameRepro");
	}
}
