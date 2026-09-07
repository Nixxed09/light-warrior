using UnrealBuildTool;

public class LightWarrior : ModuleRules
{
    public LightWarrior(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "ApplicationCore",
            "AIModule",
            "NavigationSystem",
            "Niagara",
            "AudioMixer",
            "UMG",
            "Slate",
            "SlateCore"
        });
    }
}
