using UnrealBuildTool;

public class MeshFNameReproTarget : TargetRules
{
	public MeshFNameReproTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MeshFNameRepro");
	}
}
