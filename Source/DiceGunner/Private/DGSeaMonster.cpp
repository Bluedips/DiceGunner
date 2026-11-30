#include "DGDefense.h"
#include "DGImpactEffect.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector MonsterBodyScale(3.2, 2.25, 2.1);
    constexpr double WeakPointOffset = 96.0;
    const FLinearColor WeakPointColor(1.f, 0.015f, 0.015f);
}

ADGSeaMonster::ADGSeaMonster()
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetStaticMesh(Sphere.Object);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Body->SetCollisionObjectType(ECC_WorldDynamic);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    LeftFin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftFin"));
    RightFin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightFin"));
    LeftEye = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftEye"));
    RightEye = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightEye"));
    for (UStaticMeshComponent* Part : {LeftFin.Get(), RightFin.Get(), LeftEye.Get(), RightEye.Get()})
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
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/DiceGunner/Materials/M_BeaconGlass.M_BeaconGlass"));
    for (UStaticMeshComponent* Eye : {LeftEye.Get(), RightEye.Get()})
    {
        const float Side = Eye == LeftEye.Get() ? -1.f : 1.f;
        Eye->SetStaticMesh(Cone.Object);
        Eye->SetRelativeLocation(FVector(44, Side * 27.f, 20));
        Eye->SetRelativeRotation(FRotator(0, 0, Side * 65.f));
        Eye->SetRelativeScale3D(FVector(0.102, 0.11, 0.28));
        Eye->SetCastShadow(false);
        if (Glow.Succeeded())
        {
            Eye->SetMaterial(0, Glow.Object);
        }
    }

    WeakPoint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakPoint"));
    WeakPoint->SetupAttachment(Body);
    WeakPoint->SetStaticMesh(Sphere.Object);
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

    const FVector CorePositions[] = {{45, -39, 43}, {50, 0, 53}, {45, 39, 43}};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(CorePositions); ++Index)
    {
        UStaticMeshComponent* Core = CreateDefaultSubobject<UStaticMeshComponent>(
            FName(*FString::Printf(TEXT("BossCore%d"), Index)));
        Core->SetupAttachment(Body);
        Core->SetStaticMesh(Sphere.Object);
        Core->SetRelativeLocation(CorePositions[Index]);
        Core->SetRelativeScale3D(FVector(0.23));
        Core->SetMaterial(0, Glow.Object);
        Core->SetCastShadow(false);
        Core->SetCollisionObjectType(ECC_WorldDynamic);
        Core->SetCollisionResponseToAllChannels(ECR_Ignore);
        Core->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        BossCores.Add(Core);
        CoreHealth.Add(0.f);
        SetCoreActive(Index, false);
    }
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const float Side = Index - 2.f;
        UStaticMeshComponent* Spike = CreateDefaultSubobject<UStaticMeshComponent>(
            FName(*FString::Printf(TEXT("BossCrest%d"), Index)));
        Spike->SetupAttachment(Body);
        Spike->SetStaticMesh(Cone.Object);
        Spike->SetRelativeLocation(FVector(-17, Side * 17, 42 - FMath::Abs(Side) * 5));
        Spike->SetRelativeRotation(FRotator(0, 0, Side * 16));
        Spike->SetRelativeScale3D(FVector(0.20, 0.22, 0.65 - FMath::Abs(Side) * 0.12));
        Spike->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Spike->SetVisibility(false);
        BossCrest.Add(Spike);
    }
    ChargeOrb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChargeOrb"));
    ChargeOrb->SetupAttachment(Body);
    ChargeOrb->SetAbsolute(true, true, true);
    ChargeOrb->SetStaticMesh(Sphere.Object);
    ChargeOrb->SetMaterial(0, Glow.Object);
    ChargeOrb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChargeOrb->SetCastShadow(false);
    ChargeOrb->SetVisibility(false);
    BossBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BossBeam"));
    BossBeam->SetupAttachment(Body);
    BossBeam->SetAbsolute(true, true, true);
    BossBeam->SetStaticMesh(Cylinder.Object);
    BossBeam->SetMaterial(0, Glow.Object);
    BossBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BossBeam->SetCastShadow(false);
    BossBeam->SetVisibility(false);
    for (int32 Index = 0; Index < 6; ++Index)
    {
        UStaticMeshComponent* Wisp = CreateDefaultSubobject<UStaticMeshComponent>(
            FName(*FString::Printf(TEXT("ChargeWisp%d"), Index)));
        Wisp->SetupAttachment(Body);
        Wisp->SetAbsolute(true, true, true);
        Wisp->SetStaticMesh(Sphere.Object);
        Wisp->SetMaterial(0, Glow.Object);
        Wisp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wisp->SetCastShadow(false);
        Wisp->SetVisibility(false);
        ChargeWisps.Add(Wisp);
    }
}

