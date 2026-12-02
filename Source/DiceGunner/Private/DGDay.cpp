#include "DGDefense.h"
#include "DGWeather.h"

#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DGCombat.h"
#include "DGStory.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/TextRenderActor.h"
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
        return Mesh;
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
    Place(Communicator + FVector(0, 0, 50), FVector(100, 68, 100), Slate, MetalMaterial);
    Place(Communicator + FVector(0, 0, 114), FVector(85, 47, 26), FLinearColor(0.25f, 0.32f, 0.29f), MetalMaterial);
    Place(Communicator + FVector(25, 0, 129), FVector(11, 11, 7), FLinearColor(1.f, 0.26f, 0.09f), BeaconMaterial);
    Place(Communicator + FVector(-29, -11, 154), FVector(5, 5, 62), Slate, MetalMaterial);
    const FVector Board(-175.f, -291.f, 171.f);
    Place(Board, FVector(91.f, 7.f, 61.f), Wood, MetalMaterial)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const FVector MemoPosition = Board + FVector(-23.f, 4.2f, 12.f);
    SevenMemoPaper = Place(MemoPosition, FVector(28.f, 0.65f, 25.f),
        FLinearColor(0.94f, 0.83f, 0.48f), MemoPaperMaterial);
    SevenMemoPaper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SevenMemoPaper->SetVisibility(false);
    if (ATextRenderActor* Memo = GetWorld()->SpawnActor<ATextRenderActor>(
        MemoPosition + FVector(0.f, 0.7f, RoomFloor), FRotator(0.f, 90.f, 0.f)))
    {
        SevenMemoText = Memo->GetTextRender();
        SevenMemoText->SetText(FText::FromString(FString::Printf(TEXT("NO. 07\n%s"), UDGStory::GetSevenNumber())));
        SevenMemoText->SetHorizontalAlignment(EHTA_Center);
        SevenMemoText->SetVerticalAlignment(EVRTA_TextCenter);
        SevenMemoText->SetWorldSize(4.6f);
        SevenMemoText->SetTextRenderColor(FColor::Black);
        SevenMemoText->SetVisibility(false);
    }
    Place(Radio + FVector(0, 0, 43), FVector(96, 74, 86), Wood, MetalMaterial);
    Place(Radio + FVector(0, 0, 101), FVector(75, 49, 30), FLinearColor(0.43f, 0.23f, 0.09f), MetalMaterial);
    Place(Radio + FVector(0, 23, 102), FVector(52, 6, 17), Slate, MetalMaterial);
    Place(Radio + FVector(-28, 0, 129), FVector(4, 4, 40), Slate, MetalMaterial);
    Place(BrightnessLever + FVector(0, 0, 49), FVector(52, 64, 98), Slate, MetalMaterial);
    BrightnessLeverHandle = Place(BrightnessLever + FVector(-12, 0, 112), FVector(9, 14, 45),
        FLinearColor(0.85f, 0.29f, 0.08f), BeaconMaterial);
    SetBrightnessLevel(0);
    if (GetDefault<UDGSettings>()->bEnableWeatherTestConsole)
    {
        Place(WeatherConsole + FVector(0, 0, 49), FVector(58, 58, 98), Slate, MetalMaterial);
        Place(WeatherConsole + FVector(0, 4, 104), FVector(53, 46, 13), FLinearColor(0.11f, 0.58f, 0.9f), BeaconMaterial);
    }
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
    const FDGNightWeather& Weather = GetWeatherForDay(NightNumber);
    const bool bDisplayDay = bDay && !bMainMenuOpen;
    if (AttackWaterMarker)
    {
        AttackWaterMarker->SetActorHiddenInGame(bMainMenuOpen);
    }
    const bool bWetNight = !bDisplayDay && Weather.RainStreaks > 0;
    const float WaveSpeed = !bDisplayDay && Weather.bLightning ? 3.f : 1.f;
    if (OceanSurface)
    {
        OceanSurface->SetScalarParameterValue(TEXT("SurfaceBrightness"), bDisplayDay ? 1.f : Weather.SeaBrightness);
        OceanSurface->SetScalarParameterValue(TEXT("Specular"), bWetNight ? 0.f : (bDisplayDay ? 0.14f : 0.1f));
        OceanSurface->SetScalarParameterValue(TEXT("WeatherRoughness"), bWetNight ? 1.f : 0.34f);
        OceanSurface->SetScalarParameterValue(TEXT("WaveSpeed"), WaveSpeed);
    }
    if (AttackWaterSurface)
    {
        AttackWaterSurface->SetScalarParameterValue(TEXT("WaveSpeed"), WaveSpeed);
    }
    if (NightSkyDome)
    {
        NightSkyDome->SetActorHiddenInGame(bDisplayDay || !Weather.bStars);
    }
    if (DistantLighthouses)
    {
        DistantLighthouses->SetActorHiddenInGame(bDisplayDay);
    }
    for (APointLight* Lamp : DistantLighthouseLights)
    {
        if (Lamp)
        {
            Lamp->PointLightComponent->SetVisibility(!bDisplayDay);
        }
    }
    if (ExteriorSun)
    {
        ExteriorSun->SetActorRotation(bDisplayDay ? FRotator(-39.f, -42.f, 0.f) : FRotator(-22.f, -152.f, 0.f));
        if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(ExteriorSun->GetLightComponent()))
        {
            Sun->SetIntensity(bDisplayDay ? 3.5f : Weather.Moonlight);
            const float MoonDiskVisibility = bWetNight ? 0.f : 1.f;
            Sun->SetAtmosphereSunDiskColorScale(FLinearColor(
                MoonDiskVisibility, MoonDiskVisibility, MoonDiskVisibility));
            Sun->SetLightColor(bDisplayDay ? FLinearColor(1.f, 0.93f, 0.85f) : FLinearColor(0.56f, 0.72f, 1.f));
            Sun->SetVolumetricScatteringIntensity(bDisplayDay ? 1.f : 0.15f);
        }
    }
    if (ExteriorSky)
    {
        ExteriorSky->GetLightComponent()->SetIntensity(bDisplayDay ? 1.1f : Weather.SkyLight);
    }
    if (ExteriorFog)
    {
        ExteriorFog->GetComponent()->SetFogInscatteringColor(
            bDisplayDay ? FLinearColor(0.30f, 0.47f, 0.59f) : Weather.FogColor);
        ExteriorFog->GetComponent()->SetFogDensity(bDisplayDay ? 0.028f : Weather.FogDensity);
        ExteriorFog->GetComponent()->SetStartDistance(bMainMenuOpen ? 12000.f : (bDisplayDay ? 4200.f : Weather.FogStart));
        ExteriorFog->GetComponent()->SetFogMaxOpacity(bMainMenuOpen ? 1.f : 0.86f);
        ExteriorFog->GetComponent()->SetVolumetricFog(!bDisplayDay);
    }
    if (BeaconLamp)
    {
        BeaconLamp->PointLightComponent->SetIntensity(bDisplayDay ? 2700.f : 15000.f * (1.f + BrightnessLevel * 0.55f));
    }
    if (ShoreLight)
    {
        ShoreLight->PointLightComponent->SetIntensity(bDisplayDay ? 0.f : 3600.f * (1.f + BrightnessLevel * 0.55f));
    }
}

