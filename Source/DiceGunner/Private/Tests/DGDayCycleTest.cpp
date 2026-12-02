#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGCombat.h"
#include "DGStory.h"
#include "DGWeather.h"
#include "DGImpactEffect.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGDayCycleTest, "DiceGunner.ZCycle.BossDawnWorkshopSleep",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGDayCycleTest::RunTest(const FString& Parameters)
{
    ADGDefenseMode* Mode = nullptr;
    ADGDefender* Player = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (World && World->IsGameWorld())
        {
            Mode = World->GetAuthGameMode<ADGDefenseMode>();
            APlayerController* Controller = World->GetFirstPlayerController();
            Player = Controller ? Cast<ADGDefender>(Controller->GetPawn()) : nullptr;
            if (Mode && Player)
            {
                break;
            }
        }
    }
    if (!TestNotNull(TEXT("Defense mode"), Mode) || !TestNotNull(TEXT("Defender"), Player))
    {
        return false;
    }

    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    for (const int32 Choice : {0, 1})
    {
        UDGStory* Branch = NewObject<UDGStory>(Mode);
        Branch->RegisterComponent();
        Branch->BeginDay(1);
        Branch->AnswerCall();
        while (Branch->IsOpen())
        {
            Branch->Advance();
        }
        Branch->BeginDay(5);
        Branch->AnswerCall();
        Branch->Advance();
        const auto DialSeven = [Branch]()
        {
            Branch->OpenDial();
            for (const int32 Digit : {7, 2, 2, 0})
            {
                Branch->EnterDialDigit(Digit);
            }
            Branch->SubmitDial();
        };
        DialSeven();
        Branch->Advance();
        TestTrue(TEXT("Day five presents lighthouse seven's help choice"), Branch->IsSevenHelpChoiceOpen());
        Branch->Advance();
        TestTrue(TEXT("Advance cannot bypass the decision"), Branch->IsSevenHelpChoiceOpen());
        TestTrue(TEXT("Either choice continues the conversation"), Branch->ChooseSevenHelp(Choice));
        TestEqual(TEXT("Only accepting promises support"), Branch->HasPromisedSevenHelp(), Choice == 0);
        while (Branch->IsOpen())
        {
            Branch->Advance();
        }
        Branch->TuneRadio(TEXT("시험 예보"), TEXT("Test forecast"));
        TestEqual(TEXT("Day five radio ends with the interrupted broadcast"), Branch->GetLineCount(), 3);
        while (Branch->IsOpen())
        {
            Branch->Advance();
        }
        Branch->BeginDay(6);
        Branch->AnswerCall();
        TestEqual(TEXT("Seven calls before the officer only when helped and the broadcast was heard"),
            Branch->GetLine().Speaker, FString(Choice == 0 ? TEXT("7호 등대") : TEXT("작전관")));
        while (Branch->IsOpen())
        {
            Branch->Advance();
        }
        if (Choice == 0)
        {
            TestTrue(TEXT("The officer calls after Seven hangs up"), Branch->IsRinging());
            Branch->AnswerCall();
            while (Branch->IsOpen())
            {
                Branch->Advance();
            }
            DialSeven();
            TestTrue(TEXT("Calling Seven after the officer opens the escape discussion"),
                Branch->IsOpen() && Branch->GetLine().Text.Contains(TEXT("라디오")));
        }
        Branch->BeginDay(8);
        Branch->AnswerCall();
        Branch->Advance();
        Branch->Advance();
        TestTrue(TEXT("Answering day eight returns the story to the first briefing"),
            Branch->IsMemoryReset() && Branch->IsOpen() && Branch->GetLine().Speaker == TEXT("작전관"));
        while (Branch->IsOpen())
        {
            Branch->Advance();
        }
        TestTrue(TEXT("The memory loop ends after the first briefing"), Branch->IsEndingFinished());
        Branch->EndDay();
        Branch->DestroyComponent();
    }
    const int32 StartingEnergy = Mode->Salvage;
    int32 CarrierKills = 0;
    int32 NormalKills = 0;
    do
    {
        if (Mode->bBreak)
        {
            Mode->PhaseTime = 0.f;
            Mode->Tick(0.f);
        }
        while (Mode->PendingEnemies > 0)
        {
            const int32 Previous = Mode->PendingEnemies;
            Mode->Tick(FMath::Max(1.f, Rules.SpawnInterval));
            if (!TestTrue(TEXT("Wave spawn progresses"), Mode->PendingEnemies < Previous))
            {
                return false;
            }
        }
        if (!Mode->bBossWave)
        {
            for (ADGSeaMonster* Enemy : Mode->GetLivingEnemies().Array())
            {
                ++NormalKills;
                if (Enemy->GetEnergyReward() > 0)
                {
                    ++CarrierKills;
                    const float ExpectedSize = Rules.Monster.Size * FMath::Max(1.f, Rules.EnergyCarrierSizeMultiplier);
                    TestEqual(TEXT("Energy carriers use the larger size"), Enemy->GetActorScale3D().Z, 2.1 * ExpectedSize);
                }
                Enemy->TakeDamage(TNumericLimits<float>::Max(), FDamageEvent(), nullptr, nullptr);
            }
            Mode->Tick(0.f);
        }
    }
    while (!Mode->bBossWave);
    if (Rules.Monster.Salvage > 0)
    {
        TestEqual(TEXT("Night has the configured number of energy carriers"),
            CarrierKills, FMath::Clamp(Rules.NightlyEnergyCarriers, 0, NormalKills));
    }
    TestEqual(TEXT("Ordinary waves award only the carriers' energy"),
        Mode->Salvage - StartingEnergy, CarrierKills * Rules.Monster.Salvage);
    const TArray<TObjectPtr<ADGSeaMonster>> Enemies = Mode->GetLivingEnemies().Array();
    TestEqual(TEXT("Boss wave contains only one enemy"), Enemies.Num(), 1);
    FVector WaterImpact;
    TestTrue(TEXT("A descending shot intersects the sea surface"),
        ADGImpactEffect::FindWaterImpact(FVector(1000, 0, 100), FVector(1200, 0, -300), WaterImpact));
    TestEqual(TEXT("Water impact lies on the surface"), WaterImpact, FVector(1100, 0, DGDeck::SeaHeight));
    TestFalse(TEXT("A shot above the sea does not splash"),
        ADGImpactEffect::FindWaterImpact(FVector(1000, 0, 100), FVector(1200, 0, 0), WaterImpact));
    const int32 BeforeCombat = Mode->Salvage;
    bool bFoundBoss = false;
    for (ADGSeaMonster* Enemy : Enemies)
    {
        bFoundBoss |= Enemy->IsBoss();
        if (Enemy->IsBoss())
        {
            const float TowerHP = Mode->LighthouseHP;
            const FVector InitialBossLocation = Enemy->GetActorLocation();
            const float SpawnRadius = FMath::Max(Rules.GetEnemyAttackRadius() + 500.f, Rules.EnemySpawnRadius);
            TestTrue(TEXT("Boss uses the normal monster spawn radius"),
                FMath::IsNearlyEqual(InitialBossLocation.Size2D(), SpawnRadius, 1.0));
            TestTrue(TEXT("Boss starts howling immediately on spawn"), Enemy->IsHowling());
            Enemy->Tick(Rules.BossHowlDuration + 0.1f);
            TestFalse(TEXT("Howling ends after calling reinforcements"), Enemy->IsHowling());
            TestEqual(TEXT("Howling adds ordinary monsters to the boss wave"), Mode->GetLivingEnemies().Num(),
                1 + FMath::Min(Rules.BossHowlSummons, Rules.BossSummonLimit));
            for (ADGSeaMonster* Minion : Mode->GetLivingEnemies().Array())
            {
                if (!Minion->IsBoss())
                {
                    TestEqual(TEXT("Howl summons cannot drop energy"), Minion->GetEnergyReward(), 0);
                    TestEqual(TEXT("Howl summons have reduced health"), Minion->GetMaxHealth(),
                        FMath::Max(1.f, Rules.Monster.Health * Rules.BossSummonHealthMultiplier));
                    const int32 XP = Player->Progression->XP;
                    const int32 Level = Player->Progression->Level;
                    Minion->TakeDamage(Minion->GetMaxHealth(), FDamageEvent(), Player->GetController(), Player);
                    TestEqual(TEXT("Howl summon kills award no XP"), Player->Progression->XP, XP);
                    TestEqual(TEXT("Howl summon kills cannot cause a level up"), Player->Progression->Level, Level);
                    break;
                }
            }
            Enemy->Tick(0.5f);
            TestTrue(TEXT("Boss holds its offshore position instead of approaching"),
                FVector::Dist2D(Enemy->GetActorLocation(), InitialBossLocation) < 1.f);
            Enemy->Tick(Rules.BossDiveInterval);
            TestTrue(TEXT("Boss periodically dives"), Enemy->IsDiving());
            Enemy->Tick(Rules.BossDiveDuration * 0.5f);
            TestTrue(TEXT("Boss goes below the sea surface"), Enemy->GetActorLocation().Z < DGDeck::SeaHeight);
            TestEqual(TEXT("A submerged boss cannot be hit"),
                Enemy->TakeDamage(10.f, FDamageEvent(), Player->GetController(), Player), 0.f);
            Enemy->Tick(Rules.BossDiveDuration);
            TestFalse(TEXT("Boss resurfaces"), Enemy->IsDiving());
            TestTrue(TEXT("Boss resurfaces at another bearing"), FVector::Dist2D(Enemy->GetActorLocation(), InitialBossLocation) > 500.f);
            TestTrue(TEXT("Boss resurfaces at the same range"), FMath::IsNearlyEqual(
                Enemy->GetActorLocation().Size2D(), InitialBossLocation.Size2D(), 1.0));
            const float MaxHealth = Enemy->GetMaxHealth();
            const float Threshold = MaxHealth * Rules.BossChargeThreshold;
            Enemy->TakeDamage((MaxHealth - Threshold) * 0.5f, FDamageEvent(), Player->GetController(), Player);
            TestFalse(TEXT("Boss does not charge above the threshold"), Enemy->IsCharging());
            Enemy->TakeDamage(MaxHealth, FDamageEvent(), Player->GetController(), Player);
            TestEqual(TEXT("A lethal hit stops at the charge threshold"), Enemy->GetHealth(), Threshold);
            TestEqual(TEXT("Charge exposes three cores"), Enemy->GetActiveCoreCount(), 3);
            TestEqual(TEXT("Body damage is blocked while charging"),
                Enemy->TakeDamage(10.f, FDamageEvent(), Player->GetController(), Player), 0.f);
            TInlineComponentArray<UStaticMeshComponent*> Parts(Enemy);
            for (UStaticMeshComponent* Part : Parts)
            {
                if (Enemy->IsWeakPoint(Part))
                {
                    FPointDamageEvent Hit;
                    Hit.HitInfo.Component = Part;
                    Enemy->TakeDamage(Rules.BossCoreHealth, Hit, Player->GetController(), Player);
                }
            }
            TestFalse(TEXT("Destroying every core interrupts charging"), Enemy->IsCharging());
            TestFalse(TEXT("Interrupt prevents laser firing"), Enemy->IsFiringBeam());
            TestEqual(TEXT("Interrupt prevents lighthouse damage"), Mode->LighthouseHP, TowerHP);
            TestEqual(TEXT("Interrupt deals a fraction of max boss health"), Enemy->GetHealth(),
                Threshold - MaxHealth * Rules.BossInterruptDamageFraction);
            TestEqual(TEXT("Interrupt applies groggy duration"), Enemy->GetGroggyRemaining(), Rules.BossGroggyTime);
            Enemy->Tick(Rules.BossGroggyTime * 0.5f);
            TestTrue(TEXT("Boss remains staggered during the window"), Enemy->GetGroggyRemaining() > 0.f);
            Enemy->Tick(Rules.BossGroggyTime);
            TestEqual(TEXT("Groggy expires"), Enemy->GetGroggyRemaining(), 0.f);
            TestFalse(TEXT("Boss does not charge again below the threshold"), Enemy->IsCharging());

            ADGSeaMonster* TimeoutBoss = Enemy->GetWorld()->SpawnActor<ADGSeaMonster>(
                FVector(2600.f, 0.f, 0.f), FRotator::ZeroRotator);
            if (TestNotNull(TEXT("Boss for timeout path"), TimeoutBoss))
            {
                TimeoutBoss->Initialize(Rules.Boss, true, FVector::ZeroVector);
                TimeoutBoss->TakeDamage(MaxHealth, FDamageEvent(), Player->GetController(), Player);
                TimeoutBoss->Tick(Rules.BossChargeTime + 0.1f);
                TestTrue(TEXT("Charge timeout starts the laser"), TimeoutBoss->IsFiringBeam());
                TestEqual(TEXT("Starting the laser does not apply damage at once"), Mode->LighthouseHP, TowerHP);
                TimeoutBoss->Tick(Rules.BossBeamDuration / 3.f);
                TestEqual(TEXT("First third of the beam applies one third of the damage"), Mode->LighthouseHP,
                    TowerHP - Rules.BossBeamDamage / 3.f);
                TestFalse(TEXT("Boss does not howl during the laser"), TimeoutBoss->IsHowling());
                TimeoutBoss->Tick(Rules.BossBeamDuration);
                TestFalse(TEXT("Laser ends after its duration"), TimeoutBoss->IsFiringBeam());
                TestEqual(TEXT("Laser deals its configured total damage"), Mode->LighthouseHP, TowerHP - Rules.BossBeamDamage);
                TimeoutBoss->Destroy();
            }
        }
        Enemy->TakeDamage(TNumericLimits<float>::Max(), FDamageEvent(), Player->GetController(), Player);
        if (Enemy->IsBoss())
        {
            TestTrue(TEXT("Zero health starts the retreat"), Enemy->IsRetreating());
            const float StartDistance = Enemy->GetActorLocation().Size2D();
            Enemy->Tick(Rules.BossRetreatTime * 0.5f);
            Mode->Tick(0.f);
            TestFalse(TEXT("Night continues while the boss retreats"), Mode->IsDay());
            TestTrue(TEXT("The boss swims away from the lighthouse"), Enemy->GetActorLocation().Size2D() > StartDistance);
            Enemy->Tick(Rules.BossRetreatTime);
        }
    }
    TestTrue(TEXT("Boss was present in the wave"), bFoundBoss);
    TestTrue(TEXT("Kills awarded salvage"), Mode->Salvage > BeforeCombat);
    while (!Player->Progression->GetOffers().IsEmpty())
    {
        Player->Progression->Choose(0);
    }
    Mode->Tick(0.f);
    if (!TestTrue(TEXT("Finishing the boss wave starts day"), Mode->IsDay()))
    {
        return false;
    }
    TestTrue(TEXT("Day uses the lighthouse interior"), Player->GetActorLocation().Z < DGDeck::SeaHeight);

    const auto MoveTo = [Player](const FVector& Station)
    {
        const float Inward = Station.X > 0.0 ? -140.f : 140.f;
        Player->SetActorLocation(Station + FVector(Inward, 0, DGInterior::Floor + 100.f));
    };
    Mode->LighthouseHP = Rules.LighthouseHP - 20.f;
    const int32 BeforeRepair = Mode->Salvage;
    MoveTo(DGInterior::RepairConsole);
    Mode->Interact(*Player);
    TestEqual(TEXT("Repair restores lighthouse HP"), Mode->LighthouseHP,
        FMath::Min(Rules.LighthouseHP, Rules.LighthouseHP - 20.f + Rules.RepairHealth));
    TestEqual(TEXT("Repair costs salvage"), Mode->Salvage, BeforeRepair - Rules.RepairCost);

    MoveTo(DGInterior::Workbench);
    Mode->Interact(*Player);
    TestTrue(TEXT("First workshop visit opens the upgrade nodes"), Mode->IsWorkshopOpen());
    APlayerController* WorkshopController = Player->GetController<APlayerController>();
    TestTrue(TEXT("The workshop enables the cursor"), WorkshopController->bShowMouseCursor);
    TestTrue(TEXT("The workshop holds the camera still"), WorkshopController->IsLookInputIgnored());
    TestTrue(TEXT("The base weapon starts with no purchased nodes"), Player->Weapon->GetRank() == 1);
    const int32 BeforeUpgrade = Mode->Salvage;
    const int32 UpgradeCost = Player->Weapon->GetNodeCost(EDGWeaponNode::Pellets);
    Mode->SelectWorkshopItem(*Player, 0);
    TestTrue(TEXT("The node upgrades the starting weapon"), Player->Weapon->GetFamily() == EDGWeaponFamily::Starter);
    TestEqual(TEXT("First workshop purchase advances the projectile node"), Player->Weapon->GetNodeRank(EDGWeaponNode::Pellets), 1);
    TestEqual(TEXT("Only the node price is charged"), Mode->Salvage, BeforeUpgrade - UpgradeCost);
    Mode->BrowseWorkshop(*Player, 1);
    TestEqual(TEXT("The base weapon can browse further nodes"), Mode->GetWorkshopPage(), 1);
    TestTrue(TEXT("Former family unlocks can be bought for the base weapon"),
        Player->Weapon->CanUpgradeNode(EDGWeaponNode::Precision) && Player->Weapon->CanUpgradeNode(EDGWeaponNode::Burst));
    Mode->Interact(*Player);
    TestFalse(TEXT("Closing the workshop hides the cursor"), WorkshopController->bShowMouseCursor);
    TestFalse(TEXT("Closing the workshop restores look input"), WorkshopController->IsLookInputIgnored());
    Player->SetActorLocation(DGInterior::BrightnessLever + FVector(-80.f, 0.f, DGInterior::Floor + 100.f));
    TestTrue(TEXT("Brightness lever is accessible"), Mode->GetDayStation(*Player) == EDGDayStation::Brightness);
    TestEqual(TEXT("Beacon starts at minimum"), Mode->GetBrightnessLevel(), 0);
    const float InitialThreat = Mode->GetThreatMultiplier();
    Mode->Interact(*Player);
    TestTrue(TEXT("Raising the beacon increases enemy pressure"), Mode->GetThreatMultiplier() > InitialThreat);
    Mode->Interact(*Player);
    Mode->Interact(*Player);
    TestEqual(TEXT("Lever can return to the minimum"), Mode->GetBrightnessLevel(), 0);

    if (Rules.bEnableWeatherTestConsole)
    {
        Player->SetActorLocation(DGInterior::WeatherConsole + FVector(0.f, 55.f, DGInterior::Floor + 100.f));
        TestTrue(TEXT("Weather test console is interactive"), Mode->GetDayStation(*Player) == EDGDayStation::WeatherTest);
        for (int32 Preset = 1; Preset <= FDGNightWeather::PresetCount; ++Preset)
        {
            Mode->Interact(*Player);
            TestTrue(TEXT("Console overrides the selected night's weather"),
                Mode->IsWeatherOverrideActive() && &Mode->GetWeatherForDay(Mode->GetDayNumber()) == &FDGNightWeather::ForDay(Preset));
        }
        Mode->Interact(*Player);
        TestFalse(TEXT("The console cycles back to automatic"), Mode->IsWeatherOverrideActive());
        for (int32 Preset = 0; Preset < FDGNightWeather::PresetCount; ++Preset)
        {
            Mode->Interact(*Player);
        }
    }
    MoveTo(DGInterior::Bed);
    const int32 LastNight = Mode->NightNumber;
    Mode->Interact(*Player);
    TestTrue(TEXT("Bed starts the sleep transition"), Mode->IsResting());
    const TWeakObjectPtr<ADGDefenseMode> ActiveMode(Mode);
    const TWeakObjectPtr<ADGDefender> ActivePlayer(Player);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, ActiveMode, ActivePlayer, LastNight]()
    {
        if (TestNotNull(TEXT("Active mode"), ActiveMode.Get()) && TestNotNull(TEXT("Active player"), ActivePlayer.Get()))
        {
            TestFalse(TEXT("Sleeping resumes combat at night"), ActiveMode->IsDay());
            TestEqual(TEXT("Night number advances"), ActiveMode->NightNumber, LastNight + 1);
            TestTrue(TEXT("Night returns the player to the exterior deck"), ActivePlayer->GetActorLocation().Z > DGDeck::Height);
            if (GetDefault<UDGSettings>()->bEnableWeatherTestConsole)
            {
                bool bVisibleRain = false;
                for (TActorIterator<AActor> Actor(ActiveMode->GetWorld()); Actor; ++Actor)
                {
                    const ULineBatchComponent* Drops = Actor->FindComponentByClass<ULineBatchComponent>();
                    if (Drops && Drops->GetFName() == TEXT("RainStreaks"))
                    {
                        bVisibleRain = !Actor->IsHidden() && Drops->IsRegistered() && Drops->IsVisible()
                            && !Drops->BatchedLines.IsEmpty() && Drops->BatchedLines.Num() <= 370;
                        break;
                    }
                }
                TestTrue(TEXT("Storm has registered world-space rain on a visible actor"), bVisibleRain);
            }
        }
    }, 1.3f));
    return true;
}

#endif
