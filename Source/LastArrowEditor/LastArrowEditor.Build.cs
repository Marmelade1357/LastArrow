using UnrealBuildTool;

public class LastArrowEditor : ModuleRules
{
	public LastArrowEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;   // die Befehle haben gleich benannte Hilfen im anonymen Namensraum

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "UnrealEd", "AssetRegistry", "AIModule",
			"GeometryScriptingCore", "GeometryScriptingEditor", "GeometryCore", "GeometryFramework", "DynamicMesh", "MaterialEditor",
			"PropertyBindingUtils", "StateTreeModule", "StateTreeEditorModule", "GameplayStateTreeModule",
			"Json", "AssetTools", "MeshDescription", "StaticMeshDescription", "LastArrow"
		});
	}
}
