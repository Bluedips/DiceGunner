using UnrealBuildTool;

public class DiceGunnerTarget : TargetRules
{
    public DiceGunnerTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DiceGunner");
    }
}