const FDGNightWeather& ADGDefenseMode::GetWeatherForDay(int32 Day) const
{
    return FDGNightWeather::ForDay(bMainMenuOpen ? MenuWeather : (IsWeatherOverrideActive() ? WeatherOverride : Day));
}

void ADGDefenseMode::TickNightWeather(float DeltaSeconds)
{
    NightAge += DeltaSeconds;
    TickSevenCollapse(DeltaSeconds);
    const FDGNightWeather& Weather = GetWeatherForDay(NightNumber);
    if (Weather.RainStreaks > 0)
    {
        UpdateRain(Weather);
    }
    if (Weather.bLightning && ExteriorSun)
    {
        ExteriorSun->GetLightComponent()->SetIntensity(Weather.Moonlight + 8.f * Weather.Lightning(NightAge));
    }
}

void ADGDefenseMode::UpdateRain(const FDGNightWeather& Weather)
{
    constexpr float UpdateInterval = 1.f / 30.f;
    if (NightAge - RainLastUpdate < UpdateInterval)
    {
        return;
    }
    RainLastUpdate = NightAge;
    if (!RainLines)
    {
        if (GetNetMode() == NM_DedicatedServer)
        {
            return;
        }
        AActor* RainActor = GetWorld()->SpawnActor<AActor>();
        if (!RainActor)
        {
            return;
        }
        RainLines = NewObject<ULineBatchComponent>(RainActor, TEXT("RainStreaks"));
        RainActor->SetRootComponent(RainLines);
        RainLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RainLines->SetCanEverAffectNavigation(false);
        RainLines->SetCastShadow(false);
        RainActor->AddInstanceComponent(RainLines);
        RainLines->RegisterComponent();
        RainLines->SetComponentTickEnabled(false);
    }

    constexpr float Radius = 1150.f;
    constexpr float Tall = 1350.f;
    const FVector RainOrigin = bMainMenuOpen && MainMenuCamera
        ? MainMenuCamera->GetActorLocation() + MainMenuCamera->GetActorForwardVector() * 1100.f - FVector(0, 0, 550.f)
        : FVector(0, 0, DGDeck::Height - 550.f);
    const int32 Count = Weather.RainStreaks * 2;
    RainLines->BatchedLines.Reset(Count);
    FRandomStream Placement(413);
    const FVector StreakDirection = FVector(Weather.Wind, 0, -1).GetSafeNormal();
    const FLinearColor Color(0.23f, 0.36f, 0.47f);
    const auto Wrap = [](float Value) { return Value - FMath::FloorToFloat(Value); };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Fall = NightAge * Placement.FRandRange(0.78f, 1.45f);
        const float OffsetX = Placement.FRand();
        const float OffsetY = Placement.FRand();
        const float OffsetZ = Placement.FRand();
        const float X = 2.f * Radius * (Wrap(OffsetX + Fall * Tall * Weather.Wind / (2.f * Radius)) - 0.5f);
        const float Y = 2.f * Radius * (OffsetY - 0.5f);
        const float Z = Tall * Wrap(OffsetZ - Fall);
        const FVector Start = RainOrigin + FVector(X, Y, Z);
        const FVector End = Start + StreakDirection * Placement.FRandRange(52.f, 90.f);
        RainLines->BatchedLines.Emplace(Start, End, Color, -1.f, 0.f, SDPG_World);
    }
    RainLines->SetVisibility(true);
    RainLines->MarkRenderStateDirty();
}

