#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGCombat.h"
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
    UWorld* World = Defender->GetWorld();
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
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, FirstPick, FirstRank, Picked, Before, OtherFace, OtherBefore]()
    {
        if (ADGDefender* Current = Player.Get())
        {
            TestEqual(TEXT("First choice changes the selected rank"), Current->Progression->Rank(FirstPick), FirstRank + 1);
            const FDGDiceFace Improved = Current->Progression->ResolveRound(Picked.TargetFace);
            const FDGDiceFace Other = Current->Progression->ResolveRound(OtherFace);
            TestEqual(TEXT("Matching round gains the accessory's splash radius"), Improved.SplashRadius,
                Before.SplashRadius + Picked.SplashRadiusPerRank);
            const TArray<FDGDiceFace>& BaseFaces = GetDefault<UDGSettings>()->FireFaces;
            if (BaseFaces.IsValidIndex(Picked.TargetFace - 1))
            {
                TestTrue(TEXT("Matching round gains the accessory's damage bonus"), FMath::IsNearlyEqual(Improved.DamageMultiplier,
                    Before.DamageMultiplier + BaseFaces[Picked.TargetFace - 1].DamageMultiplier * Picked.DamagePerRank));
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
            Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::One, IE_Released,
                FPlatformTime::Cycles64()));
            Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::Two, IE_Released,
                FPlatformTime::Cycles64()));
        }
    }));
    return true;
}

#endif