bool ADGSeaMonster::IsWeakPoint(const UPrimitiveComponent* Component) const
{
    if (!Component)
    {
        return false;
    }
    if (!bBoss)
    {
        return Component == WeakPoint.Get();
    }
    for (int32 Index = 0; Index < BossCores.Num(); ++Index)
    {
        if (Component == BossCores[Index].Get())
        {
            return CoreHealth[Index] > 0.f;
        }
    }
    return false;
}

int32 ADGSeaMonster::GetActiveCoreCount() const
{
    int32 Count = 0;
    for (float HP : CoreHealth)
    {
        Count += HP > 0.f;
    }
    return Count;
}

void ADGSeaMonster::SetCoreActive(int32 Index, bool bActive)
{
    BossCores[Index]->SetVisibility(bActive);
    BossCores[Index]->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

FVector ADGSeaMonster::GetHeadMarkerLocation() const
{
    return GetActorLocation() + FVector::UpVector * (65.0 * GetActorScale3D().Z);
}

void ADGSeaMonster::Initialize(const FDGEnemyStats& InStats, bool bIsBoss, FVector InLighthouse)
{
    Stats = InStats;
    bBoss = bIsBoss;
    Health = GetMaxHealth();
    Lighthouse = InLighthouse;
    SwimPhase = FMath::FRandRange(0.f, 6.28f);
    SetActorScale3D(MonsterBodyScale * FMath::Max(0.1f, Stats.Size));
    if (bBoss)
    {
        const UDGSettings& Rules = *GetDefault<UDGSettings>();
        HowlRemaining = FMath::Max(0.1f, Rules.BossHowlDuration);
        DiveCooldown = FMath::Max(1.f, Rules.BossDiveInterval);
        SetActorScale3D(GetActorScale3D() * FVector(0.9, 1.14, 1.32));
        WeakPoint->SetVisibility(false);
        WeakPoint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        for (UStaticMeshComponent* Spike : BossCrest)
        {
            Spike->SetVisibility(true);
            if (UMaterialInstanceDynamic* Material = Spike->CreateDynamicMaterialInstance(0))
            {
                Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.10f, 0.43f));
            }
        }
        for (UStaticMeshComponent* Core : BossCores)
        {
            if (UMaterialInstanceDynamic* Material = Core->CreateDynamicMaterialInstance(0))
            {
                Material->SetVectorParameterValue(TEXT("Color"), WeakPointColor);
            }
        }
        if (UMaterialInstanceDynamic* Material = ChargeOrb->CreateDynamicMaterialInstance(0))
        {
            Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.09f, 0.21f));
            BossBeam->SetMaterial(0, Material);
            for (UStaticMeshComponent* Wisp : ChargeWisps)
            {
                Wisp->SetMaterial(0, Material);
            }
        }
    }
    const FLinearColor Shell = bIsBoss ? FLinearColor(0.65f, 0.025f, 0.14f) : FLinearColor(0.02f, 0.35f, 0.23f);
    if (UMaterialInstanceDynamic* Marker = WeakPoint->CreateDynamicMaterialInstance(0))
    {
        Marker->SetVectorParameterValue(TEXT("Color"), WeakPointColor);
    }
    for (UStaticMeshComponent* Part : {Body.Get(), LeftFin.Get(), RightFin.Get(), LeftEye.Get(), RightEye.Get()})
    {
        if (UMaterialInstanceDynamic* Material = Part->CreateAndSetMaterialInstanceDynamic(0))
        {
            Material->SetVectorParameterValue(TEXT("Color"),
                Part == LeftEye.Get() || Part == RightEye.Get() ? FLinearColor::White : Shell);
        }
    }
}