void ADGDefenseMode::StartDay()
{
    bDay = true;
    TickSevenCollapse(3.f);
    if (NightAmbience)
    {
        NightAmbience->FadeOut(0.7f, 0.f);
        NightAmbience = nullptr;
    }
    if (RainLines)
    {
        RainLines->SetVisibility(false);
        RainLines->Flush();
    }
    SetWorkshopOpen(false);
    DayMessage = NightNumber > 0 ? (IsKoreanUI() ? TEXT("보스를 물리쳤습니다.") : TEXT("Boss wave cleared.")) : FString();
    UpdateExteriorLighting();
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (ADGDefender* Player = Cast<ADGDefender>(Controller->GetPawn()))
        {
            Player->EnterPhase(DGInterior::Spawn, FRotator(0, -68, 0), true);
            if (Controller->PlayerCameraManager)
            {
                Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.55f, FLinearColor::Black);
            }
        }
    }
    Story->BeginDay(GetDayNumber());
}

void ADGDefenseMode::StartNight()
{
    RestTimer.Invalidate();
    bDay = false;
    Story->EndDay();
    SetWorkshopOpen(false);
    bBreak = true;
    bBossWave = false;
    ++NightNumber;
    ResetNightlyEnergyCarriers();
    NightAge = 0.f;
    RainLastUpdate = -1.f;
    PhaseTime = FMath::Max(0.05f, GetDefault<UDGSettings>()->BreakTime);
    UpdateExteriorLighting();
    NightAmbience = GetWeatherForDay(NightNumber).PlayAmbience(*this);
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
        {EDGDayStation::Workshop, Workbench}, {EDGDayStation::Bed, Bed},
        {EDGDayStation::Communicator, Communicator}, {EDGDayStation::Radio, Radio},
        {EDGDayStation::WeatherTest, WeatherConsole}, {EDGDayStation::Brightness, BrightnessLever}};
    const bool bWeatherConsoleEnabled = GetDefault<UDGSettings>()->bEnableWeatherTestConsole;
    EDGDayStation Closest = EDGDayStation::None;
    double ClosestDistance = FMath::Square(GetDefault<UDGSettings>()->InteractionRange);
    for (const FStationLocation& Station : Stations)
    {
        if (Station.Station == EDGDayStation::WeatherTest && !bWeatherConsoleEnabled)
        {
            continue;
        }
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
        DayMessage = (IsKoreanUI() ? TEXT("에너지가 부족합니다.") : TEXT("Not enough energy."));
        return false;
    }
    Salvage -= Cost;
    return true;
}

