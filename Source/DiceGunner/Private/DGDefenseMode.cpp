#include "DGDefense.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

ADGDefenseMode::ADGDefenseMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ADGDefender::StaticClass();
    HUDClass = ADGDefenseHUD::StaticClass();

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    ArenaCube = Cube.Object;
    ArenaCylinder = Cylinder.Object;
    ArenaSphere = Sphere.Object;

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ocean(TEXT("/Game/DiceGunner/Materials/M_Ocean.M_Ocean"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> AttackWater(TEXT("/Game/DiceGunner/Materials/M_AttackWater.M_AttackWater"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Lighthouse(TEXT("/Game/DiceGunner/Materials/M_Lighthouse.M_Lighthouse"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Metal(TEXT("/Game/DiceGunner/Materials/M_WeatheredMetal.M_WeatheredMetal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Beacon(TEXT("/Game/DiceGunner/Materials/M_BeaconGlass.M_BeaconGlass"));
    OceanMaterial = Ocean.Object;
    AttackWaterMaterial = AttackWater.Object;
    LighthouseMaterial = Lighthouse.Object;
    MetalMaterial = Metal.Object;
    BeaconMaterial = Beacon.Object;
}

AActor* ADGDefenseMode::ChoosePlayerStart_Implementation(AController* Player)
{
    if (APlayerStart* Start = GetWorld()->SpawnActor<APlayerStart>(
        FVector(DGDeck::WalkRadius, 0, DGDeck::Height + 100), FRotator(-14, 0, 0)))
    {
        return Start;
    }
    return Super::ChoosePlayerStart_Implementation(Player);
}

void ADGDefenseMode::StartPlay()
{
    BuildArena();
    BuildInterior();
    UpdateExteriorLighting();
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    LighthouseHP = FMath::Max(1.f, Rules.LighthouseHP);
    PhaseTime = FMath::Max(0.05f, Rules.BreakTime);
    Super::StartPlay();
}

void ADGDefenseMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDefeated || bDay || !HasMatchStarted())
    {
        return;
    }
    if (bBreak)
    {
        PhaseTime = FMath::Max(0.f, PhaseTime - DeltaSeconds);
        if (PhaseTime <= 0.f)
        {
            StartWave();
        }
        return;
    }
    if (PendingEnemies > 0)
    {
        SpawnTime -= DeltaSeconds;
        if (SpawnTime <= 0.f)
        {
            SpawnMonster();
        }
    }
    else if (Enemies.IsEmpty())
    {
        if (bBossWave)
        {
            StartDay();
        }
        else
        {
            bBreak = true;
            PhaseTime = FMath::Max(0.05f, GetDefault<UDGSettings>()->BreakTime);
        }
    }
}

void ADGDefenseMode::StartWave()
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    ++Wave;
    bBreak = false;
    bBossWave = Wave % FMath::Max(1, Rules.BossEvery) == 0;
    bBossPending = bBossWave;
    PendingEnemies = FMath::Max(1, Rules.FirstWaveEnemies + (Wave - 1) * Rules.EnemiesPerWave)
        + (bBossWave ? 1 : 0);
    SpawnTime = 0.f;
}

void ADGDefenseMode::SpawnMonster()
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const float Angle = FMath::FRandRange(-PI, PI);
    const bool bBoss = bBossPending;
    const FDGEnemyStats& Stats = bBoss ? Rules.Boss : Rules.Monster;
    const float SpawnRadius = FMath::Max(Rules.GetEnemyAttackRadius() + 500.f, Rules.EnemySpawnRadius);
    const FVector Spawn = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * SpawnRadius
        + FVector::UpVector * (DGDeck::SeaHeight + 52.f * Stats.Size);
    if (ADGSeaMonster* Monster = GetWorld()->SpawnActor<ADGSeaMonster>(Spawn, (-Spawn).Rotation()))
    {
        Monster->Initialize(Stats, bBoss, FVector::ZeroVector);
        Enemies.Add(Monster);
        --PendingEnemies;
        bBossPending = false;
    }
    SpawnTime = FMath::Max(0.05f, Rules.SpawnInterval);
}

void ADGDefenseMode::MonsterDefeated(ADGSeaMonster* Monster, int32 XP, int32 Reward, AController* Killer)
{
    if (Enemies.Remove(Monster) > 0 && Killer)
    {
        if (ADGDefender* Player = Cast<ADGDefender>(Killer->GetPawn()))
        {
            Salvage += FMath::Max(0, Reward);
            Player->Progression->GainXP(XP);
        }
    }
}

void ADGDefenseMode::DamageLighthouse(float Damage)
{
    LighthouseHP = FMath::Max(0.f, LighthouseHP - FMath::Max(0.f, Damage));
    if (LighthouseHP <= 0.f)
    {
        bDefeated = true;
        if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
        {
            Player->SetIgnoreMoveInput(true);
            if (ADGDefender* Defender = Cast<ADGDefender>(Player->GetPawn()))
            {
                Defender->Weapon->Stop();
            }
        }
    }
}

void ADGDefenseMode::BuildArena()
{
    UWorld* World = GetWorld();
    UStaticMesh* Cube = ArenaCube;
    UStaticMesh* Cylinder = ArenaCylinder;
    const auto Place = [World](UStaticMesh* Mesh, FVector Position, FVector Dimensions, float Yaw,
        FLinearColor Color, bool bWalkable, bool bBlocksShots, UMaterialInterface* BaseMaterial = nullptr)
        -> UMaterialInstanceDynamic*
    {
        AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Position, FRotator(0, Yaw, 0));
        if (!Actor)
        {
            return nullptr;
        }
        UStaticMeshComponent* Part = Actor->GetStaticMeshComponent();
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh);
        Part->SetWorldScale3D(Dimensions / 100.f);
        Part->SetCollisionEnabled(bWalkable || bBlocksShots ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        Part->SetCollisionResponseToAllChannels(ECR_Ignore);
        Part->SetCollisionResponseToChannel(ECC_Pawn, bWalkable ? ECR_Block : ECR_Ignore);
        Part->SetCollisionResponseToChannel(ECC_Visibility, bBlocksShots ? ECR_Block : ECR_Ignore);
        if (BaseMaterial)
        {
            Part->SetMaterial(0, BaseMaterial);
        }
        UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0);
        if (Material)
        {
            Material->SetVectorParameterValue(TEXT("Color"), Color);
        }
        return Material;
    };

    World->SpawnActor<ASkyAtmosphere>();
    ExteriorSun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 2600), FRotator(-39, -42, 0));
    if (ExteriorSun)
    {
        ExteriorSun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        ExteriorSun->GetComponent()->SetAtmosphereSunLight(true);
    }
    ExteriorSky = World->SpawnActor<ASkyLight>();
    if (ExteriorSky)
    {
        ExteriorSky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        ExteriorSky->GetLightComponent()->SetRealTimeCaptureEnabled(true);
    }
    if (AExponentialHeightFog* Atmosphere = World->SpawnActor<AExponentialHeightFog>())
    {
        UExponentialHeightFogComponent* Fog = Atmosphere->GetComponent();
        Fog->SetFogDensity(0.028f);
        Fog->SetFogInscatteringColor(FLinearColor(0.30f, 0.47f, 0.59f));
        Fog->SetStartDistance(4200.f);
        Fog->SetFogMaxOpacity(0.86f);
    }

    const FLinearColor Sea(0.008f, 0.076f, 0.108f);
    const FLinearColor Stone(0.11f, 0.135f, 0.14f);
    const FLinearColor Ivory(0.67f, 0.59f, 0.45f);
    const FLinearColor Red(0.31f, 0.056f, 0.042f);
    if (UMaterialInstanceDynamic* Ocean = Place(Cube, FVector(0, 0, DGDeck::SeaHeight - 12),
        FVector(180000, 180000, 24), 0, Sea, false, false, OceanMaterial))
    {
        Ocean->SetScalarParameterValue(TEXT("ZoneRadius"), 0.f);
    }
    const float AttackRadius = GetDefault<UDGSettings>()->GetEnemyAttackRadius();
    const float Diameter = 2.f * AttackRadius;
    if (UMaterialInstanceDynamic* AttackWater = Place(Cylinder, FVector(0, 0, DGDeck::SeaHeight + 3.f),
        FVector(Diameter, Diameter, 2.f), 0, FLinearColor(0.32f, 0.023f, 0.031f), false, false, AttackWaterMaterial))
    {
        AttackWater->SetScalarParameterValue(TEXT("ZoneRadius"), AttackRadius);
    }
    Place(Cylinder, FVector(0, 0, -92), FVector(950, 950, 42), 0, Stone, false, true, LighthouseMaterial);
    FRandomStream ShoreRandom(174);
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const float Yaw = Index * 22.5f + ShoreRandom.FRandRange(-8.f, 8.f);
        const FVector Radial = FRotator(0, Yaw, 0).Vector();
        const float Offset = ShoreRandom.FRandRange(406.f, 500.f);
        const float RockHeight = ShoreRandom.FRandRange(45.f, 102.f);
        const FVector Dimensions(ShoreRandom.FRandRange(145.f, 228.f), ShoreRandom.FRandRange(100.f, 179.f), RockHeight);
        Place(ArenaSphere, Radial * Offset + FVector(0, 0, DGDeck::SeaHeight - 18.f), Dimensions,
            Yaw, Stone * ShoreRandom.FRandRange(0.48f, 0.83f), false, false);
    }
    for (int32 Band = 0; Band < 4; ++Band)
    {
        Place(Cylinder, FVector(0, 0, 64 + Band * 312), FVector(660, 660, 313), 0,
            Band % 2 ? Red : Ivory, false, true, LighthouseMaterial);
        Place(Cylinder, FVector(0, 0, 219 + Band * 312), FVector(674, 674, 12), 0, Stone, false, false, MetalMaterial);
    }
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 100), FVector(625, 625, 240), 0, Red, true, true, LighthouseMaterial);
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 247), FVector(730, 730, 56), 0, Stone, false, true, MetalMaterial);
    const float LanternHeight = DGDeck::Height + 325.f;
    Place(Cylinder, FVector(0, 0, LanternHeight), FVector(440, 440, 102), 0,
        FLinearColor(1.f, 0.40f, 0.065f), false, true, BeaconMaterial);
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 382), FVector(520, 520, 24), 0, Stone, false, true, MetalMaterial);
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const float Yaw = Index * 30.f;
        const FVector Radial = FRotator(0, Yaw, 0).Vector();
        Place(Cube, Radial * 221.f + FVector(0, 0, LanternHeight), FVector(15, 17, 114),
            Yaw, Stone, false, false, MetalMaterial);
    }
    if (APointLight* Lantern = World->SpawnActor<APointLight>(FVector(0, 0, LanternHeight + 45.f), FRotator::ZeroRotator))
    {
        UPointLightComponent* Light = Lantern->PointLightComponent;
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetLightColor(FLinearColor(1.f, 0.52f, 0.18f));
        Light->SetIntensity(2700.f);
        Light->SetAttenuationRadius(940.f);
        Light->SetCastShadows(false);
    }

    constexpr int32 Segments = 32;
    for (int32 Index = 0; Index < Segments; ++Index)
    {
        const float Yaw = Index * 360.f / Segments;
        const FVector Radial = FRotator(0, Yaw, 0).Vector();
        Place(Cube, Radial * DGDeck::WalkRadius + FVector(0, 0, DGDeck::Height - 15),
            FVector(DGDeck::OuterRadius - DGDeck::InnerRadius + 15, 128, 30), Yaw, Stone, true, true, MetalMaterial);
        for (const float Radius : {DGDeck::InnerRadius, DGDeck::OuterRadius})
        {
            const float RailLength = 2.f * Radius * FMath::Tan(PI / Segments) + 8.f;
            Place(Cube, Radial * Radius + FVector(0, 0, DGDeck::Height + 87),
                FVector(8, RailLength, 12), Yaw, Ivory, true, false, MetalMaterial);
            Place(Cube, Radial * Radius + FVector(0, 0, DGDeck::Height + 38),
                FVector(6, RailLength, 7), Yaw, Red, true, false, MetalMaterial);
            Place(Cube, Radial * Radius + FVector(0, 0, DGDeck::Height + 46),
                FVector(8, 8, 92), Yaw, Stone, true, false, MetalMaterial);
        }
    }
}