void ADGSeaMonster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (!Mode || Mode->bDefeated || Mode->IsDay())
    {
        return;
    }
    if (bRetreating)
    {
        TickRetreat(*Mode, DeltaSeconds);
        return;
    }
    if (bDiving)
    {
        TickDive(DeltaSeconds);
        return;
    }
    if (GroggyRemaining > 0.f)
    {
        GroggyRemaining = FMath::Max(0.f, GroggyRemaining - DeltaSeconds);
        return;
    }
    FVector Position = GetActorLocation();
    const FVector TowardTower = Lighthouse - Position;
    const FVector Direction = TowardTower.GetSafeNormal2D();
    const float Distance = TowardTower.Size2D();
    SetActorRotation(Direction.Rotation());
    const float AttackRadius = GetDefault<UDGSettings>()->GetEnemyAttackRadius();
    if (IsCharging() || IsFiringBeam())
    {
        TickBoss(*Mode, DeltaSeconds);
    }
    else if (bBoss)
    {
        if (TickHowl(*Mode, DeltaSeconds))
        {
            return;
        }
        DiveCooldown -= DeltaSeconds;
        if (DiveCooldown <= 0.f)
        {
            BeginDive();
            return;
        }
    }
    else if (Distance > AttackRadius + 1.f)
    {
        const float SpeedScale = IsSlowed() ? 1.f - SlowStrength : 1.f;
        Position += Direction * FMath::Min(Distance - AttackRadius, FMath::Max(1.f, Stats.Speed) * SpeedScale * DeltaSeconds);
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

void ADGSeaMonster::BeginDive()
{
    bDiving = true;
    DiveElapsed = 0.f;
    DiveStart = GetActorLocation();
    const float Angle = FMath::FRandRange(55.f, 110.f) * (FMath::RandBool() ? 1.f : -1.f);
    DiveDestination = Lighthouse + (DiveStart - Lighthouse).RotateAngleAxis(Angle, FVector::UpVector);
    SetActorEnableCollision(false);
}

void ADGSeaMonster::TickDive(float DeltaSeconds)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    DiveElapsed += DeltaSeconds;
    const float Progress = FMath::Min(1.f, DiveElapsed / FMath::Max(1.f, Rules.BossDiveDuration));
    const float SurfaceZ = Lighthouse.Z + DGDeck::SeaHeight;
    const float Depth = SurfaceZ - 100.f * GetActorScale3D().Z;
    FVector Position = FMath::Lerp(DiveStart, DiveDestination, FMath::SmoothStep(0.30f, 0.70f, Progress));
    const float Dive = FMath::SmoothStep(0.f, 0.30f, Progress);
    const float Rise = FMath::SmoothStep(0.70f, 1.f, Progress);
    Position.Z = FMath::Lerp(DiveStart.Z, Depth, Dive - Rise);
    const FRotator Facing = (Lighthouse - Position).GetSafeNormal2D().Rotation();
    SetActorLocationAndRotation(Position, FRotator(22.f * (Rise - Dive), Facing.Yaw, 0.f));
    SetActorHiddenInGame(Progress >= 0.30f && Progress < 0.70f);
    if (Progress >= 1.f)
    {
        SetActorRotation(Facing);
        SetActorEnableCollision(true);
        bDiving = false;
        DiveCooldown = FMath::Max(1.f, Rules.BossDiveInterval);
    }
}

void ADGSeaMonster::BeginRetreat(AController* Killer)
{
    bRetreating = true;
    RetreatKiller = Killer;
    RetreatStart = GetActorLocation();
    RetreatStartRotation = GetActorRotation();
    RetreatDirection = (RetreatStart - Lighthouse).GetSafeNormal2D(UE_SMALL_NUMBER, -GetActorForwardVector());
    BeamRemaining = 0.f;
    HowlRemaining = 0.f;
    GroggyRemaining = 0.f;
    ChargeOrb->SetVisibility(false);
    BossBeam->SetVisibility(false);
    HideChargeWisps();
    SetActorEnableCollision(false);
}

void ADGSeaMonster::TickRetreat(ADGDefenseMode& Mode, float DeltaSeconds)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    RetreatElapsed += DeltaSeconds;
    const float Progress = FMath::Min(1.f, RetreatElapsed / FMath::Max(1.f, Rules.BossRetreatTime));
    const float Turn = FMath::SmoothStep(0.f, 0.22f, Progress);
    const float Swim = FMath::GetMappedRangeValueClamped(FVector2f(0.12f, 1.f), FVector2f(0.f, 1.f), Progress);
    const float Dive = FMath::SmoothStep(0.55f, 1.f, Progress);
    const float Yaw = RetreatStartRotation.Yaw
        + FMath::FindDeltaAngleDegrees(RetreatStartRotation.Yaw, RetreatDirection.Rotation().Yaw) * Turn;
    const FVector Position = RetreatStart + RetreatDirection * FMath::Max(1.f, Rules.BossRetreatDistance) * Swim
        - FVector::UpVector * Dive * (FMath::Max(0.f, RetreatStart.Z - Lighthouse.Z - DGDeck::SeaHeight)
            + 100.f * GetActorScale3D().Z);
    SetActorLocationAndRotation(Position, FRotator(-20.f * Dive, Yaw, FMath::Sin(Swim * 5.f * PI) * 9.f));
    if (Progress >= 1.f)
    {
        Mode.MonsterDefeated(this, Stats.XP, Stats.Salvage, RetreatKiller.Get());
        Destroy();
    }
}

