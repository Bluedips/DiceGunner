#include "DGDefense.h"
#include "DGWeather.h"

#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr const TCHAR* SettingsSection = TEXT("DiceGunner.PlayerSettings");

    class SDGPauseMenu : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SDGPauseMenu) {}
            SLATE_DEFAULT_SLOT(FArguments, Content)
            SLATE_EVENT(FSimpleDelegate, OnEscape)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            OnEscape = Args._OnEscape;
            ChildSlot[Args._Content.Widget];
        }

        virtual bool SupportsKeyboardFocus() const override { return true; }

        virtual FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override
        {
            if (Event.GetKey() == EKeys::Escape)
            {
                if (!Event.IsRepeat())
                {
                    OnEscape.ExecuteIfBound();
                }
                return FReply::Handled();
            }
            return FReply::Unhandled();
        }

    private:
        FSimpleDelegate OnEscape;
    };

    FSlateFontInfo MenuFont(float Size)
    {
        static const TSharedRef<FCompositeFont> Font = []()
        {
            const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
            Composite->DefaultTypeface.Fonts.Emplace(TEXT("Regular"),
                FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"),
                EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            return Composite;
        }();
        return FSlateFontInfo(Font, Size, TEXT("Regular"));
    }
}

void ADGDefenseMode::LoadMenuSettings()
{
    if (GConfig)
    {
        GConfig->GetBool(SettingsSection, TEXT("English"), bMenuEnglish, GGameUserSettingsIni);
        GConfig->GetBool(SettingsSection, TEXT("InvertMouseY"), bInvertMouseY, GGameUserSettingsIni);
        GConfig->GetFloat(SettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
        GConfig->GetFloat(SettingsSection, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
    }
    MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
    MouseSensitivity = FMath::Clamp(MouseSensitivity, 0.25f, 3.f);
    ApplyMasterVolume();
}

void ADGDefenseMode::SaveMenuSettings() const
{
    if (GConfig)
    {
        GConfig->SetBool(SettingsSection, TEXT("English"), bMenuEnglish, GGameUserSettingsIni);
        GConfig->SetBool(SettingsSection, TEXT("InvertMouseY"), bInvertMouseY, GGameUserSettingsIni);
        GConfig->SetFloat(SettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
        GConfig->SetFloat(SettingsSection, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void ADGDefenseMode::ApplyMasterVolume() const
{
    if (FAudioDeviceHandle Device = GetWorld()->GetAudioDevice(); Device.IsValid())
    {
        Device->SetTransientPrimaryVolume(MasterVolume);
    }
}

bool ADGDefenseMode::OpenMainMenu()
{
    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    if (!Controller || !GetWorld()->GetGameViewport() || FParse::Param(FCommandLine::Get(), TEXT("DGSkipMainMenu")))
    {
        return false;
    }
    // Look along the lighthouse row so it recedes to the left of the foreground tower.
    const FRotator Angle(1.3f, 97.f, 0.f);
    MainMenuCamera = GetWorld()->SpawnActor<ACameraActor>(DGMainMenuView::Eye, Angle);
    if (!MainMenuCamera)
    {
        return false;
    }
    UCameraComponent* Camera = MainMenuCamera->GetCameraComponent();
    Camera->SetFieldOfView(28.f);
    Camera->bConstrainAspectRatio = false;
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MajorAxisFOV);
    Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
    Camera->PostProcessSettings.AutoExposureBias = -1.f;
    bMainMenuOpen = true;
    MenuWeather = FMath::RandRange(1, FDGNightWeather::PresetCount);
    Controller->SetViewTarget(MainMenuCamera);
    UpdateExteriorLighting();
    NightAmbience = GetWeatherForDay(1).PlayAmbience(*this);
    ShowMenuPage(EMenuPage::Main);
    return true;
}

void ADGDefenseMode::TogglePauseMenu()
{
    if (bPauseMenuOpen)
    {
        ClosePauseMenu();
        return;
    }
    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    if (bMainMenuOpen || !Controller || !GetWorld()->GetGameViewport())
    {
        return;
    }
    bPausedByMenu = !UGameplayStatics::IsGamePaused(this);
    if (bPausedByMenu && !UGameplayStatics::SetGamePaused(this, true))
    {
        bPausedByMenu = false;
        return;
    }
    bCursorBeforePause = Controller->bShowMouseCursor;
    bPauseMenuOpen = true;
    ShowMenuPage(EMenuPage::Pause);
}

void ADGDefenseMode::ClosePauseMenu()
{
    SaveMenuSettings();
    CloseMainMenu();
    if (bPausedByMenu)
    {
        UGameplayStatics::SetGamePaused(this, false);
    }
    bPausedByMenu = false;
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        Controller->bShowMouseCursor = bCursorBeforePause;
        if (bCursorBeforePause)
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

void ADGDefenseMode::ShowMenuPage(EMenuPage Page)
{
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    if (!Viewport || !Controller)
    {
        return;
    }
    if (MainMenuWidget)
    {
        Viewport->RemoveViewportWidgetContent(MainMenuWidget.ToSharedRef());
    }
    const auto Text = [this](const TCHAR* Korean, const TCHAR* English)
    {
        return FText::FromString(bMenuEnglish ? English : Korean);
    };
    const FLinearColor Ink(0.019f, 0.037f, 0.061f, 0.93f);
    const FLinearColor Ivory(0.95f, 0.96f, 0.96f);
    const FLinearColor Gold(0.98f, 0.70f, 0.32f);
    const TWeakObjectPtr<ADGDefenseMode> Self(this);
    FText Heading;
    switch (Page)
    {
    case EMenuPage::Main: Heading = FText::FromString(TEXT("DICE GUNNER")); break;
    case EMenuPage::Settings: Heading = Text(TEXT("설정"), TEXT("Settings")); break;
    case EMenuPage::Multiplayer: Heading = Text(TEXT("멀티플레이"), TEXT("Multiplayer")); break;
    case EMenuPage::Pause: Heading = Text(TEXT("일시정지"), TEXT("Paused")); break;
    case EMenuPage::ConfirmTitle: Heading = Text(TEXT("메인 화면으로"), TEXT("Return to Main Menu")); break;
    }
    const TSharedRef<SVerticalBox> Items = SNew(SVerticalBox);
    Items->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 23.f)
    [
        SNew(STextBlock)
        .Text(Heading)
        .Font(MenuFont(Page == EMenuPage::Main ? 39.f : 30.f)).ColorAndOpacity(Gold)
    ];
    const auto AddButton = [&](FText Label, TFunction<void(ADGDefenseMode&)> Action)
    {
        Items->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
        [
            SNew(SButton).ContentPadding(FMargin(13.f, 9.f))
            .OnClicked_Lambda([Self, Action = MoveTemp(Action)]()
            {
                if (ADGDefenseMode* Mode = Self.Get())
                {
                    Action(*Mode);
                }
                return FReply::Handled();
            })
            [
                SNew(STextBlock).Text(Label).Font(MenuFont(17.f))
            ]
        ];
    };
    const auto AddSlider = [&](FText Label, float Initial, TFunction<void(ADGDefenseMode&, float)> Apply)
    {
        Items->AddSlot().AutoHeight().Padding(0.f, 9.f, 0.f, 6.f)
        [
            SNew(STextBlock).Text(Label).Font(MenuFont(15.f)).ColorAndOpacity(Ivory)
        ];
        Items->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 9.f)
        [
            SNew(SSlider).Value(Initial)
            .OnValueChanged_Lambda([Self, Apply = MoveTemp(Apply)](float Value)
            {
                if (ADGDefenseMode* Mode = Self.Get())
                {
                    Apply(*Mode, Value);
                }
            })
        ];
    };

    switch (Page)
    {
    case EMenuPage::Pause:
        AddButton(Text(TEXT("계속하기"), TEXT("Resume")), [](ADGDefenseMode& Mode) { Mode.ClosePauseMenu(); });
        AddButton(Text(TEXT("설정"), TEXT("Settings")), [](ADGDefenseMode& Mode) { Mode.ShowMenuPage(EMenuPage::Settings); });
        AddButton(Text(TEXT("메인 화면으로"), TEXT("Return to Main Menu")),
            [](ADGDefenseMode& Mode) { Mode.ShowMenuPage(EMenuPage::ConfirmTitle); });
        break;
    case EMenuPage::ConfirmTitle:
        Items->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
        [
            SNew(STextBlock).Text(Text(TEXT("현재 스토리 진행 상황이 초기화됩니다."),
                TEXT("Your current story progress will be lost.")))
            .Font(MenuFont(16.f)).ColorAndOpacity(Ivory).AutoWrapText(true)
        ];
        AddButton(Text(TEXT("메인 화면으로"), TEXT("Return to Main Menu")), [](ADGDefenseMode& Mode)
        {
            const FName Level(*UGameplayStatics::GetCurrentLevelName(&Mode));
            Mode.ClosePauseMenu();
            UGameplayStatics::OpenLevel(&Mode, Level);
        });
        break;
    case EMenuPage::Main:
        AddButton(Text(TEXT("스토리 모드"), TEXT("Story Mode")), [](ADGDefenseMode& Mode) { Mode.StartStoryFromMenu(); });
        AddButton(Text(TEXT("멀티플레이"), TEXT("Multiplayer")), [](ADGDefenseMode& Mode) { Mode.ShowMenuPage(EMenuPage::Multiplayer); });
        AddButton(Text(TEXT("설정"), TEXT("Settings")), [](ADGDefenseMode& Mode) { Mode.ShowMenuPage(EMenuPage::Settings); });
        AddButton(Text(TEXT("게임 종료"), TEXT("Quit Game")), [](ADGDefenseMode& Mode)
        {
            Mode.SaveMenuSettings();
            UKismetSystemLibrary::QuitGame(&Mode, Mode.GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
        });
        break;
    case EMenuPage::Multiplayer:
        Items->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
        [
            SNew(STextBlock).Text(Text(TEXT("현재 버전은 스토리 모드만 지원합니다."),
                TEXT("This version supports Story Mode only.")))
            .Font(MenuFont(16.f)).ColorAndOpacity(Ivory).AutoWrapText(true)
        ];
        break;
    case EMenuPage::Settings:
        AddButton(Text(TEXT("표시 언어 · 한국어"), TEXT("Display language · English")), [](ADGDefenseMode& Mode)
        {
            Mode.bMenuEnglish = !Mode.bMenuEnglish;
            Mode.ShowMenuPage(EMenuPage::Settings);
        });
        AddSlider(Text(TEXT("전체 음량"), TEXT("Master volume")), MasterVolume, [](ADGDefenseMode& Mode, float Value)
        {
            Mode.MasterVolume = Value;
            Mode.ApplyMasterVolume();
        });
        AddSlider(Text(TEXT("마우스 감도"), TEXT("Mouse sensitivity")), (MouseSensitivity - 0.25f) / 2.75f,
            [](ADGDefenseMode& Mode, float Value) { Mode.MouseSensitivity = 0.25f + 2.75f * Value; });
        AddButton(bInvertMouseY ? Text(TEXT("마우스 상하 반전 · 켜짐"), TEXT("Invert mouse Y · On"))
            : Text(TEXT("마우스 상하 반전 · 꺼짐"), TEXT("Invert mouse Y · Off")), [](ADGDefenseMode& Mode)
        {
            Mode.bInvertMouseY = !Mode.bInvertMouseY;
            Mode.ShowMenuPage(EMenuPage::Settings);
        });
        if (UGameUserSettings* Video = GEngine->GetGameUserSettings())
        {
            const bool bWindowed = Video->GetFullscreenMode() == EWindowMode::Windowed;
            AddButton(bWindowed ? Text(TEXT("화면 모드 · 창 모드"), TEXT("Display · Windowed"))
                : Text(TEXT("화면 모드 · 전체 화면"), TEXT("Display · Fullscreen")), [](ADGDefenseMode& Mode)
            {
                UGameUserSettings* Settings = GEngine->GetGameUserSettings();
                Settings->SetFullscreenMode(Settings->GetFullscreenMode() == EWindowMode::Windowed
                    ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
                Settings->ApplySettings(false);
                Mode.ShowMenuPage(EMenuPage::Settings);
            });
        }
        break;
    }
    if (Page != EMenuPage::Main && Page != EMenuPage::Pause)
    {
        AddButton(Text(TEXT("뒤로"), TEXT("Back")), [](ADGDefenseMode& Mode)
        {
            Mode.SaveMenuSettings();
            Mode.ShowMenuPage(Mode.bPauseMenuOpen ? EMenuPage::Pause : EMenuPage::Main);
        });
    }

    const TSharedRef<SOverlay> Overlay = SNew(SOverlay);
    if (bPauseMenuOpen)
    {
        Overlay->AddSlot()
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.01f, 0.02f, 0.035f, 0.58f))
        ];
    }
    Overlay->AddSlot().HAlign(bPauseMenuOpen ? HAlign_Center : HAlign_Left).VAlign(VAlign_Center).Padding(56.f, 20.f)
        [
            SNew(SBox).WidthOverride(390.f).MaxDesiredHeight(550.f)
            [
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(Ink).Padding(24.f)
                [
                    SNew(SScrollBox)
                    + SScrollBox::Slot()[Items]
                ]
            ]
        ];
    if (bPauseMenuOpen)
    {
        MainMenuWidget = SNew(SDGPauseMenu)
            .OnEscape(FSimpleDelegate::CreateUObject(this, &ADGDefenseMode::ClosePauseMenu))
            [Overlay];
    }
    else
    {
        MainMenuWidget = Overlay;
    }
    Viewport->AddViewportWidgetContent(MainMenuWidget.ToSharedRef(), 100);
    FInputModeUIOnly InputMode;
    if (bPauseMenuOpen)
    {
        InputMode.SetWidgetToFocus(MainMenuWidget);
    }
    Controller->bShowMouseCursor = true;
    Controller->SetInputMode(InputMode);
}

void ADGDefenseMode::StartStoryFromMenu()
{
    SaveMenuSettings();
    CloseMainMenu();
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (APawn* Player = Controller->GetPawn())
        {
            Controller->SetViewTarget(Player);
        }
        Controller->bShowMouseCursor = false;
        Controller->SetInputMode(FInputModeGameOnly());
    }
    if (MainMenuCamera)
    {
        MainMenuCamera->Destroy();
        MainMenuCamera = nullptr;
    }
    StartDay();
}

void ADGDefenseMode::CloseMainMenu()
{
    if (MainMenuWidget)
    {
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            Viewport->RemoveViewportWidgetContent(MainMenuWidget.ToSharedRef());
        }
        MainMenuWidget.Reset();
    }
    bMainMenuOpen = false;
    bPauseMenuOpen = false;
}

void ADGDefenseMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CloseMainMenu();
    Super::EndPlay(EndPlayReason);
}
