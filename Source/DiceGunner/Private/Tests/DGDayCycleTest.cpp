#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGCombat.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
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
    Mode->Wave = FMath::Max(1, Rules.BossEvery) - 1;
    Mode->bBreak = true;
    Mode->PhaseTime = 0.f;
    Mode->Tick(0.f);
    while (Mode->PendingEnemies > 0)
    {
        const int32 Previous = Mode->PendingEnemies;
        Mode->Tick(FMath::Max(1.f, Rules.SpawnInterval));
        if (!TestTrue(TEXT("Wave spawn progresses"), Mode->PendingEnemies < Previous))
        {
            return false;
        }
    }
    const TArray<TObjectPtr<ADGSeaMonster>> Enemies = Mode->GetLivingEnemies().Array();
    const int32 BeforeCombat = Mode->Salvage;
    bool bFoundBoss = false;
    for (ADGSeaMonster* Enemy : Enemies)
    {
        bFoundBoss |= Enemy->IsBoss();
        Enemy->TakeDamage(TNumericLimits<float>::Max(), FDamageEvent(), Player->GetController(), Player);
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
        Player->SetActorLocation(Station + FVector(0, -140, DGInterior::Floor + 100.f));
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
    TestTrue(TEXT("First workshop visit offers weapon families"), Mode->IsChoosingFamily());
    Mode->ChooseFamily(*Player, 0);
    TestTrue(TEXT("First weapon choice unlocks sniper"), Player->Weapon->GetFamily() == EDGWeaponFamily::Sniper);
    TestEqual(TEXT("Unlock starts at rank one"), Player->Weapon->GetRank(), 1);
    Mode->Interact(*Player);
    Mode->ChooseFamily(*Player, 0);
    TestTrue(TEXT("Upgrade keeps the weapon family"), Player->Weapon->GetFamily() == EDGWeaponFamily::Sniper);
    TestEqual(TEXT("Later workshop visit upgrades the same weapon"), Player->Weapon->GetRank(), 2);
    TestEqual(TEXT("Workshop choice advances the selected branch"), Player->Weapon->GetBranchRank(0), 1);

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
        }
    }, 1.3f));
    return true;
}

#endif