void ADGSeaMonster::TickBoss(ADGDefenseMode& Mode, float DeltaSeconds)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    if (IsFiringBeam())
    {
        UpdateBeamEffect();
        const float ActiveSeconds = FMath::Min(BeamRemaining, DeltaSeconds);
        BeamRemaining -= ActiveSeconds;
        Mode.DamageLighthouse(FMath::Max(0.f, Rules.BossBeamDamage) * ActiveSeconds / FMath::Max(0.1f, Rules.BossBeamDuration));
        if (!IsFiringBeam() || Mode.bDefeated)
        {
            BeamRemaining = 0.f;
            BossBeam->SetVisibility(false);
            AttackRemaining = FMath::Max(0.1f, Stats.AttackInterval);
        }
        return;
    }

    ChargeRemaining = FMath::Max(0.f, ChargeRemaining - DeltaSeconds);
    UpdateChargeEffect(1.f - ChargeRemaining / FMath::Max(0.1f, Rules.BossChargeTime));
    if (IsCharging())
    {
        return;
    }
    for (int32 Index = 0; Index < BossCores.Num(); ++Index)
    {
        CoreHealth[Index] = 0.f;
        SetCoreActive(Index, false);
    }
    HideChargeWisps();
    ChargeOrb->SetVisibility(false);
    BeamRemaining = FMath::Max(0.1f, Rules.BossBeamDuration);
    UpdateBeamEffect();
    BossBeam->SetVisibility(true);
}

void ADGSeaMonster::UpdateBeamEffect()
{
    const FVector Source = GetActorLocation() + GetActorForwardVector() * 440.f + FVector::UpVector * 205.f;
    const FVector Target = Lighthouse + FVector::UpVector * 325.f;
    const FVector Segment = Target - Source;
    const float Width = 0.65f + 0.14f * FMath::Sin(BeamRemaining * 32.f);
    BossBeam->SetWorldLocationAndRotation((Source + Target) * 0.5, FRotationMatrix::MakeFromZ(Segment).Rotator());
    BossBeam->SetWorldScale3D(FVector(Width, Width, Segment.Length() / 100.f));
}

bool ADGSeaMonster::TickHowl(ADGDefenseMode& Mode, float DeltaSeconds)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    if (IsHowling())
    {
        HowlRemaining = FMath::Max(0.f, HowlRemaining - DeltaSeconds);
        if (!IsHowling())
        {
            ADGImpactEffect::Spawn(*GetWorld(), GetHeadMarkerLocation(), false);
            Mode.SummonBossMinions();
            HowlCooldown = FMath::Max(1.f, Rules.BossHowlInterval);
        }
        return true;
    }
    HowlCooldown -= DeltaSeconds;
    if (HowlCooldown > 0.f)
    {
        return false;
    }
    HowlRemaining = FMath::Max(0.1f, Rules.BossHowlDuration);
    return true;
}

void ADGSeaMonster::BeginBossCharge()
{
    bChargeTriggered = true;
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    HowlRemaining = 0.f;
    HowlCooldown = FMath::Max(1.f, Rules.BossHowlInterval);
    ChargeRemaining = FMath::Max(0.1f, Rules.BossChargeTime);
    UpdateChargeEffect(0.f);
    for (int32 Index = 0; Index < BossCores.Num(); ++Index)
    {
        CoreHealth[Index] = FMath::Max(1.f, Rules.BossCoreHealth);
        SetCoreActive(Index, true);
    }
}

