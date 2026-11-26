#include "DGImpactEffect.h"

#include "Components/StaticMeshComponent.h"
#include "DGDefense.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADGImpactEffect::ADGImpactEffect()
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(
        TEXT("/Game/DiceGunner/Materials/M_BeaconGlass.M_BeaconGlass"));
    Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
    SetRootComponent(Flash);
    for (int32 Index = 0; Index < 12; ++Index)
    {
        UStaticMeshComponent* Particle = CreateDefaultSubobject<UStaticMeshComponent>(
            FName(*FString::Printf(TEXT("Particle%d"), Index)));
        Particle->SetupAttachment(Flash);
        Particle->SetAbsolute(false, false, true);
        Droplets.Add(Particle);
    }
    TArray<TObjectPtr<UStaticMeshComponent>> Meshes = Droplets;
    Meshes.Add(Flash);
    for (UStaticMeshComponent* Mesh : Meshes)
    {
        Mesh->SetStaticMesh(Sphere.Object);
        Mesh->SetMaterial(0, Glow.Object);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
    }
}

bool ADGImpactEffect::FindWaterImpact(const FVector& Start, const FVector& End, FVector& Impact)
{
    if (Start.Z <= DGDeck::SeaHeight || End.Z > DGDeck::SeaHeight)
    {
        return false;
    }
    Impact = FMath::Lerp(Start, End, (Start.Z - DGDeck::SeaHeight) / (Start.Z - End.Z));
    return FMath::Abs(Impact.X) <= DGDeck::SeaHalfExtent && FMath::Abs(Impact.Y) <= DGDeck::SeaHalfExtent;
}

void ADGImpactEffect::Spawn(UWorld& World, const FVector& Location, bool bWater)
{
    if (World.GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    ADGImpactEffect* Effect = World.SpawnActor<ADGImpactEffect>(Location, FRotator::ZeroRotator);
    if (!Effect)
    {
        return;
    }
    Effect->bWaterSplash = bWater;
    const FLinearColor Tint = bWater ? FLinearColor(0.57f, 0.87f, 1.f) : FLinearColor(1.f, 0.24f, 0.08f);
    if (UMaterialInstanceDynamic* Material = Effect->Flash->CreateDynamicMaterialInstance(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Tint);
        for (UStaticMeshComponent* Particle : Effect->Droplets)
        {
            Particle->SetMaterial(0, Material);
        }
    }
    for (int32 Index = 0; Index < Effect->Droplets.Num(); ++Index)
    {
        const FVector Out = FRotator(0.f, Index * (360.f / Effect->Droplets.Num()), 0.f).Vector();
        const float Up = bWater ? FMath::FRandRange(180.f, 400.f) : FMath::FRandRange(-210.f, 420.f);
        Effect->Velocities.Add(Out * (bWater ? 120.f : 660.f) + FVector::UpVector * Up);
    }
    Effect->Tick(0.f);
}

void ADGImpactEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Velocities.IsEmpty())
    {
        return;
    }
    Age += DeltaSeconds;
    const float Duration = bWaterSplash ? 0.58f : 0.65f;
    const float Remaining = 1.f - Age / Duration;
    if (Remaining <= 0.f)
    {
        Destroy();
        return;
    }
    const float Radius = bWaterSplash ? 0.12f + Age * 1.9f : 0.85f + Age * 9.f;
    Flash->SetWorldScale3D(FVector(Radius, Radius, (bWaterSplash ? 0.06f : 0.8f) * Remaining));
    Flash->SetVisibility(Age < (bWaterSplash ? 0.42f : 0.18f));
    const float Gravity = bWaterSplash ? 1050.f : 180.f;
    for (int32 Index = 0; Index < Droplets.Num(); ++Index)
    {
        const FVector Offset = Velocities[Index] * Age - FVector::UpVector * (0.5f * Gravity * Age * Age);
        Droplets[Index]->SetWorldLocation(GetActorLocation() + Offset);
        Droplets[Index]->SetWorldScale3D(FVector(bWaterSplash ? 0.13f : 0.33f) * Remaining);
        Droplets[Index]->SetVisibility(!bWaterSplash || Offset.Z >= 0.0);
    }
}
