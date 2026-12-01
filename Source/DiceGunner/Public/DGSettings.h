#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DGSettings.generated.h"

UENUM()
enum class EDGWeaponFamily : uint8 { Starter, Sniper, Shotgun, AR };

UENUM()
enum class EDGWeaponNode : uint8
{
    Pellets = 1, Scope, Automatic, Magazine, Reload, Velocity, WeakPoint, Spread, Gravity, Range, FireRate,
    Precision, Burst, Refund
};

USTRUCT()
struct FDGWeaponUpgrade
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) EDGWeaponNode Node = EDGWeaponNode::Pellets;
    UPROPERTY(EditAnywhere) FString Name;
    UPROPERTY(EditAnywhere) FString Description;
    UPROPERTY(EditAnywhere) FString KoreanName;
    UPROPERTY(EditAnywhere) FString KoreanDescription;
    UPROPERTY(EditAnywhere) EDGWeaponFamily RequiredFamily = EDGWeaponFamily::Starter;
    UPROPERTY(EditAnywhere) bool ProjectileOnly = false;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="20")) int32 MaxRank = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) int32 Cost = 24;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) int32 CostPerRank = 0;
    UPROPERTY(EditAnywhere) float Value = 0.f;
};

USTRUCT()
struct FDGWeaponFamily
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) FString Name;
    UPROPERTY(EditAnywhere) FString KoreanName;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float DamageScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float IntervalScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float RangeScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="16")) int32 MinPellets = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="16")) int32 MaxPellets = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0", ClampMax="25")) float SpreadDegrees = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) float WeakPointMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float RecoilScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="100", Units="cm/s")) float ProjectileSpeed = 12000.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float ProjectileGravityScale = 0.18f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) float BurstFinisherMultiplier = 2.5f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.03")) float BurstInterval = 0.075f;
};

USTRUCT(BlueprintType)
struct FDGDiceFace
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Label;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString KoreanLabel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SplashRadius = 0.f;
    float Repair = 0.f;
    float Bomb = 0.f;
    float Slow = 0.f;
    float WeakPointBonus = 0.f;
    float RefundChance = 0.f;
    float WeakPointRepair = 0.f;
    float SlowedDamageBonus = 0.f;
    float CycleReduction = 0.f;
    float SpreadReduction = 0.f;
    float SplashDamageBonus = 0.f;
};

USTRUCT(BlueprintType)
struct FDGAccessory
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Icon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Description;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString KoreanName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString KoreanDescription;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ToolTip="0 allows unlimited ranks.")) int32 MaxRank = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="6", ToolTip="0 affects every round. 1-6 affect only that face.")) int32 TargetFace = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamagePerRank = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SplashRadiusPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float FaceWeightPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float RepairPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float BombPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float SlowPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float WeakPointPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float RefundChancePerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float WeakPointRepairPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float SlowedDamagePerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float CycleReductionPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float SpreadReductionPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float SplashDamagePerRank = 0.f;
};

USTRUCT(BlueprintType)
struct FDGEnemyStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Health = 42.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Speed = 210.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float LighthouseDamage = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float AttackInterval = 1.4f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) int32 XP = 8;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) int32 Salvage = 5;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float Size = 1.35f;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Dice Gunner"))
class DICEGUNNER_API UDGSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UDGSettings();
    virtual FName GetCategoryName() const override { return TEXT("Game"); }
    float GetEnemyAttackRadius() const { return FMath::Max(1500.f, EnemyAttackRadius); }
    const FDGWeaponFamily& GetWeaponFamily(EDGWeaponFamily Family) const;
    const FDGWeaponUpgrade* FindWeaponUpgrade(EDGWeaponNode Node) const;

    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="1")) float ShotDamage = 18.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.05")) float ShotInterval = 0.24f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.05")) float ReloadTime = 1.15f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="100")) float Range = 12000.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0", ClampMax="8")) float RecoilPitch = 2.5f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0", ClampMax="0.5")) float RecoilDriftFraction = 0.13f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.1")) float RecoilRecoverySpeed = 14.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Starter;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Sniper;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Shotgun;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily AR;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") TArray<FDGWeaponUpgrade> WeaponUpgrades;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="0")) int32 RepairCost = 12;
    UPROPERTY(Config, EditAnywhere, Category="Day") bool bEnableWeatherTestConsole = false;
    UPROPERTY(Config, EditAnywhere, Category="Environment", meta=(ClampMin="0", ClampMax="20")) int32 DistantLighthousesPerSide = 8;
    UPROPERTY(Config, EditAnywhere, Category="Environment", meta=(ClampMin="1000")) float DistantLighthouseSpacing = 20000.f;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="0")) float BrightnessThreatPerStep = 0.25f;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) float LostSevenThreatMultiplier = 1.5f;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="1")) float RepairHealth = 45.f;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="100")) float InteractionRange = 210.f;
    UPROPERTY(Config, EditAnywhere, Category="Dice", meta=(ToolTip="Entries in order from die face 1 to 6.")) TArray<FDGDiceFace> FireFaces;
    UPROPERTY(Config, EditAnywhere, Category="Progression") TArray<FDGAccessory> Accessories;
    UPROPERTY(Config, EditAnywhere, Category="Progression", meta=(ClampMin="1")) int32 FirstLevelXP = 24;
    UPROPERTY(Config, EditAnywhere, Category="Progression", meta=(ClampMin="0")) int32 XPPerLevel = 12;
    UPROPERTY(Config, EditAnywhere, Category="Waves") FDGEnemyStats Monster;
    UPROPERTY(Config, EditAnywhere, Category="Waves") FDGEnemyStats Boss;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.1")) float BossChargeTime = 8.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.01", ClampMax="0.99")) float BossChargeThreshold = 0.6f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.01", ClampMax="1")) float BossInterruptDamageFraction = 0.25f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.1")) float BossGroggyTime = 5.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossCoreHealth = 24.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.1")) float BossBeamDuration = 3.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0")) float BossBeamDamage = 75.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossHowlInterval = 18.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.1")) float BossHowlDuration = 1.25f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) int32 BossHowlSummons = 6;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) int32 BossSummonLimit = 12;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="0.01", ClampMax="1")) float BossSummonHealthMultiplier = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossRetreatTime = 3.5f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossRetreatDistance = 2400.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossDiveInterval = 12.f;
    UPROPERTY(Config, EditAnywhere, Category="Boss", meta=(ClampMin="1")) float BossDiveDuration = 3.f;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) int32 BossEvery = 3;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) int32 FirstWaveEnemies = 5;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0")) int32 NightlyEnergyCarriers = 6;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0")) int32 EnergyCarriersPerBrightnessStep = 2;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0")) int32 SevenSupportEnergyCarriers = 2;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) float EnergyCarrierSizeMultiplier = 1.15f;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0")) int32 EnemiesPerWave = 2;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0.05")) float SpawnInterval = 1.f;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0.05")) float BreakTime = 5.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1")) float LighthouseHP = 150.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1500")) float EnemySpawnRadius = 6800.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1500")) float EnemyAttackRadius = 1800.f;
};
