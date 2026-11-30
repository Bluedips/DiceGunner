#include "DGDefense.h"
#include "Components/InstancedStaticMeshComponent.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "DGStory.h"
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

namespace
{
    constexpr float BeaconHeight = DGDeck::Height + 325.f;
}

ADGDefenseMode::ADGDefenseMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ADGDefender::StaticClass();
    HUDClass = ADGDefenseHUD::StaticClass();
    Story = CreateDefaultSubobject<UDGStory>(TEXT("Story"));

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
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> NightSky(
        TEXT("/Game/DiceGunner/Materials/M_StarryNightSky.M_StarryNightSky"));
    OceanMaterial = Ocean.Object;
    AttackWaterMaterial = AttackWater.Object;
    LighthouseMaterial = Lighthouse.Object;
    MetalMaterial = Metal.Object;
    BeaconMaterial = Beacon.Object;
    NightSkyMaterial = NightSky.Object;
}

AActor* ADGDefenseMode::ChoosePlayerStart_Implementation(AController* Player)
{
    const FVector Location = bDay ? DGInterior::Spawn : FVector(DGDeck::WalkRadius, 0, DGDeck::Height + 100);
    if (APlayerStart* Start = GetWorld()->SpawnActor<APlayerStart>(Location, FRotator::ZeroRotator))
    {
        return Start;
    }
    return Super::ChoosePlayerStart_Implementation(Player);
}

void ADGDefenseMode::StartPlay()
{
    BuildArena();
    BuildDistantLighthouses();
    BuildInterior();
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    LighthouseHP = FMath::Max(1.f, Rules.LighthouseHP);
    PhaseTime = FMath::Max(0.05f, Rules.BreakTime);
    Super::StartPlay();
    StartDay();
}

void ADGDefenseMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDefeated || bDay || !HasMatchStarted())
    {
        return;
    }
    TickNightWeather(DeltaSeconds);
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
    PendingEnemies = bBossWave ? 1 : FMath::Max(1, Rules.FirstWaveEnemies + (Wave - 1) * Rules.EnemiesPerWave);
    SpawnTime = 0.f;
}

void ADGDefenseMode::SpawnMonster()
{
    if (SpawnMonster(bBossPending))
    {
        --PendingEnemies;
        bBossPending = false;
    }
    SpawnTime = FMath::Max(0.05f, GetDefault<UDGSettings>()->SpawnInterval);
}

bool ADGDefenseMode::SpawnMonster(bool bBoss)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const float Angle = FMath::FRandRange(-PI, PI);
    const FDGEnemyStats& Stats = bBoss ? Rules.Boss : Rules.Monster;
    const float SpawnRadius = FMath::Max(Rules.GetEnemyAttackRadius() + 500.f, Rules.EnemySpawnRadius);
    const FVector Spawn = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * SpawnRadius
        + FVector::UpVector * (DGDeck::SeaHeight + 52.f * Stats.Size);
    if (ADGSeaMonster* Monster = GetWorld()->SpawnActor<ADGSeaMonster>(Spawn, (-Spawn).Rotation()))
    {
        Monster->Initialize(Stats, bBoss, FVector::ZeroVector);
        Enemies.Add(Monster);
        return true;
    }
    return false;
}

void ADGDefenseMode::SummonBossMinions()
{
    if (IsDay() || bDefeated || !bBossWave)
    {
        return;
    }
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    int32 MinionsAlive = 0;
    for (const ADGSeaMonster* Enemy : Enemies)
    {
        MinionsAlive += IsValid(Enemy) && !Enemy->IsBoss();
    }
    const int32 Count = FMath::Min(Rules.BossHowlSummons, Rules.BossSummonLimit - MinionsAlive);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        SpawnMonster(false);
    }
}