void ADGDefenseMode::BrowseWorkshop(const ADGDefender& Player, int32 Direction)
{
    if (bDay && bWorkshopOpen && GetDayStation(Player) == EDGDayStation::Workshop)
    {
        const int32 PageCount = FMath::DivideAndRoundUp(Player.Weapon->GetAvailableNodes().Num(), WorkshopSlots);
        WorkshopPage = FMath::Clamp(WorkshopPage + Direction, 0, FMath::Max(0, PageCount - 1));
    }
}

void ADGDefenseMode::SetWorkshopOpen(bool bOpen)
{
    if (bWorkshopOpen == bOpen)
    {
        return;
    }
    bWorkshopOpen = bOpen;
    WorkshopPage = 0;
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        Controller->SetIgnoreLookInput(bOpen);
        Controller->SetIgnoreMoveInput(bOpen);
        const ADGDefender* Player = Cast<ADGDefender>(Controller->GetPawn());
        const bool bShowCursor = bOpen || (Player && !Player->Progression->GetOffers().IsEmpty());
        Controller->bShowMouseCursor = bShowCursor;
        if (bShowCursor)
        {
            FInputModeGameAndUI InputMode;
            InputMode.SetHideCursorDuringCapture(false);
            Controller->SetInputMode(InputMode);
        }
        else
        {
            Controller->SetInputMode(FInputModeGameOnly());
        }
    }
}

