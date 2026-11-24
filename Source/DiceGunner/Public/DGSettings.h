#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DGSettings.generated.h"

UENUM()
enum class EDGWeaponFamily : uint8 { Starter, Sniper, Shotgun, AR };

UENUM()
enum class EDGWeaponCapstone : uint8 { None, Precision, Burst, Refund };

USTRUCT()
struct FDGWeaponBranch
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) FString Name;
    UPROPERTY(EditAnywhere) FString Description;
    UPROPERTY(EditAnywhere) FString Mastery;
    UPROPERTY(EditAnywhere) EDGWeaponCapstone Capstone = EDGWeaponCapstone::None;
    UPROPERTY(EditAnywhere) float DamageScalePerRank = 0.f;
    UPROPERTY(EditAnywhere) float WeakPointBonusPerRank = 0.f;
    UPROPERTY(EditAnywhere) float RangeScalePerRank = 0.f;
    UPROPERTY(EditAnywhere) float SpreadPerRank = 0.f;
    UPROPERTY(EditAnywhere) float ReloadScalePerRank = 0.f;
    UPROPERTY(EditAnywhere) int32 MinMagazinePerRank = 0;
    UPROPERTY(EditAnywhere) int32 MinPelletsPerRank = 0;
    UPROPERTY(EditAnywhere) int32 MaxPelletsPerRank = 0;
};

USTRUCT()
struct FDGWeaponFamily
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) FString Name;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) int32 UnlockCost = 30;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) int32 UpgradeCost = 25;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) int32 MaxRank = 5;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float DamageScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float DamagePerRank = 0.2f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float IntervalScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.1")) float RangeScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="16")) int32 MinPellets = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="16")) int32 MaxPellets = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1", ClampMax="6")) int32 MagazineMultiplier = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0", ClampMax="25")) float SpreadDegrees = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) float WeakPointMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float RecoilScale = 1.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0", ClampMax="90")) float AimFOV = 0.f;
    UPROPERTY(EditAnywhere) bool Automatic = false;
    UPROPERTY(EditAnywhere, meta=(ClampMin="100", Units="cm/s")) float ProjectileSpeed = 12000.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float ProjectileSpeedPerRank = 0.f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float ProjectileGravityScale = 0.18f;
    UPROPERTY(EditAnywhere) float ProjectileGravityPerRank = 0.f;
    UPROPERTY(EditAnywhere) FDGWeaponBranch FirstBranch;
    UPROPERTY(EditAnywhere) FDGWeaponBranch SecondBranch;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) float BurstFinisherMultiplier = 2.5f;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0.03")) float BurstInterval = 0.075f;
    const FDGWeaponBranch& GetBranch(int32 Slot) const { return Slot == 0 ? FirstBranch : SecondBranch; }
};

USTRUCT(BlueprintType)
struct FDGDiceFace
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Label;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SplashRadius = 0.f;
};

USTRUCT(BlueprintType)
struct FDGAccessory
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="20")) int32 MaxRank = 3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="6", ToolTip="0 affects every round. 1-6 affect only that face.")) int32 TargetFace = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamagePerRank = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SplashRadiusPerRank = 0.f;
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

    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="1")) float ShotDamage = 18.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.05")) float ShotInterval = 0.24f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.05")) float ReloadTime = 1.15f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="100")) float Range = 12000.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0", ClampMax="8")) float RecoilPitch = 2.5f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon", meta=(ClampMin="0.1")) float RecoilRecoverySpeed = 14.f;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Starter;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Sniper;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily Shotgun;
    UPROPERTY(Config, EditAnywhere, Category="Weapon") FDGWeaponFamily AR;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="0")) int32 RepairCost = 12;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="1")) float RepairHealth = 45.f;
    UPROPERTY(Config, EditAnywhere, Category="Day", meta=(ClampMin="100")) float InteractionRange = 210.f;
    UPROPERTY(Config, EditAnywhere, Category="Dice", meta=(ToolTip="Entries in order from die face 1 to 6.")) TArray<FDGDiceFace> FireFaces;
    UPROPERTY(Config, EditAnywhere, Category="Progression") TArray<FDGAccessory> Accessories;
    UPROPERTY(Config, EditAnywhere, Category="Progression", meta=(ClampMin="1")) int32 FirstLevelXP = 24;
    UPROPERTY(Config, EditAnywhere, Category="Progression", meta=(ClampMin="0")) int32 XPPerLevel = 12;
    UPROPERTY(Config, EditAnywhere, Category="Waves") FDGEnemyStats Monster;
    UPROPERTY(Config, EditAnywhere, Category="Waves") FDGEnemyStats Boss;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) int32 BossEvery = 3;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="1")) int32 FirstWaveEnemies = 5;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0")) int32 EnemiesPerWave = 2;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0.05")) float SpawnInterval = 1.f;
    UPROPERTY(Config, EditAnywhere, Category="Waves", meta=(ClampMin="0.05")) float BreakTime = 5.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1")) float LighthouseHP = 150.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1500")) float EnemySpawnRadius = 6800.f;
    UPROPERTY(Config, EditAnywhere, Category="Lighthouse", meta=(ClampMin="1500")) float EnemyAttackRadius = 1800.f;
};
