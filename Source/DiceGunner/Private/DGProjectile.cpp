#include "DGProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "DGDefense.h"
#include "DGImpactEffect.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ADGProjectile::ADGProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    Tracer = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tracer"));
    SetRootComponent(Tracer);
    Tracer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tracer->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(
        TEXT("/Game/DiceGunner/Materials/M_BeaconGlass.M_BeaconGlass"));
    Tracer->SetStaticMesh(Mesh.Object);
    if (Glow.Succeeded())
    {
        Tracer->SetMaterial(0, Glow.Object);
    }
    Tracer->SetRelativeScale3D(FVector(0.44, 0.035, 0.035));
}

void ADGProjectile::Launch(UDGWeapon& Weapon, const TSharedRef<FDGShot>& InShot, const FVector& Direction,
    float Speed, float GravityScale, float Range)
{
    Source = &Weapon;
    Shot = InShot;
    Velocity = Direction * Speed;
    Gravity = GetWorld()->GetGravityZ() * GravityScale;
    RangeRemaining = Range;
}

void ADGProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UDGWeapon* Weapon = Source.Get();
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (!Weapon || !Mode || Mode->IsDay() || Mode->bDefeated || RangeRemaining <= 0.0)
    {
        Destroy();
        return;
    }
    if (DeltaSeconds <= 0.f)
    {
        return;
    }

    const FVector Acceleration(0, 0, Gravity);
    const FVector Start = GetActorLocation();
    const FVector Step = (Velocity + Acceleration * (DeltaSeconds * 0.5)) * DeltaSeconds;
    const double StepLength = Step.Length();
    const FVector End = Start + Step * FMath::Min(1.0, RangeRemaining / FMath::Max(StepLength, UE_DOUBLE_SMALL_NUMBER));
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DGProjectile), false, GetOwner());
    Query.AddIgnoredActor(this);
    FVector WaterImpact;
    const bool bWater = ADGImpactEffect::FindWaterImpact(Start, End, WaterImpact);
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, bWater ? WaterImpact : End, ECC_Visibility, Query))
    {
        Weapon->ResolveImpact(Hit, *Shot);
        Destroy();
        return;
    }
    if (bWater)
    {
        ADGImpactEffect::Spawn(*GetWorld(), WaterImpact, true);
        Destroy();
        return;
    }

    RangeRemaining -= StepLength;
    if (RangeRemaining <= 0.0)
    {
        Destroy();
        return;
    }
    Velocity += Acceleration * DeltaSeconds;
    SetActorLocationAndRotation(End, Velocity.Rotation());
}
