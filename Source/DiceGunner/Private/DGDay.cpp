#include "DGDefense.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

namespace
{
    using namespace DGInterior;
    constexpr float RoomFloor = Floor;
}

void ADGDefenseMode::BuildInterior()
{
    const auto Place = [this](FVector Position, FVector Size, FLinearColor Color, UMaterialInterface* Surface)
    {
        Position.Z += RoomFloor;
        AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Position, FRotator::ZeroRotator);
        UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(ArenaCube);
        Mesh->SetWorldScale3D(Size / 100.f);
        Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        if (Surface)
        {
            Mesh->SetMaterial(0, Surface);
        }
        if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
        {
            Material->SetVectorParameterValue(TEXT("Color"), Color);
        }
    };

    const FLinearColor Wall(0.48f, 0.35f, 0.20f);
    const FLinearColor Slate(0.14f, 0.18f, 0.20f);
    const FLinearColor Wood(0.28f, 0.11f, 0.055f);
    const FLinearColor Repair(0.09f, 0.34f, 0.24f);
    Place(FVector(0, 0, -16), FVector(720, 650, 32), Slate, MetalMaterial);
    Place(FVector(0, 0, 330), FVector(720, 650, 26), Slate, MetalMaterial);
    for (const float Sign : {-1.f, 1.f})
    {
        Place(FVector(Sign * 350.f, 0, 165), FVector(24, 630, 330), Wall, LighthouseMaterial);
        Place(FVector(0, Sign * 310.f, 165), FVector(700, 24, 330), Wall, LighthouseMaterial);
    }
    Place(Workbench + FVector(0, 0, 48), FVector(110, 180, 96), Wood, MetalMaterial);
    Place(Workbench + FVector(0, 0, 99), FVector(126, 196, 14), Slate, MetalMaterial);
    Place(Workbench + FVector(4, 30, 115), FVector(64, 70, 20), FLinearColor(0.55f, 0.32f, 0.085f), MetalMaterial);
    Place(RepairConsole + FVector(0, 0, 51), FVector(112, 152, 102), Repair, MetalMaterial);
    Place(RepairConsole + FVector(0, 0, 108), FVector(88, 92, 12), FLinearColor(0.10f, 0.56f, 0.32f), BeaconMaterial);
    Place(Bed + FVector(0, 0, 24), FVector(198, 130, 48), Wood, MetalMaterial);
    Place(Bed + FVector(0, 0, 55), FVector(188, 123, 18), FLinearColor(0.19f, 0.29f, 0.43f), nullptr);
    Place(Bed + FVector(-62, 0, 68), FVector(55, 104, 15), FLinearColor(0.72f, 0.63f, 0.48f), nullptr);
    Place(FVector(0, 0, 304), FVector(260, 48, 12), FLinearColor(1.f, 0.76f, 0.43f), BeaconMaterial);
    for (const float X : {-185.f, 180.f})
    {
        if (APointLight* Lamp = GetWorld()->SpawnActor<APointLight>(FVector(X, 0, RoomFloor + 280), FRotator::ZeroRotator))
        {
            UPointLightComponent* Light = Lamp->PointLightComponent;
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetLightColor(FLinearColor(1.f, 0.80f, 0.60f));
            Light->SetIntensity(4400.f);
            Light->SetAttenuationRadius(730.f);
        }
    }
}

void ADGDefenseMode::UpdateExteriorLighting() const
{
    if (ExteriorSun)
    {
        ExteriorSun->GetComponent()->SetIntensity(bDay ? 3.5f : 0.55f);
        ExteriorSun->GetComponent()->SetLightColor(bDay ? FLinearColor(1.f, 0.93f, 0.85f) : FLinearColor(0.56f, 0.72f, 1.f));
    }
    if (ExteriorSky)
    {
        ExteriorSky->GetLightComponent()->SetIntensity(bDay ? 1.1f : 0.38f);
    }
}

void ADGDefenseMode::StartDay()
{
    bDay = true;
    bChoosingFamily = false;
    DayMessage = TEXT("Boss wave cleared.");
    UpdateExteriorLighting();
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (ADGDefender* Player = Cast<ADGDefender>(Controller->GetPawn()))
        {
            Player->EnterPhase(FVector(-125, -156, RoomFloor + 100), FRotator(0, 0, 0), true);
            if (Controller->PlayerCameraManager)
            {
                Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.55f, FLinearColor::Black);
            }
        }
    }
}

void ADGDefenseMode::StartNight()
{
    RestTimer.Invalidate();
    bDay = false;
    bChoosingFamily = false;
    bBreak = true;
    bBossWave = false;
    ++NightNumber;
    PhaseTime = FMath::Max(0.05f, GetDefault<UDGSettings>()->BreakTime);
    UpdateExteriorLighting();
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (ADGDefender* Player = Cast<ADGDefender>(Controller->GetPawn()))
        {
            Player->EnterPhase(FVector(DGDeck::WalkRadius, 0, DGDeck::Height + 100), FRotator(-14, 0, 0), false);
            if (Controller->PlayerCameraManager)
            {
                Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.65f, FLinearColor::Black);
            }
        }
    }
}

