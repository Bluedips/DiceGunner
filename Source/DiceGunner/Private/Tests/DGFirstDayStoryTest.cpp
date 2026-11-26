#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGStory.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGFirstDayStoryTest, "DiceGunner.AStory.FirstDay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGFirstDayStoryTest::RunTest(const FString& Parameters)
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
    UDGStory& Story = Mode->GetStory();
    TestTrue(TEXT("Starts inside on day one"), Mode->IsDay() && Mode->GetDayNumber() == 1
        && Player->GetActorLocation().Z < DGDeck::SeaHeight);
    TestTrue(TEXT("Communicator rings on the first day"), Story.IsRinging());
    TestEqual(TEXT("Lighthouse generated daytime energy"), Mode->Salvage, GetDefault<UDGStorySettings>()->DailyEnergy);
    const FVector SleepPosition = DGInterior::Bed + FVector(135.f, 0.f, DGInterior::Floor + 100.f);
    Player->SetActorLocation(SleepPosition);
    Mode->Interact(*Player);
    TestFalse(TEXT("First briefing must be completed before resting"), Mode->IsResting());
    Player->SetActorLocation(DGInterior::Radio + FVector(100.f, 0.f, DGInterior::Floor + 100.f));
    Mode->Interact(*Player);
    TestTrue(TEXT("Radio plays a separate program while the call remains pending"),
        Story.IsRadioOpen() && Story.IsRinging() && Story.GetLineCount() == 3);
    while (Story.IsOpen())
    {
        Mode->Interact(*Player);
    }
    Player->SetActorLocation(DGInterior::Spawn);
    Mode->Interact(*Player);
    TestTrue(TEXT("Communicator opens the briefing and stops ringing"),
        Story.IsOpen() && !Story.IsRadioOpen() && !Story.IsRinging() && Story.GetLineCount() == 11);
    if (FParse::Param(FCommandLine::Get(), TEXT("DGStoryCapture")))
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
        {
            FScreenshotRequest::RequestScreenshot(true);
        }, 0.25f));
    }

    const TWeakObjectPtr<ADGDefenseMode> ActiveMode(Mode);
    const TWeakObjectPtr<ADGDefender> ActivePlayer(Player);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, ActiveMode, ActivePlayer, SleepPosition]()
    {
        if (ActiveMode.IsValid() && ActivePlayer.IsValid())
        {
            UDGStory& CurrentStory = ActiveMode->GetStory();
            while (CurrentStory.IsOpen())
            {
                ActiveMode->Interact(*ActivePlayer);
            }
            TestFalse(TEXT("Completing the call clears the first briefing requirement"), CurrentStory.IsFirstBriefingRequired());
            ActivePlayer->SetActorLocation(SleepPosition);
            ActiveMode->Interact(*ActivePlayer);
            TestTrue(TEXT("Bed can now start the first night"), ActiveMode->IsResting());
        }
    }, 0.4f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, ActiveMode, ActivePlayer]()
    {
        if (ActiveMode.IsValid() && ActivePlayer.IsValid())
        {
            TestTrue(TEXT("First night starts at the outdoor railing"),
                !ActiveMode->IsDay() && ActiveMode->NightNumber == 1 && ActivePlayer->GetActorLocation().Z > DGDeck::Height);
        }
    }, 1.25f));
    return true;
}

#endif
