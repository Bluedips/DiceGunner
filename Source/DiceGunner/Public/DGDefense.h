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
class UMaterialInstanceDynamic;
class UStaticMesh;
class UDGProgression;
class UDGWeapon;
class UStaticMeshComponent;
class ADGSeaMonster;
class ADirectionalLight;
class ASkyLight;
class AStaticMeshActor;
class AExponentialHeightFog;
class APointLight;
class UAudioComponent;
class ULineBatchComponent;
class UInstancedStaticMeshComponent;
class UTextRenderComponent;
class ACameraActor;
class UDGStory;
class SWidget;

enum class EDGDayStation : uint8 { None, Repair, Workshop, Bed, Communicator, Radio, WeatherTest, Brightness };

namespace DGDeck
{
    constexpr int32 LighthouseNumber = 8;
    constexpr float InnerRadius = 340.f;
    constexpr float OuterRadius = 620.f;
    constexpr float WalkRadius = 480.f;
    constexpr float Height = 1250.f;
    constexpr float SeaHeight = -100.f;
    constexpr float SeaHalfExtent = 200000.f;
}

namespace DGMainMenuView
{
    inline const FVector Eye(1900.f, -7500.f, DGDeck::SeaHeight + 790.f);
}

namespace DGInterior
{
    constexpr float Floor = -3200.f;
    inline const FVector Spawn(-125.f, -156.f, Floor + 100.f);
    inline const FVector Workbench(225.f, 170.f, 0.f);
    inline const FVector RepairConsole(225.f, -175.f, 0.f);
    inline const FVector Bed(-220.f, 180.f, 0.f);
    inline const FVector Communicator(-115.f, -252.f, 0.f);
    inline const FVector Radio(-257.f, -85.f, 0.f);
    inline const FVector WeatherConsole(-30.f, -268.f, 0.f);
    inline const FVector BrightnessLever(296.f, 0.f, 0.f);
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
    void EnterCommunicatorDigit(int32 Digit);
    void EraseCommunicatorDigit();
    void LookYaw(float Value);
    void LookPitch(float Value);
    void PreviousWorkshopPage();
    void NextWorkshopPage();
    void Restart();
    void TogglePauseMenu();
};

UCLASS()
class DICEGUNNER_API ADGSeaMonster : public AActor
{
    GENERATED_BODY()
public:
    ADGSeaMonster();
    void Initialize(const FDGEnemyStats& InStats, bool bIsBoss, FVector InLighthouse);
    bool IsBoss() const { return bBoss; }
    float GetHealth() const { return Health; }
    int32 GetEnergyReward() const { return Stats.Salvage; }
    float GetMaxHealth() const { return FMath::Max(1.f, Stats.Health); }
    float GetBombPower() const { return BombPower; }
    void ApplyRoundStatus(float Bomb, float Slow);
    bool IsSlowed() const;
    FVector GetHeadMarkerLocation() const;
    bool IsWeakPoint(const UPrimitiveComponent* Component) const;
    bool IsCharging() const { return ChargeRemaining > 0.f; }
    float GetChargeRemaining() const { return ChargeRemaining; }
    int32 GetActiveCoreCount() const;
    bool IsFiringBeam() const { return BeamRemaining > 0.f; }
    bool IsHowling() const { return HowlRemaining > 0.f; }
    bool IsRetreating() const { return bRetreating; }
    bool IsDiving() const { return bDiving; }
    float GetGroggyRemaining() const { return GroggyRemaining; }
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LeftFin;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RightFin;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LeftEye;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RightEye;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WeakPoint;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BossCores;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BossCrest;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ChargeOrb;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BossBeam;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ChargeWisps;
    TArray<float> CoreHealth;
    float ChargeRemaining = 0.f;
    float GroggyRemaining = 0.f;
    bool bChargeTriggered = false;
    float BeamRemaining = 0.f;
    float HowlCooldown = 0.f;
    float HowlRemaining = 0.f;
    float DiveCooldown = 0.f;
    float DiveElapsed = 0.f;
    bool bDiving = false;
    FVector DiveStart = FVector::ZeroVector;
    FVector DiveDestination = FVector::ZeroVector;
    bool bRetreating = false;
    float RetreatElapsed = 0.f;
    FVector RetreatStart = FVector::ZeroVector;
    FVector RetreatDirection = FVector::ForwardVector;
    FRotator RetreatStartRotation = FRotator::ZeroRotator;
    TWeakObjectPtr<AController> RetreatKiller;
    void BeginRetreat(AController* Killer);
    void TickRetreat(ADGDefenseMode& Mode, float DeltaSeconds);
    void BeginDive();
    void TickDive(float DeltaSeconds);
    void BeginBossCharge();
    void UpdateChargeEffect(float Progress);
    void HideChargeWisps();
    void TickBoss(ADGDefenseMode& Mode, float DeltaSeconds);
    void UpdateBeamEffect();
    bool TickHowl(ADGDefenseMode& Mode, float DeltaSeconds);
    void SetCoreActive(int32 Index, bool bActive);
    FDGEnemyStats Stats;
    FVector Lighthouse;
    float Health = 1.f;
    float BombPower = 0.f;
    float SlowStrength = 0.f;
    double SlowUntil = 0.0;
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
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
    void DamageLighthouse(float Damage);
    void MonsterDefeated(ADGSeaMonster* Monster, int32 XP, int32 Salvage, AController* Killer);
    void SummonBossMinions();
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

