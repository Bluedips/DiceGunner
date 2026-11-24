#include "DGDefense.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector MonsterBodyScale(3.2, 2.25, 2.1);
    constexpr double WeakPointOffset = 96.0;
}

ADGSeaMonster::ADGSeaMonster()
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetStaticMesh(Sphere.Object);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Body->SetCollisionObjectType(ECC_WorldDynamic);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    LeftFin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftFin"));
    RightFin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightFin"));
    Eyes = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Eyes"));
    for (UStaticMeshComponent* Part : {LeftFin.Get(), RightFin.Get(), Eyes.Get()})
    {
        Part->SetupAttachment(Body);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    LeftFin->SetStaticMesh(Cone.Object);
    RightFin->SetStaticMesh(Cone.Object);
    LeftFin->SetRelativeLocation(FVector(-15, -44, 19));
    RightFin->SetRelativeLocation(FVector(-15, 44, 19));
    LeftFin->SetRelativeRotation(FRotator(0, 0, -38));
    RightFin->SetRelativeRotation(FRotator(0, 0, 38));
    LeftFin->SetRelativeScale3D(FVector(0.35, 0.32, 0.9));
    RightFin->SetRelativeScale3D(FVector(0.35, 0.32, 0.9));
    Eyes->SetStaticMesh(Sphere.Object);
    Eyes->SetRelativeLocation(FVector(31, 0, 18));
    Eyes->SetRelativeScale3D(FVector(0.36, 0.8, 0.22));

    WeakPoint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakPoint"));
    WeakPoint->SetupAttachment(Body);
    WeakPoint->SetStaticMesh(Sphere.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/DiceGunner/Materials/M_BeaconGlass.M_BeaconGlass"));
    if (Glow.Succeeded())
    {
        WeakPoint->SetMaterial(0, Glow.Object);
    }
    WeakPoint->SetRelativeLocation(FVector(WeakPointOffset, 0.0, WeakPointOffset) / MonsterBodyScale);
    WeakPoint->SetRelativeScale3D(FVector(0.24, 0.29, 0.22));
    WeakPoint->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    WeakPoint->SetCollisionObjectType(ECC_WorldDynamic);
    WeakPoint->SetCollisionResponseToAllChannels(ECR_Ignore);
    WeakPoint->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    WeakPoint->SetCastShadow(false);
}

bool ADGSeaMonster::IsWeakPoint(const UPrimitiveComponent* Component) const
{
    return Component == WeakPoint.Get();
}

void ADGSeaMonster::Initialize(const FDGEnemyStats& InStats, bool bIsBoss, FVector InLighthouse)
{
    Stats = InStats;
    bBoss = bIsBoss;
    Health = FMath::Max(1.f, Stats.Health);
    Lighthouse = InLighthouse;
    SwimPhase = FMath::FRandRange(0.f, 6.28f);
    SetActorScale3D(MonsterBodyScale * FMath::Max(0.1f, Stats.Size));
    const FLinearColor Shell = bIsBoss ? FLinearColor(0.65f, 0.025f, 0.14f) : FLinearColor(0.02f, 0.35f, 0.23f);
    if (UMaterialInstanceDynamic* Marker = WeakPoint->CreateDynamicMaterialInstance(0))
    {
        Marker->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.26f, 0.035f));
    }
    for (UStaticMeshComponent* Part : {Body.Get(), LeftFin.Get(), RightFin.Get(), Eyes.Get()})
    {
        if (UMaterialInstanceDynamic* Material = Part->CreateAndSetMaterialInstanceDynamic(0))
        {
            Material->SetVectorParameterValue(TEXT("Color"),
                Part == Eyes ? FLinearColor(1.f, 0.55f, 0.04f) : Shell);
        }
    }
}

void ADGSeaMonster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (!Mode || Mode->bDefeated)
    {
        return;
    }
    FVector Position = GetActorLocation();
    const FVector TowardTower = Lighthouse - Position;
    const FVector Direction = TowardTower.GetSafeNormal2D();
    const float Distance = TowardTower.Size2D();
    SetActorRotation(Direction.Rotation());
    const float AttackRadius = GetDefault<UDGSettings>()->GetEnemyAttackRadius();
    if (Distance > AttackRadius + 1.f)
    {
        Position += Direction * FMath::Min(Distance - AttackRadius, FMath::Max(1.f, Stats.Speed) * DeltaSeconds);
    }
    else
    {
        AttackRemaining -= DeltaSeconds;
        if (AttackRemaining <= 0.f)
        {
            DrawDebugLine(GetWorld(), Position + FVector::UpVector * 45.f,
                Lighthouse - Direction * 330.f + FVector::UpVector * 95.f, FColor(72, 225, 167), false, 0.24f, 0, 5.f);
            Mode->DamageLighthouse(Stats.LighthouseDamage);
            AttackRemaining = FMath::Max(0.1f, Stats.AttackInterval);
        }
    }
    SwimPhase += DeltaSeconds * 2.4f;
    Position.Z = Lighthouse.Z + DGDeck::SeaHeight + 52.f * Stats.Size + FMath::Sin(SwimPhase) * 22.f;
    SetActorLocation(Position);
}

float ADGSeaMonster::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    if (Health <= 0.f || DamageAmount <= 0.f)
    {
        return 0.f;
    }
    const float Taken = FMath::Min(Health, DamageAmount);
    Health -= Taken;
    if (Health <= 0.f)
    {
        if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
        {
            Mode->MonsterDefeated(this, Stats.XP, Stats.Salvage, EventInstigator);
        }
        Destroy();
    }
    return Taken;
}