void ADGSeaMonster::UpdateChargeEffect(float Progress)
{
    const FVector Center = GetActorLocation() + GetActorForwardVector() * 440.f + FVector::UpVector * 205.f;
    ChargeOrb->SetWorldLocation(Center);
    ChargeOrb->SetWorldScale3D(FVector(FMath::Lerp(0.32f, 1.65f, Progress)));
    ChargeOrb->SetVisibility(true);
    for (int32 Index = 0; Index < ChargeWisps.Num(); ++Index)
    {
        const float Phase = FMath::Frac(Progress * 6.f + static_cast<float>(Index) / ChargeWisps.Num());
        const float Angle = Index * (2.f * PI / ChargeWisps.Num()) + Phase * 1.2f;
        const FVector Radial = GetActorRightVector() * FMath::Cos(Angle) + FVector::UpVector * FMath::Sin(Angle);
        UStaticMeshComponent* Wisp = ChargeWisps[Index];
        Wisp->SetWorldLocation(Center + Radial * FMath::Lerp(350.f, 28.f, Phase));
        Wisp->SetWorldScale3D(FVector(FMath::Lerp(0.35f, 0.13f, Phase)));
        Wisp->SetVisibility(true);
    }
}

void ADGSeaMonster::HideChargeWisps()
{
    for (UStaticMeshComponent* Wisp : ChargeWisps)
    {
        Wisp->SetVisibility(false);
    }
}

bool ADGSeaMonster::IsSlowed() const
{
    return GetWorld()->GetTimeSeconds() < SlowUntil;
}

void ADGSeaMonster::ApplyRoundStatus(float Bomb, float Slow)
{
    BombPower += FMath::Max(0.f, Bomb);
    if (Slow > 0.f)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        SlowStrength = FMath::Clamp(FMath::Max(Now < SlowUntil ? SlowStrength : 0.f, Slow), 0.f, 0.70f);
        SlowUntil = Now + 2.5;
    }
}

float ADGSeaMonster::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    if (Health <= 0.f || DamageAmount <= 0.f || bDiving)
    {
        return 0.f;
    }
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    if (IsCharging())
    {
        if (!DamageEvent.IsOfType(FPointDamageEvent::ClassID))
        {
            return 0.f;
        }
        const UPrimitiveComponent* Hit = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.GetComponent();
        bool bInterrupted = false;
        for (int32 Index = 0; Index < BossCores.Num(); ++Index)
        {
            if (Hit == BossCores[Index].Get() && CoreHealth[Index] > 0.f)
            {
                CoreHealth[Index] = FMath::Max(0.f, CoreHealth[Index] - DamageAmount);
                if (CoreHealth[Index] <= 0.f)
                {
                    SetCoreActive(Index, false);
                    if (GetActiveCoreCount() == 0)
                    {
                        ChargeRemaining = 0.f;
                        ChargeOrb->SetVisibility(false);
                        HideChargeWisps();
                        ADGImpactEffect::Spawn(*GetWorld(), ChargeOrb->GetComponentLocation(), false);
                        GroggyRemaining = FMath::Max(0.1f, Rules.BossGroggyTime);
                        AttackRemaining = FMath::Max(0.1f, Stats.AttackInterval);
                        bInterrupted = true;
                    }
                }
                break;
            }
        }
        if (!bInterrupted)
        {
            return 0.f;
        }
        DamageAmount = GetMaxHealth() * FMath::Clamp(Rules.BossInterruptDamageFraction, 0.01f, 1.f);
    }
    const float Threshold = GetMaxHealth() * FMath::Clamp(Rules.BossChargeThreshold, 0.01f, 0.99f);
    const bool bTriggersCharge = bBoss && !bChargeTriggered && Health - DamageAmount <= Threshold;
    const bool bExplodes = !bTriggersCharge && BombPower > 0.f && Health - DamageAmount <= BombPower;
    const float Taken = bTriggersCharge ? FMath::Max(0.f, Health - Threshold)
        : bExplodes ? Health : FMath::Min(Health, DamageAmount);
    Health -= Taken;
    if (bExplodes)
    {
        ADGImpactEffect::Spawn(*GetWorld(), GetActorLocation(), false);
    }
    if (bTriggersCharge)
    {
        BeginBossCharge();
    }
    if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
    {
        if (ADGDefenseHUD* HUD = Cast<ADGDefenseHUD>(Player->GetHUD()))
        {
            HUD->ShowDamage(*this, Taken);
        }
    }
    if (Health <= 0.f)
    {
        if (bBoss)
        {
            BeginRetreat(EventInstigator);
        }
        else
        {
            if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
            {
                Mode->MonsterDefeated(this, Stats.XP, Stats.Salvage, EventInstigator);
            }
            Destroy();
        }
    }
    return Taken;
}
