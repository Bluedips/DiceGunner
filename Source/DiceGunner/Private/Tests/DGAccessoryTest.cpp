#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGCombat.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGAccessoryTest, "DiceGunner.Progression.LevelUpChoices",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGAccessoryTest::RunTest(const FString& Parameters)
{
    ADGDefender* Defender = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (World && World->IsGameWorld() && World->GetAuthGameMode<ADGDefenseMode>())
        {
            if (APlayerController* Controller = World->GetFirstPlayerController())
            {
                Defender = Cast<ADGDefender>(Controller->GetPawn());
            }
            break;
        }
    }
    if (!TestNotNull(TEXT("Defense pawn"), Defender))
    {
        return false;
    }

    UDGProgression* Progress = Defender->Progression;
    int32 ItemsPerFace[6] = {};
    for (const FDGAccessory& Item : GetDefault<UDGSettings>()->Accessories)
    {
        TestTrue(FString::Printf(TEXT("%s has Korean display text"), *Item.Name),
            !Item.KoreanName.IsEmpty() && !Item.KoreanDescription.IsEmpty());
        if (Item.TargetFace >= 1 && Item.TargetFace <= 6)
        {
            ++ItemsPerFace[Item.TargetFace - 1];
        }
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ItemsPerFace); ++Index)
    {
        TestTrue(FString::Printf(TEXT("Face %d has at least three accessories"), Index + 1), ItemsPerFace[Index] >= 3);
    }
    UWorld* World = Defender->GetWorld();
    if (ADGSeaMonster* Target = World->SpawnActor<ADGSeaMonster>(FVector(9000, 0, 300), FRotator::ZeroRotator))
    {
        FDGEnemyStats Stats;
        Stats.Health = 20.f;
        Target->Initialize(Stats, false, FVector::ZeroVector);
        Target->ApplyRoundStatus(6.f, 0.f);
        TestEqual(TEXT("A single bomb stack cannot execute above its threshold"), Target->TakeDamage(4.f, FDamageEvent(), nullptr, nullptr), 4.f);
        Target->ApplyRoundStatus(6.f, 0.f);
        TestEqual(TEXT("Bomb power stacks across hits"), Target->GetBombPower(), 12.f);
        TestEqual(TEXT("Damage that reaches the stacked threshold executes the target"), Target->TakeDamage(4.f, FDamageEvent(), nullptr, nullptr), 16.f);
    }
    else
    {
        AddError(TEXT("Could not spawn the bomb execution test target"));
    }
    Progress->GainXP(2 * Progress->XPNeeded() + GetDefault<UDGSettings>()->XPPerLevel);
    const TArray<int32>& Offers = Progress->GetOffers();
    TestTrue(TEXT("Level-up pauses the world"), UGameplayStatics::IsGamePaused(World));
    if (!TestEqual(TEXT("Offers per level"), Offers.Num(), 3))
    {
        UGameplayStatics::SetGamePaused(World, false);
        return false;
    }
    TestTrue(TEXT("Offers are distinct"), Offers[0] != Offers[1] && Offers[0] != Offers[2] && Offers[1] != Offers[2]);
    const int32 FirstPick = Offers[0];
    const int32 FirstRank = Progress->Rank(FirstPick);
    const FDGAccessory Picked = GetDefault<UDGSettings>()->Accessories[FirstPick];
    const FDGDiceFace Before = Progress->ResolveRound(Picked.TargetFace);
    const float WeightBefore = Progress->GetFaceWeight(Picked.TargetFace);
    const int32 OtherFace = Picked.TargetFace % 6 + 1;
    const FDGDiceFace OtherBefore = Progress->ResolveRound(OtherFace);
    const TWeakObjectPtr<ADGDefender> Player(Defender);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
    {
        if (ADGDefender* Current = Player.Get())
        {
            Current->GetController<APlayerController>()->InputKey(FInputKeyEventArgs(
                nullptr, INPUTDEVICEID_NONE, EKeys::One, IE_Pressed, FPlatformTime::Cycles64()));
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, FirstPick, FirstRank, Picked, Before, WeightBefore, OtherFace, OtherBefore]()
    {
        if (ADGDefender* Current = Player.Get())
        {
            TestEqual(TEXT("First choice changes the selected rank"), Current->Progression->Rank(FirstPick), FirstRank + 1);
            const FDGDiceFace Improved = Current->Progression->ResolveRound(Picked.TargetFace);
            const FDGDiceFace Other = Current->Progression->ResolveRound(OtherFace);
            TestEqual(TEXT("Matching round gains the accessory's splash radius"), Improved.SplashRadius,
                Before.SplashRadius + Picked.SplashRadiusPerRank);
            TestEqual(TEXT("Matching round gains the accessory's bomb power"), Improved.Bomb, Before.Bomb + Picked.BombPerRank);
            TestEqual(TEXT("Matching round gains its conditional slow damage"), Improved.SlowedDamageBonus,
                Before.SlowedDamageBonus + Picked.SlowedDamagePerRank);
            TestEqual(TEXT("Matching round gains its blast damage bonus"), Improved.SplashDamageBonus,
                Before.SplashDamageBonus + Picked.SplashDamagePerRank);
            TestEqual(TEXT("Matching round gains the accessory's roll weight"),
                Current->Progression->GetFaceWeight(Picked.TargetFace), WeightBefore + Picked.FaceWeightPerRank);
            TestEqual(TEXT("Other round bomb power is unchanged"), Other.Bomb, OtherBefore.Bomb);
            TestTrue(TEXT("The cursor is visible while choices are open"),
                Current->GetController<APlayerController>()->bShowMouseCursor);
            const TArray<FDGDiceFace>& BaseFaces = GetDefault<UDGSettings>()->FireFaces;
            if (BaseFaces.IsValidIndex(Picked.TargetFace - 1))
            {
                TestTrue(TEXT("Matching round gains the accessory's damage bonus"), FMath::IsNearlyEqual(Improved.DamageMultiplier,
                    Before.DamageMultiplier + BaseFaces[Picked.TargetFace - 1].DamageMultiplier * Picked.DamagePerRank, 0.0001f));
            }
            if (Picked.TargetFace != 0)
            {
                TestEqual(TEXT("Other round damage is unchanged"), Other.DamageMultiplier, OtherBefore.DamageMultiplier);
                TestEqual(TEXT("Other round splash radius is unchanged"), Other.SplashRadius, OtherBefore.SplashRadius);
            }
            TestTrue(TEXT("The queued choice keeps the world paused"), UGameplayStatics::IsGamePaused(Current));
            Current->GetController<APlayerController>()->InputKey(FInputKeyEventArgs(
                nullptr, INPUTDEVICEID_NONE, EKeys::Two, IE_Pressed, FPlatformTime::Cycles64()));
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
    {
        if (ADGDefender* Current = Player.Get())
        {
            TestTrue(TEXT("No remaining offers"), Current->Progression->GetOffers().IsEmpty());
            TestFalse(TEXT("The final choice resumes the world"), UGameplayStatics::IsGamePaused(Current));
            APlayerController* Controller = Current->GetController<APlayerController>();
            TestFalse(TEXT("The cursor hides after choosing"), Controller->bShowMouseCursor);
            Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::One, IE_Released,
                FPlatformTime::Cycles64()));
            Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::Two, IE_Released,
                FPlatformTime::Cycles64()));
        }
    }));
    return true;
}

#endif
