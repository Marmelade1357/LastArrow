using UnrealBuildTool;

public class LastArrow : ModuleRules
{
	public LastArrow(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"AIModule", "GameplayTasks", "NavigationSystem", "StateTreeModule", "GameplayStateTreeModule",
			"UMG", "Slate", "SlateCore", "Json", "JsonUtilities"
		});
	}
}
