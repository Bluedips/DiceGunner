#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DGProjectile.generated.h"

class UDGWeapon;
class UStaticMeshComponent;
class ADGSeaMonster;

struct FDGBurst
{
    uint8 HitMask = 0;
    float BonusMultiplier = 1.f;
    float ThirdDamage = 0.f;
    TWeakObjectPtr<ADGSeaMonster> ThirdTarget;
};

struct FDGShot
{
    float RoundDamage = 0.f;
    int32 ProjectileCount = 1;
    float WeakPointMultiplier = 1.f;
    float SplashRadius = 0.f;
    float Repair = 0.f;
    float Bomb = 0.f;
    float Slow = 0.f;
    float RefundChance = 0.f;
    float WeakPointRepair = 0.f;
    float SlowedDamageBonus = 0.f;
    float SplashDamageBonus = 0.f;
    bool bRefundOnHit = false;
    bool bRefundOnWeakPoint = false;
    int32 RoundFace = 0;
    uint32 MagazineGeneration = 0;
    int32 BurstIndex = INDEX_NONE;
    TSharedPtr<FDGBurst> Burst;
};

UCLASS()
class DICEGUNNER_API ADGProjectile : public AActor
{
    GENERATED_BODY()
public:
    ADGProjectile();
    void Launch(UDGWeapon& Weapon, const TSharedRef<FDGShot>& InShot, const FVector& Direction,
        float Speed, float GravityScale, float Range);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Tracer;
    TWeakObjectPtr<UDGWeapon> Source;
    TSharedPtr<FDGShot> Shot;
    FVector Velocity = FVector::ZeroVector;
    float Gravity = 0.f;
    double RangeRemaining = 0.0;
};