    float LighthouseHP = 0.f;
    float PhaseTime = 0.f;
    int32 Wave = 0;
    int32 PendingEnemies = 0;
    int32 Salvage = 0;
    int32 NightNumber = 0;
    bool bBossWave = false;
    bool bBreak = true;
    bool bDefeated = false;
    bool IsDay() const { return bDay; }
    bool IsMainMenuOpen() const { return bMainMenuOpen; }
    void TogglePauseMenu();
    bool IsKoreanUI() const { return !bMenuEnglish; }
    float GetLookScale(bool bPitch) const { return MouseSensitivity * (bPitch && bInvertMouseY ? -1.f : 1.f); }
    int32 GetDayNumber() const { return NightNumber + 1; }
    const struct FDGNightWeather& GetWeatherForDay(int32 Day) const;
    bool IsWeatherOverrideActive() const { return WeatherOverride != 0; }
    UDGStory& GetStory() const { return *Story; }
    bool IsResting() const { return RestTimer.IsValid(); }
    bool IsWorkshopOpen() const { return bWorkshopOpen; }
    const FString& GetDayMessage() const { return DayMessage; }
    EDGDayStation GetDayStation(const ADGDefender& Player) const;
    static constexpr int32 WorkshopSlots = 3;
    int32 GetWorkshopPage() const { return WorkshopPage; }
    void BrowseWorkshop(const ADGDefender& Player, int32 Direction);
    void Interact(ADGDefender& Player);
    bool ChooseStoryOption(int32 Slot);
    int32 GetBrightnessLevel() const { return BrightnessLevel; }
    float GetThreatMultiplier() const;
    void SelectWorkshopItem(ADGDefender& Player, int32 Slot);
    int32 LivingEnemies() const { return Enemies.Num(); }
    const TSet<TObjectPtr<ADGSeaMonster>>& GetLivingEnemies() const { return Enemies; }

private:
    friend class FDGFirstDayStoryTest;
    enum class EMenuPage : uint8 { Main, Multiplayer, Settings, Pause, ConfirmTitle };
    bool OpenMainMenu();
    void ShowMenuPage(EMenuPage Page);
    void StartStoryFromMenu();
    void CloseMainMenu();
    void ClosePauseMenu();
    void LoadMenuSettings();
    void SaveMenuSettings() const;
    void ApplyMasterVolume() const;
    bool bMainMenuOpen = false;
    bool bPauseMenuOpen = false;
    bool bPausedByMenu = false;
    bool bCursorBeforePause = false;
    bool bMenuEnglish = false;
    bool bInvertMouseY = false;
    float MasterVolume = 1.f;
    float MouseSensitivity = 1.f;
    int32 MenuWeather = 1;
    UPROPERTY() TObjectPtr<ACameraActor> MainMenuCamera;
    TSharedPtr<SWidget> MainMenuWidget;
    void StartWave();
    void SpawnMonster();
    bool SpawnMonster(const FDGEnemyStats& Stats, bool bBoss);
    int32 NormalWaveSize(int32 WaveNumber) const;
    void ResetNightlyEnergyCarriers();
    void ResolveSevenAtBossWave();
    void TickSevenCollapse(float DeltaSeconds);
    void SetBrightnessLevel(int32 Level);
    void BuildArena();
    void BuildDistantLighthouses();
    void AddLighthouseNumber(AActor& Display, const FVector& Offset, int32 Number);
    APointLight* SpawnLighthouseLight(const FVector& Offset, bool bLantern);
    void BuildLighthouseExterior(TFunctionRef<void(UStaticMesh*, FVector, FVector, float, FLinearColor,
        bool, bool, UMaterialInterface*)> Place) const;
    void BuildInterior();
    void StartDay();
    void StartNight();
    void UpdateExteriorLighting() const;
    void TickNightWeather(float DeltaSeconds);
    void UpdateRain(const struct FDGNightWeather& Weather);
    float NightAge = 0.f;
    UPROPERTY() TObjectPtr<UAudioComponent> NightAmbience;
    int32 WeatherOverride = 0;
    int32 BrightnessLevel = 0;
    UPROPERTY() TObjectPtr<ULineBatchComponent> RainLines;
    float RainLastUpdate = -1.f;
    bool Spend(int32 Cost);
    bool bDay = true;
    UPROPERTY() TObjectPtr<UDGStory> Story;
    bool bWorkshopOpen = false;
    void SetWorkshopOpen(bool bOpen);
    int32 WorkshopPage = 0;
    FString DayMessage;
    FTimerHandle RestTimer;
    float SpawnTime = 0.f;
    bool bBossPending = false;
    int32 RemainingNormalSpawns = 0;
    int32 RemainingEnergyCarriers = 0;
    UPROPERTY() TSet<TObjectPtr<ADGSeaMonster>> Enemies;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaCube;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaCylinder;
    UPROPERTY() TObjectPtr<UStaticMesh> ArenaSphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> OceanMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OceanSurface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AttackWaterSurface;
    UPROPERTY() TObjectPtr<AStaticMeshActor> AttackWaterMarker;
    UPROPERTY() TObjectPtr<UMaterialInterface> AttackWaterMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> LighthouseMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> MetalMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> BeaconMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> MemoPaperMaterial;
    UPROPERTY() TObjectPtr<ADirectionalLight> ExteriorSun;
    UPROPERTY() TObjectPtr<ASkyLight> ExteriorSky;
    UPROPERTY() TObjectPtr<AExponentialHeightFog> ExteriorFog;
    UPROPERTY() TObjectPtr<APointLight> BeaconLamp;
    UPROPERTY() TObjectPtr<AActor> DistantLighthouses;
    UPROPERTY() TArray<TObjectPtr<APointLight>> DistantLighthouseLights;
    struct FSevenPart
    {
        UInstancedStaticMeshComponent* Component;
        int32 Instance;
        FTransform Original;
    };
    TArray<FSevenPart> SevenExteriorInstances;
    TArray<TWeakObjectPtr<APointLight>> SevenLights;
    TArray<TWeakObjectPtr<UTextRenderComponent>> SevenLabels;
    float SevenCollapseElapsed = -1.f;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BrightnessLeverHandle;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SevenMemoPaper;
    UPROPERTY() TObjectPtr<UTextRenderComponent> SevenMemoText;
    UPROPERTY() TObjectPtr<APointLight> ShoreLight;
    UPROPERTY() TObjectPtr<UMaterialInterface> NightSkyMaterial;
    UPROPERTY() TObjectPtr<AStaticMeshActor> NightSkyDome;
};