void ADGDefenseMode::MonsterDefeated(ADGSeaMonster* Monster, int32 XP, int32 Reward, AController* Killer)
{
    if (Enemies.Remove(Monster) == 0)
    {
        return;
    }
    if (Monster->IsBoss())
    {
        for (ADGSeaMonster* Enemy : Enemies)
        {
            if (IsValid(Enemy))
            {
                Enemy->Destroy();
            }
        }
        Enemies.Reset();
    }
    if (ADGDefender* Player = Killer ? Cast<ADGDefender>(Killer->GetPawn()) : nullptr)
    {
        Salvage += FMath::Max(0, Reward);
        Player->Progression->GainXP(XP);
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

void ADGDefenseMode::BuildDistantLighthouses()
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const int32 Count = FMath::Clamp(Rules.DistantLighthousesPerSide, 0, 20);
    if (Count == 0 || !ArenaCylinder)
    {
        return;
    }
    DistantLighthouses = GetWorld()->SpawnActor<AActor>();
    if (!DistantLighthouses)
    {
        return;
    }
    const float Spacing = FMath::Max(1000.f, Rules.DistantLighthouseSpacing);
    struct FPartGroup
    {
        UStaticMesh* Mesh;
        UMaterialInterface* Material;
        FLinearColor Color;
        UInstancedStaticMeshComponent* Component;
    };
    TArray<FPartGroup> Groups;
    BuildLighthouseExterior([this, Count, Spacing, &Groups](UStaticMesh* Mesh, FVector Position,
        FVector Dimensions, float Yaw, FLinearColor Color, bool, bool, UMaterialInterface* Material)
    {
        const FPartGroup* Group = Groups.FindByPredicate([=](const FPartGroup& Entry)
        {
            return Entry.Mesh == Mesh && Entry.Material == Material && Entry.Color == Color;
        });
        if (!Group)
        {
            UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(DistantLighthouses);
            Part->SetStaticMesh(Mesh);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetMaterial(0, Material);
            if (!DistantLighthouses->GetRootComponent())
            {
                DistantLighthouses->SetRootComponent(Part);
            }
            else
            {
                Part->SetupAttachment(DistantLighthouses->GetRootComponent());
            }
            DistantLighthouses->AddInstanceComponent(Part);
            Group = &Groups.Add_GetRef({Mesh, Material, Color, Part});
        }
        for (int32 Index = 1; Index <= Count && Index * Spacing < DGDeck::SeaHalfExtent; ++Index)
        {
            for (const float Side : {-1.f, 1.f})
            {
                Group->Component->AddInstance(FTransform(FRotator(0, Yaw, 0),
                    Position + FVector(0, Index * Spacing * Side, 0), Dimensions / 100.f));
            }
        }
    });
    for (const FPartGroup& Group : Groups)
    {
        Group.Component->RegisterComponent();
        if (UMaterialInstanceDynamic* Tint = Group.Component->CreateDynamicMaterialInstance(0))
        {
            Tint->SetVectorParameterValue(TEXT("Color"), Group.Color);
        }
    }
    for (int32 Index = 1; Index <= Count && Index * Spacing < DGDeck::SeaHalfExtent; ++Index)
    {
        for (const float Side : {-1.f, 1.f})
        {
            const FVector Offset(0, Index * Spacing * Side, 0);
            DistantLighthouseLights.Add(SpawnLighthouseLight(Offset, true));
            DistantLighthouseLights.Add(SpawnLighthouseLight(Offset, false));
        }
    }
}

APointLight* ADGDefenseMode::SpawnLighthouseLight(const FVector& Offset, bool bLantern)
{
    const float Height = bLantern ? BeaconHeight + 45.f : DGDeck::SeaHeight + 500.f;
    APointLight* Lamp = GetWorld()->SpawnActor<APointLight>(Offset + FVector(0, 0, Height), FRotator::ZeroRotator);
    if (Lamp)
    {
        UPointLightComponent* Light = Lamp->PointLightComponent;
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetLightColor(FLinearColor(1.f, 0.62f, 0.29f));
        Light->SetAttenuationRadius(bLantern ? 2550.f : 1930.f);
        Light->SetVolumetricScatteringIntensity(bLantern ? 0.5f : 0.15f);
        Light->SetCastShadows(false);
        Light->SetIntensity(bLantern ? 15000.f : 3600.f);
    }
    return Lamp;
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
    if (NightSkyMaterial && ArenaSphere)
    {
        NightSkyDome = World->SpawnActor<AStaticMeshActor>();
        if (NightSkyDome)
        {
            UStaticMeshComponent* Dome = NightSkyDome->GetStaticMeshComponent();
            Dome->SetMobility(EComponentMobility::Movable);
            Dome->SetStaticMesh(ArenaSphere);
            Dome->SetWorldScale3D(FVector(2.1f * DGDeck::SeaHalfExtent / 100.f));
            Dome->SetMaterial(0, NightSkyMaterial);
            Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Dome->SetCastShadow(false);
            Dome->SetVisibleInRayTracing(false);
        }
    }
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
    ExteriorFog = World->SpawnActor<AExponentialHeightFog>();
    if (ExteriorFog)
    {
        UExponentialHeightFogComponent* Fog = ExteriorFog->GetComponent();
        Fog->SetFogDensity(0.028f);
        Fog->SetStartDistance(4200.f);
        Fog->SetFogMaxOpacity(0.86f);
    }

    const FLinearColor Sea(0.008f, 0.076f, 0.108f);
    const FLinearColor Stone(0.11f, 0.135f, 0.14f);
    OceanSurface = Place(Cube, FVector(0, 0, DGDeck::SeaHeight - 12),
        FVector(2.f * DGDeck::SeaHalfExtent, 2.f * DGDeck::SeaHalfExtent, 24), 0, Sea, false, false, OceanMaterial);
    if (OceanSurface)
    {
        OceanSurface->SetScalarParameterValue(TEXT("ZoneRadius"), 0.f);
    }
    const float AttackRadius = GetDefault<UDGSettings>()->GetEnemyAttackRadius();
    const float Diameter = 2.f * AttackRadius;
    AttackWaterSurface = Place(Cylinder, FVector(0, 0, DGDeck::SeaHeight + 3.f),
        FVector(Diameter, Diameter, 2.f), 0, FLinearColor(0.32f, 0.023f, 0.031f), false, false, AttackWaterMaterial);
    if (AttackWaterSurface)
    {
        AttackWaterSurface->SetScalarParameterValue(TEXT("ZoneRadius"), AttackRadius);
    }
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
    BuildLighthouseExterior([&Place](UStaticMesh* Mesh, FVector Position, FVector Dimensions, float Yaw,
        FLinearColor Color, bool bWalkable, bool bBlocksShots, UMaterialInterface* Material)
    {
        Place(Mesh, Position, Dimensions, Yaw, Color, bWalkable, bBlocksShots, Material);
    });
    BeaconLamp = SpawnLighthouseLight(FVector::ZeroVector, true);
    ShoreLight = SpawnLighthouseLight(FVector::ZeroVector, false);
}

void ADGDefenseMode::BuildLighthouseExterior(TFunctionRef<void(UStaticMesh*, FVector, FVector, float,
    FLinearColor, bool, bool, UMaterialInterface*)> Place) const
{
    UStaticMesh* Cube = ArenaCube;
    UStaticMesh* Cylinder = ArenaCylinder;
    const FLinearColor Stone(0.11f, 0.135f, 0.14f);
    const FLinearColor Ivory(0.67f, 0.59f, 0.45f);
    const FLinearColor Red(0.31f, 0.056f, 0.042f);
    Place(Cylinder, FVector(0, 0, -92), FVector(950, 950, 42), 0, Stone, false, true, LighthouseMaterial);
    for (int32 Band = 0; Band < 4; ++Band)
    {
        Place(Cylinder, FVector(0, 0, 64 + Band * 312), FVector(660, 660, 313), 0,
            Band % 2 ? Red : Ivory, false, true, LighthouseMaterial);
        Place(Cylinder, FVector(0, 0, 219 + Band * 312), FVector(674, 674, 12), 0, Stone, false, false, MetalMaterial);
    }
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 100), FVector(625, 625, 240), 0, Red, true, true, LighthouseMaterial);
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 247), FVector(730, 730, 56), 0, Stone, false, true, MetalMaterial);
    const float LanternHeight = BeaconHeight;
    Place(Cylinder, FVector(0, 0, LanternHeight), FVector(440, 440, 102), 0,
        FLinearColor(3.f, 1.20f, 0.195f), false, true, BeaconMaterial);
    Place(Cylinder, FVector(0, 0, DGDeck::Height + 382), FVector(520, 520, 24), 0, Stone, false, true, MetalMaterial);
    for (int32 Index = 0; Index < 12; ++Index)
    {
        const float Yaw = Index * 30.f;
        const FVector Radial = FRotator(0, Yaw, 0).Vector();
        Place(Cube, Radial * 221.f + FVector(0, 0, LanternHeight), FVector(15, 17, 114),
            Yaw, Stone, false, false, MetalMaterial);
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
