#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DGImpactEffect.generated.h"

class UStaticMeshComponent;

UCLASS()
class ADGImpactEffect : public AActor
{
    GENERATED_BODY()

public:
    ADGImpactEffect();
    static bool FindWaterImpact(const FVector& Start, const FVector& End, FVector& Impact);
    static void Spawn(UWorld& World, const FVector& Location, bool bWater);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Droplets;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Flash;
    TArray<FVector> Velocities;
    float Age = 0.f;
    bool bWaterSplash = false;
};
