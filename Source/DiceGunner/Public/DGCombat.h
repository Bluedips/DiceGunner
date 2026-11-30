#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DGSettings.h"
#include "DGCombat.generated.h"

struct FDGDiceFace;
struct FDGShot;
struct FDGBurst;
class ADGProjectile;
class UAudioComponent;
enum class EDGWeaponFamily : uint8;

UCLASS(ClassGroup=(DiceGunner), meta=(BlueprintSpawnableComponent))
class DICEGUNNER_API UDGProgression : public UActorComponent
{
    GENERATED_BODY()
public:
    void GainXP(int32 Amount);
    void Choose(int32 Slot);
    int32 XPNeeded() const;
    FDGDiceFace ResolveRound(int32 Face) const;
    int32 RollRoundFace() const;
    float GetFaceWeight(int32 Face) const;
    int32 Rank(int32 Index) const;
    const TArray<int32>& GetOffers() const { return Offers; }

    int32 Level = 1;
    int32 XP = 0;

private:
    void RefreshOffers();
    int32 PendingChoices = 0;
    bool bPausedForChoice = false;
    TArray<int32> Offers;
    TMap<int32, int32> Ranks;
};

UCLASS(ClassGroup=(DiceGunner), meta=(BlueprintSpawnableComponent))
class DICEGUNNER_API UDGWeapon : public UActorComponent
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    void Fire();
    void StartFire();
    void EndFire();
    void Reload();
    void Stop();
    bool IsReloading() const;
    int32 GetMagazineCapacity() const { return MagazineCapacity; }
    const TArray<int32>& GetLoadedRounds() const { return LoadedRounds; }
    EDGWeaponFamily GetFamily() const { return Family; }
    int32 GetRank() const;
    int32 GetNodeRank(EDGWeaponNode Node) const;
    bool CanUpgradeNode(EDGWeaponNode Node) const;
    int32 GetNodeCost(EDGWeaponNode Node) const;
    TArray<const FDGWeaponUpgrade*> GetAvailableNodes() const;
    float GetScopeFOV() const;
    float GetWeakPointMultiplier() const;
    int32 GetMagazineMultiplier() const;
    float GetRoundDamage(const FDGDiceFace& Face) const;
    float GetProjectileSpeed() const;
    float GetProjectileGravityScale() const;
    bool HasRecentWeakPointHit() const;
    int32 GetLastPelletCount() const { return LastPelletCount; }
    void EquipFamily(EDGWeaponFamily ChosenFamily);
    bool UpgradeNode(EDGWeaponNode Node);

private:
    friend class ADGProjectile;
    void ResolveImpact(const FHitResult& Hit, FDGShot& Shot);
    EDGWeaponFamily Family = static_cast<EDGWeaponFamily>(0);
    TMap<EDGWeaponNode, int32> NodeRanks;
    float NodeValue(EDGWeaponNode Node) const;
    bool FireRound(const TSharedPtr<FDGBurst>& Burst = nullptr, int32 BurstIndex = INDEX_NONE);
    void ContinueBurst();
    void StopBurst();
    void RestoreRound(const FDGShot& Shot);
    void LoadMagazine();
    TWeakObjectPtr<UAudioComponent> ReloadAudio;
    TArray<int32> LoadedRounds;
    int32 MagazineCapacity = 0;
    FTimerHandle ReloadTimer;
    FTimerHandle AutoFireTimer;
    FTimerHandle BurstTimer;
    TSharedPtr<FDGBurst> ActiveBurst;
    int32 NextBurstIndex = 0;
    uint32 MagazineGeneration = 0;
    double AutoReloadAfter = 0.0;
    double NextFireAt = 0.0;
    double WeakPointFeedbackUntil = 0.0;
    int32 LastPelletCount = 0;
};
