using UnrealBuildTool;

public class MeshFNameRepro : ModuleRules
{
	public MeshFNameRepro(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "MeshDescription", "StaticMeshDescription" });
	}
}