void ADGDefenseMode::Interact(ADGDefender& Player)
{
    if (!bDay || IsResting() || bDefeated || Story->IsEndingFinished())
    {
        return;
    }
    if (Story->IsOpen())
    {
        Story->Advance();
        return;
    }
    if (Story->IsDialOpen())
    {
        Story->CloseDial();
        return;
    }
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const EDGDayStation Station = GetDayStation(Player);
    if (Story->IsEndingDay() && Station != EDGDayStation::Communicator)
    {
        DayMessage = (IsKoreanUI() ? TEXT("통신기를 확인하세요.") : TEXT("Check the communicator."));
        return;
    }
    if (Station != EDGDayStation::Workshop)
    {
        SetWorkshopOpen(false);
    }
    switch (Station)
    {
    case EDGDayStation::Communicator:
        if (Story->IsRinging())
        {
            Story->AnswerCall();
        }
        else if (Story->CanContactNeighbor())
        {
            Story->OpenDial();
        }
        break;
    case EDGDayStation::Radio:
    {
        const FDGNightWeather& Weather = GetWeatherForDay(GetDayNumber());
        Story->TuneRadio(Weather.Forecast, Weather.EnglishForecast);
        break;
    }
    case EDGDayStation::Brightness:
        SetBrightnessLevel((BrightnessLevel + 1) % 3);
        break;
    case EDGDayStation::WeatherTest:
        WeatherOverride = (WeatherOverride + 1) % (FDGNightWeather::PresetCount + 1);
        if (IsWeatherOverrideActive())
        {
            const FDGNightWeather Weather = GetWeatherForDay(GetDayNumber());
            DayMessage = IsKoreanUI()
                ? FString::Printf(TEXT("시험 날씨 설정: %s"), Weather.KoreanName)
                : FString::Printf(TEXT("Test weather set to %s."), Weather.Name);
        }
        else
        {
            DayMessage = IsKoreanUI() ? TEXT("시험 날씨 설정을 자동으로 되돌렸습니다.") : TEXT("Test weather reset to automatic.");
        }
        break;
    case EDGDayStation::Repair:
        if (LighthouseHP >= Rules.LighthouseHP)
        {
            DayMessage = (IsKoreanUI() ? TEXT("등대의 내구도가 가득 찼습니다.") : TEXT("Lighthouse is already at full health."));
        }
        else if (Spend(Rules.RepairCost))
        {
            LighthouseHP = FMath::Min(Rules.LighthouseHP, LighthouseHP + FMath::Max(1.f, Rules.RepairHealth));
            DayMessage = (IsKoreanUI() ? TEXT("등대를 수리했습니다.") : TEXT("Lighthouse repaired."));
        }
        break;
    case EDGDayStation::Workshop:
        SetWorkshopOpen(!bWorkshopOpen);
        break;
    case EDGDayStation::Bed:
        if (Story->IsFirstBriefingRequired())
        {
            DayMessage = (IsKoreanUI() ? TEXT("잠들기 전에 통신을 받으세요.") : TEXT("Answer the communicator before sleeping."));
            break;
        }
        if (Story->IsFirstNeighborCallRequired())
        {
            DayMessage = (IsKoreanUI() ? TEXT("이웃 등대의 연락을 기다리세요.") : TEXT("Wait for the neighboring lighthouse's call."));
            break;
        }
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
        DayMessage = (IsKoreanUI() ? TEXT("사용할 장치에 가까이 가세요.") : TEXT("Approach a station to interact."));
        break;
    }
}

void ADGDefenseMode::SetBrightnessLevel(int32 Level)
{
    BrightnessLevel = FMath::Clamp(Level, 0, 2);
    if (BrightnessLeverHandle)
    {
        BrightnessLeverHandle->SetWorldRotation(FRotator(-38.f + BrightnessLevel * 38.f, 0, 0));
    }
}

bool ADGDefenseMode::ChooseStoryOption(int32 Slot)
{
    if (!bDay)
    {
        return false;
    }
    if (Story->ChooseDoor(Slot))
    {
        return true;
    }
    if (!Story->ChooseSevenHelp(Slot))
    {
        return false;
    }
    if (Story->HasPromisedSevenHelp())
    {
        SetBrightnessLevel(FMath::Max(1, BrightnessLevel));
    }
    return true;
}

void ADGDefenseMode::SelectWorkshopItem(ADGDefender& Player, int32 Slot)
{
    if (!bDay || !bWorkshopOpen || GetDayStation(Player) != EDGDayStation::Workshop)
    {
        return;
    }
    const TArray<const FDGWeaponUpgrade*> Nodes = Player.Weapon->GetAvailableNodes();
    const int32 Index = WorkshopPage * WorkshopSlots + Slot;
    if (Slot < 0 || Slot >= WorkshopSlots || !Nodes.IsValidIndex(Index))
    {
        return;
    }
    const FDGWeaponUpgrade& Data = *Nodes[Index];
    if (!Player.Weapon->CanUpgradeNode(Data.Node))
    {
        DayMessage = (IsKoreanUI() ? TEXT("이미 최대 단계이거나 현재 구성에서는 선택할 수 없습니다.") : TEXT("This node is maxed or incompatible."));
    }
    else if (Spend(Player.Weapon->GetNodeCost(Data.Node)) && Player.Weapon->UpgradeNode(Data.Node))
    {
        if (IsKoreanUI())
        {
            const FString& Name = Data.KoreanName.IsEmpty() ? Data.Name : Data.KoreanName;
            DayMessage = Name + (Data.MaxRank == 1 ? TEXT(" 해금 완료") : TEXT(" 강화 완료"));
        }
        else
        {
            DayMessage = Data.Name + (Data.MaxRank == 1 ? TEXT(" unlocked.") : TEXT(" upgraded."));
        }
    }
}
