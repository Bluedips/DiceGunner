#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DGStory.h"
#include "Camera/CameraActor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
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
    if (!FParse::Param(FCommandLine::Get(), TEXT("DGSkipMainMenu")) && Player->GetWorld()->GetGameViewport())
    {
        TestTrue(TEXT("The game opens at the title menu"), Mode->IsMainMenuOpen());
    }
    if (Mode->IsMainMenuOpen())
    {
        APlayerController* Controller = Player->GetController<APlayerController>();
        TestTrue(TEXT("The menu displays the aerial camera"), Controller->GetViewTarget() == Mode->MainMenuCamera.Get());
        TestTrue(TEXT("The attack area marker is hidden in the menu"), Mode->AttackWaterMarker && Mode->AttackWaterMarker->IsHidden());
        TestFalse(TEXT("The first call waits until Story Mode begins"), Story.IsRinging());
        Mode->ShowMenuPage(ADGDefenseMode::EMenuPage::Settings);
        TestTrue(TEXT("Settings opens while the preview stays active"), Mode->MainMenuWidget.IsValid() && Mode->IsMainMenuOpen());
        Mode->StartStoryFromMenu();
        TestFalse(TEXT("Story Mode closes the title menu"), Mode->IsMainMenuOpen());
        TestTrue(TEXT("Story Mode restores the player camera"), Controller->GetViewTarget() == Player);
        TestTrue(TEXT("Story Mode restores the attack area marker"), Mode->AttackWaterMarker && !Mode->AttackWaterMarker->IsHidden());
    }
    TestTrue(TEXT("Starts inside on day one"), Mode->IsDay() && Mode->GetDayNumber() == 1
        && Player->GetActorLocation().Z < DGDeck::SeaHeight);
    TestTrue(TEXT("Communicator rings on the first day"), Story.IsRinging());
    if (Player->GetWorld()->GetGameViewport())
    {
        Mode->TogglePauseMenu();
        TestTrue(TEXT("Pause menu freezes the world"), Mode->bPauseMenuOpen && UGameplayStatics::IsGamePaused(Mode));
        Mode->ShowMenuPage(ADGDefenseMode::EMenuPage::Settings);
        TestTrue(TEXT("Settings keeps the world paused"), Mode->MainMenuWidget.IsValid() && UGameplayStatics::IsGamePaused(Mode));
        Mode->TogglePauseMenu();
        TestFalse(TEXT("Resuming clears the menu pause"), Mode->bPauseMenuOpen || UGameplayStatics::IsGamePaused(Mode));

        UGameplayStatics::SetGamePaused(Mode, true);
        Mode->TogglePauseMenu();
        Mode->TogglePauseMenu();
        TestTrue(TEXT("Resuming preserves an existing pause"), UGameplayStatics::IsGamePaused(Mode));
        UGameplayStatics::SetGamePaused(Mode, false);
    }
    TestEqual(TEXT("Lighthouse starts without energy before any kills"), Mode->Salvage, 0);
    const FVector SleepPosition = DGInterior::Bed + FVector(135.f, 0.f, DGInterior::Floor + 100.f);
    Player->SetActorLocation(SleepPosition);
    Mode->Interact(*Player);
    TestFalse(TEXT("First briefing must be completed before resting"), Mode->IsResting());
    Player->SetActorLocation(DGInterior::Radio + FVector(100.f, 0.f, DGInterior::Floor + 100.f));
    Mode->Interact(*Player);
    TestTrue(TEXT("Radio plays a separate program while the call remains pending"),
        Story.IsRadioOpen() && Story.IsRinging() && Story.GetLineCount() == 4);
    while (Story.IsOpen())
    {
        TestTrue(TEXT("Radio and forecast lines have English speaker names and dialogue"),
            !Story.GetLine().EnglishSpeaker.IsEmpty() && !Story.GetLine().EnglishText.IsEmpty());
        Mode->Interact(*Player);
    }
    Player->SetActorLocation(DGInterior::Spawn);
    Mode->Interact(*Player);
    TestTrue(TEXT("Communicator opens the briefing and stops ringing"),
        Story.IsOpen() && !Story.IsRadioOpen() && !Story.IsRinging() && Story.GetLineCount() == 11);
    if (Story.IsOpen())
    {
        TestEqual(TEXT("The briefing identifies the officer in English"),
            Story.GetLine().EnglishSpeaker, FString(TEXT("Operations Officer")));
    }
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
            TestFalse(TEXT("Neighbor call starts after a delay"), CurrentStory.IsRinging());
            TestFalse(TEXT("Outbound calls wait for the introduction"), CurrentStory.CanContactNeighbor());
        }
    }, 0.4f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, ActiveMode, ActivePlayer, SleepPosition]()
    {
        if (ActiveMode.IsValid() && ActivePlayer.IsValid())
        {
            UDGStory& CurrentStory = ActiveMode->GetStory();
            ActivePlayer->SetActorLocation(DGInterior::Spawn);
            TestTrue(TEXT("Lighthouse seven calls after the briefing"), CurrentStory.IsRinging());
            ActiveMode->Interact(*ActivePlayer);
            ActiveMode->Interact(*ActivePlayer);
            if (TestTrue(TEXT("Answering opens the neighboring call"), CurrentStory.IsOpen()))
            {
                TestEqual(TEXT("The incoming caller is lighthouse seven"), CurrentStory.GetLine().Speaker, FString(TEXT("7호 등대")));
            }
            TestFalse(TEXT("The number is unknown before the memo line"), CurrentStory.KnowsSevenNumber());
            while (CurrentStory.IsOpen())
            {
                ActiveMode->Interact(*ActivePlayer);
            }
            TestTrue(TEXT("Hearing Seven's number unlocks the contact memo"), CurrentStory.KnowsSevenNumber());
            ActiveMode->Interact(*ActivePlayer);
            for (const int32 Digit : {7, 2, 2, 0})
            {
                CurrentStory.EnterDialDigit(Digit);
            }
            CurrentStory.SubmitDial();
            if (TestTrue(TEXT("Redialing after Seven called opens a no-answer message"), CurrentStory.IsOpen()))
            {
                TestEqual(TEXT("The second call is unanswered"), CurrentStory.GetLine().Text, FString(TEXT("받지 않는다. 자는 듯하다.")));
                CurrentStory.Advance();
            }
            ActiveMode->Interact(*ActivePlayer);
            TestTrue(TEXT("Idle communicator opens the dial"), CurrentStory.IsDialOpen());
            CurrentStory.SubmitDial();
            TestTrue(TEXT("An incomplete number leaves the dial open"), CurrentStory.IsDialOpen() && !CurrentStory.IsOpen());
            for (const int32 Digit : {0, 9, 0, 9})
            {
                CurrentStory.EnterDialDigit(Digit);
            }
            TestEqual(TEXT("The dial preserves the leading zero"), CurrentStory.GetDialNumber(), FString(TEXT("0909")));
            CurrentStory.SubmitDial();
            ActiveMode->Interact(*ActivePlayer);
            ActiveMode->Interact(*ActivePlayer);
            if (TestTrue(TEXT("The next contact opens"), CurrentStory.IsOpen()))
            {
                TestEqual(TEXT("The outbound contact reaches lighthouse nine"), CurrentStory.GetLine().Speaker, FString(TEXT("9호 등대")));
            }
            while (CurrentStory.IsOpen())
            {
                ActiveMode->Interact(*ActivePlayer);
            }
            ActivePlayer->SetActorLocation(SleepPosition);
            ActiveMode->Interact(*ActivePlayer);
            TestTrue(TEXT("Bed can now start the first night"), ActiveMode->IsResting());
        }
    }, GetDefault<UDGStorySettings>()->NeighborIntroDelay + 0.25f));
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