UCLASS()
class DICEGUNNER_API ADGDefenseHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void ShowDamage(ADGSeaMonster& Enemy, float Amount);
    int32 GetAccessoryAtCursor() const;
    void ClickWorkshop(ADGDefenseMode& Mode, ADGDefender& Player) const;

private:
    struct FFloatingDamage
    {
        TWeakObjectPtr<ADGSeaMonster> Target;
        FVector Location;
        float Amount = 0.f;
        double StartedAt = 0.0;
        float Side = 0.f;
        bool bBoss = false;
    };

    TArray<FFloatingDamage> FloatingDamage;
    bool bKoreanUI = true;
    const TCHAR* Ui(const TCHAR* English, const TCHAR* Korean) const { return bKoreanUI ? Korean : English; }
    const FString& UiData(const FString& English, const FString& Korean) const;
    void DrawHudText(const FString& Text, FLinearColor Color, float X, float Y, UFont* Font = nullptr,
        float Scale = 1.f, float MaxWidth = 0.f);
    TArray<FBox2D> AccessoryChoiceBounds;
    TArray<FBox2D> WorkshopRows;
    FBox2D WorkshopPrevious{ForceInit};
    FBox2D WorkshopNext{ForceInit};
    FBox2D WorkshopClose{ForceInit};
    void DrawBossHealth(const ADGDefenseMode& Mode);
    void DrawFloatingDamage();
    void DrawLoadedRounds(TConstArrayView<int32> Rounds, float X, float Y, int32 DicePerRow);
    void DrawAccessoryChoices(const UDGProgression& Progress);
    void DrawDayHUD(const ADGDefenseMode& Mode, const ADGDefender& Player);
    void DrawStory(const UDGStory& Story);
    void ClearStory();
    TSharedPtr<SWidget> StoryOverlay;
    int32 DisplayedStoryLine = INDEX_NONE;
    void DrawEnemyWarnings(const ADGDefenseMode& Mode);
};
