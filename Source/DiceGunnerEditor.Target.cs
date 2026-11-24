using UnrealBuildTool;

public class DiceGunnerEditorTarget : TargetRules
{
    public DiceGunnerEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DiceGunner");
    }
}
