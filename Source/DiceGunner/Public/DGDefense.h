#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DGSettings.h"
#include "DGDefense.generated.h"

class UCameraComponent;
class USceneComponent;
class UMaterialInterface;
class UStaticMesh;
class UDGProgression;
class UDGWeapon;
class UStaticMeshComponent;
class ADGSeaMonster;
class ADirectionalLight;
class ASkyLight;

enum class EDGDayStation : uint8 { None, Repair, Workshop, Bed };

namespace DGDeck
{
    constexpr float InnerRadius = 340.f;
    constexpr float OuterRadius = 620.f;
    constexpr float WalkRadius = 480.f;
    constexpr float Height = 1250.f;
    constexpr float SeaHeight = -100.f;
}

namespace DGInterior
{
    constexpr float Floor = -3200.f;
    inline const FVector Workbench(225.f, 170.f, 0.f);
    inline const FVector RepairConsole(225.f, -175.f, 0.f);
    inline const FVector Bed(-220.f, 180.f, 0.f);
}

UCLASS()
class DICEGUNNER_API ADGDefender : public ACharacter
{
    GENERATED_BODY()
public:
    ADGDefender();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaSeconds, FMinimalViewInfo& OutResult) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    void ApplyShotRecoil();
    bool IsAiming() const { return bAiming; }
    void EnterPhase(FVector Location, FRotator View, bool bDay);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UDGWeapon> Weapon;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UDGProgression> Progression;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> GunMount;
    float RecoilOffset = 0.f;
    bool bAiming = false;
    float UnscopedFOV = 90.f;
    void MoveForward(float Value);
    void MoveRight(float Value);
    void Fire();
    void StopFire();
    void Reload();
    void StartAim();
    void StopAim();
    void Interact();
    void ChooseOne();
    void ChooseTwo();
    void ChooseThree();
    void ChooseSlot(int32 Slot);
    void Restart();
};

UCLASS()
class DICEGUNNER_API ADGSeaMonster : public AActor
{
    GENERATED_BODY()
public:
    ADGSeaMonster();
    void Initialize(const FDGEnemyStats& InStats, bool bIsBoss, FVector InLighthouse);
    bool IsBoss() const { return bBoss; }
    bool IsWeakPoint(const UPrimitiveComponent* Component) const;
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LeftFin;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RightFin;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Eyes;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WeakPoint;
    FDGEnemyStats Stats;
    FVector Lighthouse;
    float Health = 1.f;
    float AttackRemaining = 0.f;
    float SwimPhase = 0.f;
    bool bBoss = false;
};

UCLASS()
class DICEGUNNER_API ADGDefenseMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADGDefenseMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void DamageLighthouse(float Damage);
    void MonsterDefeated(ADGSeaMonster* Monster, int32 XP, int32 Salvage, AController* Killer);
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

    float LighthouseHP = 0.f;
    float PhaseTime = 0.f;
    int32 Wave = 0;
    int32 PendingEnemies = 0;
    int32 Salvage = 0;
    int32 NightNumber = 1;
    bool bBossWave = false;
    bool bBreak = true;
    bool bDefeated = false;
    bool IsDay() const { return bDay; }
    bool IsResting() const { return RestTimer.IsValid(); }
    bool IsChoosingFamily() const { return bChoosingFamily; }
    const FString& GetDayMessage() const { return DayMessage; }
    EDGDayStation GetDayStation(const ADGDefender& Player) const;
    int32 GetUpgradeCost(const ADGDefender& Player) const;
    void Interact(ADGDefender& Player);
    void ChooseFamily(ADGDefender& Player, int32 Slot);
    static EDGWeaponFamily GetFamilyForSlot(int32 Slot);
    int32 LivingEnemies() const { return Enemies.Num(); }
    const TSet<TObjectPtr<ADGSeaMonster>>& GetLivingEnemies() const { return Enemies; }

private:
    void StartWave();
    void SpawnMonster();
    void BuildArena();
    void BuildInterior();
    void StartDay();
    void StartNight();
    void UpdateExteriorLighting() const;
    bool Spend(int32 Cost);
    bool bDay = false;
    bool bChoosingFamily = false;
    FString DayMessage;
    FTimerHandle RestTimer;
    float SpawnTime = 0.f;
    bool bBossPending = false;
    UPROPERTY() TSet<TObjectPtr<ADGSeaMonster>> Enemies;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaCube;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaCylinder;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaSphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> OceanMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> AttackWaterMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> LighthouseMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> MetalMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> BeaconMaterial;
    UPROPERTY() TObjectPtr<ADirectionalLight> ExteriorSun;
    UPROPERTY() TObjectPtr<ASkyLight> ExteriorSky;
};

UCLASS()
class DICEGUNNER_API ADGDefenseHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;

private:
    void DrawLoadedRounds(TConstArrayView<int32> Rounds, float X, float Y, int32 DicePerRow);
    void DrawAccessoryChoices(const UDGProgression& Progress);
    void DrawDayHUD(const ADGDefenseMode& Mode, const ADGDefender& Player);
    void DrawEnemyWarnings(const ADGDefenseMode& Mode);
};