EDGDayStation ADGDefenseMode::GetDayStation(const ADGDefender& Player) const
{
    struct FStationLocation { EDGDayStation Station; FVector Position; };
    const FStationLocation Stations[] = {{EDGDayStation::Repair, RepairConsole},
        {EDGDayStation::Workshop, Workbench}, {EDGDayStation::Bed, Bed}};
    EDGDayStation Closest = EDGDayStation::None;
    double ClosestDistance = FMath::Square(GetDefault<UDGSettings>()->InteractionRange);
    for (const FStationLocation& Station : Stations)
    {
        const double Distance = FVector::DistSquared2D(Player.GetActorLocation(), Station.Position);
        if (Distance < ClosestDistance)
        {
            Closest = Station.Station;
            ClosestDistance = Distance;
        }
    }
    return Closest;
}

bool ADGDefenseMode::Spend(int32 Cost)
{
    Cost = FMath::Max(0, Cost);
    if (Salvage < Cost)
    {
        DayMessage = TEXT("Not enough salvage.");
        return false;
    }
    Salvage -= Cost;
    return true;
}

int32 ADGDefenseMode::GetUpgradeCost(const ADGDefender& Player) const
{
    const FDGWeaponFamily& Family = GetDefault<UDGSettings>()->GetWeaponFamily(Player.Weapon->GetFamily());
    return FMath::Max(0, Family.UpgradeCost) * FMath::Max(1, Player.Weapon->GetRank());
}

void ADGDefenseMode::Interact(ADGDefender& Player)
{
    if (!bDay || IsResting() || bDefeated)
    {
        return;
    }
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const EDGDayStation Station = GetDayStation(Player);
    if (Station != EDGDayStation::Workshop)
    {
        bChoosingFamily = false;
    }
    switch (Station)
    {
    case EDGDayStation::Repair:
        if (LighthouseHP >= Rules.LighthouseHP)
        {
            DayMessage = TEXT("Lighthouse is already at full health.");
        }
        else if (Spend(Rules.RepairCost))
        {
            LighthouseHP = FMath::Min(Rules.LighthouseHP, LighthouseHP + FMath::Max(1.f, Rules.RepairHealth));
            DayMessage = TEXT("Lighthouse repaired.");
        }
        break;
    case EDGDayStation::Workshop:
    {
        const EDGWeaponFamily Family = Player.Weapon->GetFamily();
        if (Family == EDGWeaponFamily::Starter)
        {
            bChoosingFamily = !bChoosingFamily;
        }
        else if (Player.Weapon->GetRank() >= Rules.GetWeaponFamily(Family).MaxRank)
        {
            DayMessage = TEXT("Weapon is already at maximum rank.");
        }
        else
        {
            bChoosingFamily = !bChoosingFamily;
        }
        break;
    }
    case EDGDayStation::Bed:
        if (APlayerController* Controller = Player.GetController<APlayerController>())
        {
            if (Controller->PlayerCameraManager)
            {
                Controller->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.65f, FLinearColor::Black, false, true);
            }
        }
        GetWorldTimerManager().SetTimer(RestTimer, this, &ADGDefenseMode::StartNight, 0.8f, false);
        break;
    default:
        DayMessage = TEXT("Approach the repair console, workbench or bed.");
        break;
    }
}

EDGWeaponFamily ADGDefenseMode::GetFamilyForSlot(int32 Slot)
{
    constexpr EDGWeaponFamily Families[] = {EDGWeaponFamily::Sniper, EDGWeaponFamily::Shotgun, EDGWeaponFamily::AR};
    return Slot >= 0 && Slot < UE_ARRAY_COUNT(Families) ? Families[Slot] : EDGWeaponFamily::Starter;
}

void ADGDefenseMode::ChooseFamily(ADGDefender& Player, int32 Slot)
{
    if (!bDay || !bChoosingFamily || GetDayStation(Player) != EDGDayStation::Workshop)
    {
        return;
    }
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const EDGWeaponFamily Current = Player.Weapon->GetFamily();
    if (Current == EDGWeaponFamily::Starter)
    {
        const EDGWeaponFamily Family = GetFamilyForSlot(Slot);
        const FDGWeaponFamily& Data = Rules.GetWeaponFamily(Family);
        if (Family != EDGWeaponFamily::Starter && Spend(Data.UnlockCost))
        {
            Player.Weapon->EquipFamily(Family);
            bChoosingFamily = false;
            DayMessage = Data.Name + TEXT(" unlocked.");
        }
    }
    else
    {
        const FDGWeaponFamily& Data = Rules.GetWeaponFamily(Current);
        if (Slot >= 0 && Slot < 2 && Player.Weapon->GetRank() < Data.MaxRank && Spend(GetUpgradeCost(Player))
            && Player.Weapon->UpgradeBranch(Slot))
        {
            DayMessage = Data.GetBranch(Slot).Name + TEXT(" upgraded.");
            bChoosingFamily = false;
        }
    }
}
