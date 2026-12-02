#include "DGDefense.h"

#include "CanvasItem.h"
#include "DGCombat.h"
#include "DGStory.h"
#include "DGWeather.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineFontServices.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float DieSize = 48.f;
    constexpr float DieSpacing = 56.f;

    FSlateFontInfo KoreanHudFont(float Size)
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

#define DG_HUD_FORMAT(English, Korean, ...) (bKoreanUI \
    ? FString::Printf(TEXT(Korean), __VA_ARGS__) : FString::Printf(TEXT(English), __VA_ARGS__))

const FString& ADGDefenseHUD::UiData(const FString& English, const FString& Korean) const
{
    return bKoreanUI && !Korean.IsEmpty() ? Korean : English;
}

void ADGDefenseHUD::DrawHudText(const FString& Text, FLinearColor Color, float X, float Y, UFont* Font,
    float Scale, float MaxWidth)
{
    if (!bKoreanUI || Font)
    {
        DrawText(Text, Color, X, Y, Font, Scale);
        return;
    }
    if (Text.IsEmpty() || !FEngineFontServices::IsInitialized())
    {
        return;
    }
    const TSharedPtr<FSlateFontCache> FontCache = FEngineFontServices::Get().GetFontCache();
    if (!FontCache)
    {
        return;
    }
    const FShapedGlyphSequenceRef Glyphs = FontCache->ShapeUnidirectionalText(Text, KoreanHudFont(13.f), 1.f,
        TextBiDi::ETextDirection::LeftToRight, ETextShapingMethod::FullShaping);
    if (MaxWidth > 0.f)
    {
        Scale = FMath::Min(Scale, MaxWidth / FMath::Max(1, Glyphs->GetMeasuredWidth()));
    }
    FCanvasShapedTextItem Item(FVector2D(X, Y), Glyphs, Color);
    Item.Scale = FVector2D(Scale, Scale);
    Canvas->DrawItem(Item);
}

void ADGDefenseHUD::DrawHUD()
{
    Super::DrawHUD();
    WorkshopRows.Reset();
    WorkshopPrevious = WorkshopNext = WorkshopClose = FBox2D(ForceInit);
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    const ADGDefender* Player = Cast<ADGDefender>(GetOwningPawn());
    if (!Mode || !Mode->IsDay() || !Mode->GetStory().IsOpen())
    {
        ClearStory();
    }
    if (!Mode || Mode->IsMainMenuOpen() || !Player || !Canvas)
    {
        return;
    }
    if (bKoreanUI != Mode->IsKoreanUI())
    {
        bKoreanUI = Mode->IsKoreanUI();
        ClearStory();
    }

    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const UDGProgression& Progress = *Player->Progression;
    const UDGWeapon& Weapon = *Player->Weapon;
    const FDGWeaponFamily& Family = Rules.GetWeaponFamily(Weapon.GetFamily());
    const bool bMultiProjectile = Family.MaxPellets > 1 || Weapon.GetNodeRank(EDGWeaponNode::Pellets) > 0;
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FLinearColor Gold(1.f, 0.72f, 0.28f);
    const FLinearColor Panel(0.012f, 0.025f, 0.038f, 0.88f);
    const float X = Canvas->ClipX * 0.5f;
    const float Y = Canvas->ClipY * 0.5f;

    DrawRect(Panel, 18, 18, 374, 146);
    DrawHudText(DG_HUD_FORMAT("LIGHTHOUSE %02d   %.0f / %.0f", "%02d호 등대   %.0f / %.0f", DGDeck::LighthouseNumber,
        Mode->LighthouseHP, Rules.LighthouseHP), Ivory, 32, 28, nullptr, 1.12f);
    DrawRect(FLinearColor(0.16f, 0.21f, 0.25f), 32, 55, 346, 5);
    DrawRect(Gold, 32, 55, 346 * FMath::Clamp(Mode->LighthouseHP / FMath::Max(1.f, Rules.LighthouseHP), 0.f, 1.f), 5);
    const int32 NextWave = Mode->Wave + 1;
    const FString Phase = Mode->bBreak
        ? DG_HUD_FORMAT("%s %d in %ds", "%s %d까지 %d초", NextWave % FMath::Max(1, Rules.BossEvery) == 0
            ? Ui(TEXT("BOSS WAVE"), TEXT("보스 웨이브")) : Ui(TEXT("Wave"), TEXT("웨이브")), NextWave, FMath::CeilToInt(Mode->PhaseTime))
        : DG_HUD_FORMAT("%s %d    /    %d threats", "%s %d    /    적 %d마리", Mode->bBossWave ? Ui(TEXT("BOSS WAVE"), TEXT("보스 웨이브")) : Ui(TEXT("Wave"), TEXT("웨이브")),
            Mode->Wave, Mode->PendingEnemies + Mode->LivingEnemies());
    DrawHudText(Mode->IsDay() ? DG_HUD_FORMAT("DAY %d", "%d일차 낮", Mode->GetStory().IsMemoryReset() ? 1 : Mode->GetDayNumber())
        : DG_HUD_FORMAT("NIGHT %d   |   %s", "%d일차 밤   |   %s", Mode->NightNumber, *Phase), Gold, 32, 70, nullptr, 1.1f);
    DrawHudText(DG_HUD_FORMAT("Level %d    XP %d / %d", "레벨 %d    경험치 %d / %d", Progress.Level, Progress.XP, Progress.XPNeeded()),
        Ivory, 32, 100);
    DrawHudText(DG_HUD_FORMAT("ENERGY   %d", "에너지   %d", Mode->Salvage), Gold, 32, 126);
    if (!Mode->IsDay() && Mode->NightNumber == 5 && Mode->bBossWave && Mode->GetStory().IsSevenLost())
    {
        DrawHudText(Ui(TEXT("LIGHTHOUSE 07 HAS FALLEN"), TEXT("7호 등대 붕괴")), FLinearColor(1.f, 0.32f, 0.23f), 32, 170, nullptr, 1.1f);
    }
    if (Mode->IsDay())
    {
        DrawDayHUD(*Mode, *Player);
        if (!Progress.GetOffers().IsEmpty())
        {
            DrawAccessoryChoices(Progress);
        }
        return;
    }

    const bool bReloading = Weapon.IsReloading();
    const TArray<int32>& Rounds = Weapon.GetLoadedRounds();
    const float AmmoY = Canvas->ClipY - 82.f;
    DrawRect(Panel, 18, AmmoY, 182, 64);
    DrawHudText(DG_HUD_FORMAT("AMMO   %d / %d", "탄약   %d / %d", Rounds.Num(), Weapon.GetMagazineCapacity()),
        Ivory, 32, AmmoY + 9, nullptr, 1.3f);
    DrawHudText(bReloading ? Ui(TEXT("RELOADING"), TEXT("재장전 중")) : Ui(TEXT("R  Reload"), TEXT("R  재장전")), Gold, 32, AmmoY + 38);

    const float DiceWidth = FMath::Min(366.f, FMath::Max(90.f, Canvas->ClipX - 236.f));
    const float DiceX = Canvas->ClipX - 18.f - DiceWidth;
    const int32 DicePerRow = FMath::Max(1, FMath::FloorToInt((DiceWidth - 24.f) / DieSpacing));
    const int32 ShownRounds = FMath::Min(Rounds.Num(), DicePerRow * 2);
    const int32 DiceRows = bReloading ? 0 : FMath::DivideAndRoundUp(ShownRounds, DicePerRow);
    const float DiceHeight = (DiceRows > 0 ? 66.f : 48.f) + DiceRows * DieSpacing;
    const float DiceY = Canvas->ClipY - 18.f - DiceHeight;
    DrawRect(Panel, DiceX, DiceY, DiceWidth, DiceHeight);
    if (DiceRows > 0)
    {
        const FDGDiceFace NextRound = Progress.ResolveRound(Rounds[0]);
        const FString& RoundLabel = UiData(NextRound.Label, NextRound.KoreanLabel);
        const TCHAR* DamageLabel = bMultiProjectile ? Ui(TEXT("total damage"), TEXT("총 피해")) : Ui(TEXT("damage"), TEXT("피해"));
        FString Preview = DG_HUD_FORMAT("NEXT   %d   /   %.0f %s", "다음 탄   %d   /   %.0f %s",
            Rounds[0], Weapon.GetRoundDamage(NextRound), DamageLabel);
        if (NextRound.SplashRadius > 0.f)
        {
            Preview += DG_HUD_FORMAT("   /   %.1fm splash", "   /   범위 %.1fm", NextRound.SplashRadius / 100.f);
        }
        DrawHudText(Preview, Gold, DiceX + 14, DiceY + 11);
        const int32 HiddenRounds = Rounds.Num() - ShownRounds;
        const FString QueueLabel = HiddenRounds > 0
            ? DG_HUD_FORMAT("%s   /   +%d queued", "%s   /   대기 탄환 +%d발", *RoundLabel, HiddenRounds)
            : RoundLabel;
        DrawHudText(QueueLabel, Ivory, DiceX + 14, DiceY + 31.f);
        DrawLoadedRounds(MakeArrayView(Rounds).Left(ShownRounds), DiceX + 14, DiceY + 59.f, DicePerRow);
    }
    else
    {
        DrawHudText(bReloading ? Ui(TEXT("ROLLING NEW ROUNDS"), TEXT("장전할 주사위를 굴리는 중")) : Ui(TEXT("MAGAZINE EMPTY"), TEXT("탄창이 비었습니다")), Ivory, DiceX + 14, DiceY + 11);
    }
    DrawHudText(Weapon.GetScopeFOV() > 0.f ? Ui(TEXT("WASD Move | LMB Fire | RMB Scope | R Reload"), TEXT("WASD 이동 | 좌클릭 발사 | 우클릭 조준 | R 재장전"))
        : Ui(TEXT("WASD Move   |   Mouse Aim   |   LMB Fire   |   R Reload"), TEXT("WASD 이동 | 마우스 조준 | 좌클릭 발사 | R 재장전")), Ivory, 18, 174);
    if (!Family.Name.IsEmpty())
    {
        const FString Detail = bMultiProjectile && Weapon.GetLastPelletCount() > 0
            ? DG_HUD_FORMAT("   /   %d pellets", "   /   투사체 %d개", Weapon.GetLastPelletCount()) : FString();
        DrawHudText(DG_HUD_FORMAT("%s   Lv.%d%s", "%s   %d단계%s", *UiData(Family.Name, Family.KoreanName), Weapon.GetRank(), *Detail), Gold, 32, AmmoY - 24);
    }

    if (Mode->bDefeated)
    {
        DrawRect(Panel, X - 180, Y - 42, 360, 84);
        DrawHudText(Ui(TEXT("THE LIGHTHOUSE FELL"), TEXT("등대가 무너졌습니다")), Gold, X - 115, Y - 28, nullptr, 1.35f);
        DrawHudText(Ui(TEXT("Press Enter to play again"), TEXT("Enter를 눌러 다시 시작")), Ivory, X - 103, Y + 8);
        return;
    }

    if (!Progress.GetOffers().IsEmpty())
    {
        DrawAccessoryChoices(Progress);
        return;
    }

    DrawEnemyWarnings(*Mode);
    DrawBossHealth(*Mode);
    DrawFloatingDamage();
    if (Player->IsAiming())
    {
        const float Radius = FMath::Min(X, Y) * 0.67f;
        constexpr int32 Segments = 56;
        for (int32 Index = 0; Index < Segments; ++Index)
        {
            const double A = Index * 2.0 * PI / Segments;
            const double B = (Index + 1) * 2.0 * PI / Segments;
            DrawLine(X + Radius * FMath::Cos(A), Y + Radius * FMath::Sin(A),
                X + Radius * FMath::Cos(B), Y + Radius * FMath::Sin(B), FLinearColor(0.04f, 0.06f, 0.08f), 2.f);
        }
        for (const float Side : {-1.f, 1.f})
        {
            DrawLine(X + Side * 10, Y, X + Side * Radius, Y, Ivory, 1.f);
            DrawLine(X, Y + Side * 10, X, Y + Side * Radius, Ivory, 1.f);
        }
        DrawRect(Ivory, X - 1, Y - 1, 2, 2);
    }
    else
    {
        DrawRect(Ivory, X - 7, Y - 1, 14, 2);
        DrawRect(Ivory, X - 1, Y - 7, 2, 14);
    }
    if (Weapon.HasRecentWeakPointHit())
    {
        DrawLine(X - 15, Y - 15, X - 8, Y - 8, Gold, 2.f);
        DrawLine(X + 15, Y - 15, X + 8, Y - 8, Gold, 2.f);
        DrawLine(X - 15, Y + 15, X - 8, Y + 8, Gold, 2.f);
        DrawLine(X + 15, Y + 15, X + 8, Y + 8, Gold, 2.f);
        DrawHudText(Ui(TEXT("WEAK POINT"), TEXT("약점 적중")), Gold, X - 44, Y + 24);
    }
}

void ADGDefenseHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearStory();
    Super::EndPlay(EndPlayReason);
}

void ADGDefenseHUD::ClearStory()
{
    if (StoryOverlay)
    {
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            Viewport->RemoveViewportWidgetContent(StoryOverlay.ToSharedRef());
        }
        StoryOverlay.Reset();
        DisplayedStoryLine = INDEX_NONE;
    }
}

void ADGDefenseHUD::DrawDayHUD(const ADGDefenseMode& Mode, const ADGDefender& Player)
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FLinearColor Gold(1.f, 0.72f, 0.28f);
    const FLinearColor Panel(0.012f, 0.025f, 0.038f, 0.92f);
    const float X = Canvas->ClipX * 0.5f;
    const float Y = Canvas->ClipY * 0.5f;
    const EDGDayStation Station = Mode.GetDayStation(Player);
    const UDGStory& Story = Mode.GetStory();
    if (Story.IsEndingFinished())
    {
        DrawRect(Panel, X - 160.f, Y - 52.f, 320.f, 104.f);
        DrawHudText(Story.IsMemoryReset() ? Ui(TEXT("ENDING: LOOP"), TEXT("순환 엔딩")) : Ui(TEXT("ENDING: ESCAPE"), TEXT("탈출 엔딩")), Gold, X - 124.f, Y - 28.f, nullptr, 1.3f);
        DrawHudText(Ui(TEXT("[Enter] Restart"), TEXT("[Enter] 다시 시작")), Ivory, X - 124.f, Y + 16.f);
        return;
    }
    if (Story.IsOpen())
    {
        DrawStory(Story);
        return;
    }
    if (Story.IsDialOpen())
    {
        const FString& Number = Story.GetDialNumber();
        const FString Display = Number + FString::ChrN(4 - Number.Len(), TEXT('_'));
        DrawRect(Panel, X - 177.f, Y - 84.f, 354.f, 168.f);
        DrawHudText(Ui(TEXT("COMMUNICATOR"), TEXT("통신기")), Gold, X - 150.f, Y - 63.f, nullptr, 1.15f);
        DrawHudText(Display, Ivory, X - 150.f, Y - 32.f, nullptr, 1.8f);
        DrawHudText(Ui(TEXT("0–9  Number   Backspace  Delete"), TEXT("0–9 숫자 입력   Backspace 지우기")), Ivory, X - 150.f, Y + 11.f);
        DrawHudText(Ui(TEXT("[Enter] Call   [E] Cancel"), TEXT("[Enter] 발신   [E] 취소")), Gold, X - 150.f, Y + 33.f);
        const TCHAR* DialMessage = Story.GetDialMessage(bKoreanUI);
        if (*DialMessage)
        {
            DrawHudText(DialMessage, Ivory, X - 150.f, Y + 57.f);
        }
        return;
    }
    DrawHudText(Ui(TEXT("WASD Move   |   E Interact"), TEXT("WASD 이동   |   E 상호작용")), Ivory, 18, 174);
    if (Story.IsRinging())
    {
        DrawHudText(Ui(TEXT("INCOMING CALL   |   COMMUNICATOR"), TEXT("통신 수신 중   |   통신기")), Gold, 18, 204);
    }
    DrawRect(Ivory, X - 2, Y - 2, 4, 4);
    if (!Mode.IsResting() && !Mode.IsWorkshopOpen())
    {
        const auto LabelStation = [this, Ivory](const FVector& StationPosition, const TCHAR* Name)
        {
            const FVector Point = Project(StationPosition + FVector(0, 0, DGInterior::Floor + 144.f), false);
            if (Point.Z > 0.0 && Point.X > 50.0 && Point.X < Canvas->ClipX - 50.0
                && Point.Y > 20.0 && Point.Y < Canvas->ClipY - 20.0)
            {
                float Width = 0.f;
                float Height = 0.f;
                if (bKoreanUI && FEngineFontServices::IsInitialized())
                {
                    const TSharedPtr<FSlateFontMeasure> Measure = FEngineFontServices::Get().GetFontMeasure();
                    if (Measure)
                    {
                        const FVector2D Size = Measure->Measure(Name, KoreanHudFont(13.f));
                        Width = Size.X;
                        Height = Size.Y;
                    }
                }
                else
                {
                    GetTextSize(Name, Width, Height);
                }
                DrawRect(FLinearColor(0.015f, 0.025f, 0.03f, 0.82f), Point.X - Width * 0.5f - 7.f, Point.Y - 3.f,
                    Width + 14.f, Height + 6.f);
                DrawHudText(Name, Ivory, Point.X - Width * 0.5f, Point.Y);
            }
        };
        LabelStation(DGInterior::RepairConsole, Ui(TEXT("REPAIR"), TEXT("수리 콘솔")));
        LabelStation(DGInterior::Workbench, Ui(TEXT("WORKBENCH"), TEXT("작업대")));
        LabelStation(DGInterior::Bed, Ui(TEXT("BED"), TEXT("침대")));
        LabelStation(DGInterior::Communicator, Story.IsRinging() ? Ui(TEXT("COMMUNICATOR  !"), TEXT("통신기  !")) : Ui(TEXT("COMMUNICATOR"), TEXT("통신기")));
        LabelStation(DGInterior::Radio, Ui(TEXT("RADIO"), TEXT("라디오")));
        LabelStation(DGInterior::BrightnessLever, Ui(TEXT("BEACON LEVER"), TEXT("등대 밝기 레버")));
        if (Rules.bEnableWeatherTestConsole)
        {
            LabelStation(DGInterior::WeatherConsole, Ui(TEXT("WEATHER TEST"), TEXT("날씨 시험기")));
        }
    }
    if (Mode.IsWorkshopOpen() && Station == EDGDayStation::Workshop)
    {
        const float Width = FMath::Min(510.f, Canvas->ClipX - 32.f);
        const float MenuX = X - Width * 0.5f;
        const float Height = 265.f;
        const float MenuY = Y - Height * 0.5f;
        DrawRect(Panel, MenuX, MenuY, Width, Height);
        DrawRect(Gold, MenuX, MenuY, Width, 3.f);
        const TArray<const FDGWeaponUpgrade*> Nodes = Player.Weapon->GetAvailableNodes();
        const int32 Page = Mode.GetWorkshopPage();
        const int32 PageCount = FMath::Max(1, FMath::DivideAndRoundUp(Nodes.Num(), Mode.WorkshopSlots));
        DrawHudText(DG_HUD_FORMAT("WEAPON UPGRADES   /   %d energy", "무기 강화   /   에너지 %d", Mode.Salvage),
            Gold, MenuX + 20, MenuY + 18, nullptr, 1.25f);
        float MouseX = 0.f;
        float MouseY = 0.f;
        const APlayerController* Controller = GetOwningPlayerController();
        const bool bHasMouse = Controller && Controller->GetMousePosition(MouseX, MouseY);
        const FVector2D Mouse(MouseX, MouseY);
        const auto DrawButton = [&](const TCHAR* Label, float Left, float ButtonWidth, bool bEnabled)
        {
            const float Top = MenuY + 46.f;
            const FBox2D Bounds(FVector2D(Left, Top), FVector2D(Left + ButtonWidth, Top + 27.f));
            const bool bHovered = bEnabled && bHasMouse && Bounds.IsInside(Mouse);
            DrawRect(bHovered ? FLinearColor(0.22f, 0.19f, 0.12f) : FLinearColor(0.075f, 0.12f, 0.145f),
                Left, Top, ButtonWidth, 27.f);
            DrawHudText(Label, bEnabled ? Ivory : FLinearColor(0.48f, 0.52f, 0.53f), Left + 8.f, Top + 5.f);
            return bEnabled ? Bounds : FBox2D(ForceInit);
        };
        WorkshopPrevious = DrawButton(TEXT("<  Q"), MenuX + 20.f, 50.f, Page > 0);
        DrawHudText(FString::Printf(TEXT("%d / %d"), Page + 1, PageCount), Ivory, MenuX + 80.f, MenuY + 51.f);
        WorkshopNext = DrawButton(TEXT("F  >"), MenuX + 130.f, 50.f, Page + 1 < PageCount);
        WorkshopClose = DrawButton(Ui(TEXT("Close  E"), TEXT("닫기  E")), MenuX + Width - 100.f, 80.f, true);
        for (int32 Slot = 0; Slot < Mode.WorkshopSlots; ++Slot)
        {
            const int32 Index = Page * Mode.WorkshopSlots + Slot;
            if (!Nodes.IsValidIndex(Index))
            {
                break;
            }
            const FDGWeaponUpgrade& Node = *Nodes[Index];
            const int32 Rank = Player.Weapon->GetNodeRank(Node.Node);
            const bool bAvailable = Player.Weapon->CanUpgradeNode(Node.Node);
            const FString Progress = Node.MaxRank <= 1
                ? (Rank > 0 ? Ui(TEXT("Unlocked"), TEXT("해금됨")) : Ui(TEXT("Unlock"), TEXT("해금")))
                : DG_HUD_FORMAT("Rank %d/%d", "등급 %d/%d", Rank, Node.MaxRank);
            const FString Cost = bAvailable ? DG_HUD_FORMAT("%d energy", "에너지 %d", Player.Weapon->GetNodeCost(Node.Node))
                : (Rank >= FMath::Max(1, Node.MaxRank) ? Ui(TEXT("Complete"), TEXT("최대 등급")) : Ui(TEXT("Incompatible"), TEXT("동시 적용 불가")));
            const float Row = MenuY + 83.f + Slot * 55.f;
            WorkshopRows.Emplace(FVector2D(MenuX + 12.f, Row - 3.f), FVector2D(MenuX + Width - 12.f, Row + 46.f));
            const bool bHovered = bHasMouse && WorkshopRows.Last().IsInside(Mouse);
            DrawRect(bHovered && bAvailable ? FLinearColor(0.22f, 0.19f, 0.12f) : FLinearColor(0.075f, 0.12f, 0.145f),
                MenuX + 12.f, Row - 3.f, Width - 24.f, 49.f);
            DrawHudText(FString::Printf(TEXT("[%d]  %s   /   %s   /   %s"), Slot + 1, *UiData(Node.Name, Node.KoreanName), *Progress, *Cost),
                bAvailable ? Gold : Ivory, MenuX + 20, Row);
            DrawHudText(UiData(Node.Description, Node.KoreanDescription), Ivory, MenuX + 20, Row + 22.f, nullptr, 1.f, Width - 40.f);
        }
    }
    else
    {
        FString Prompt;
        if (Mode.IsResting())
        {
            Prompt = Ui(TEXT("Resting..."), TEXT("쉬는 중…"));
        }
        else
        {
            switch (Station)
            {
            case EDGDayStation::Communicator:
                Prompt = Story.IsRinging() ? Ui(TEXT("[E] Answer the communicator"), TEXT("[E] 통신 받기"))
                    : Story.CanContactNeighbor() ? Ui(TEXT("[E] Make a call"), TEXT("[E] 통신 걸기")) : Ui(TEXT("Communicator   /   Standby"), TEXT("통신기   /   대기 중"));
                break;
            case EDGDayStation::Radio:
                Prompt = Ui(TEXT("[E] Listen to the radio"), TEXT("[E] 라디오 듣기"));
                break;
            case EDGDayStation::WeatherTest:
            {
                const FDGNightWeather& Weather = Mode.GetWeatherForDay(Mode.GetDayNumber());
                Prompt = DG_HUD_FORMAT("[E] Cycle test weather   /   %s%s", "[E] 시험 날씨 변경   /   %s%s",
                    Mode.IsWeatherOverrideActive() ? TEXT("") : Ui(TEXT("Auto: "), TEXT("자동: ")), Ui(Weather.Name, Weather.KoreanName));
                break;
            }
            case EDGDayStation::Brightness:
            {
                const TCHAR* Levels[] = {Ui(TEXT("Low"), TEXT("최저")), Ui(TEXT("Medium"), TEXT("중간")), Ui(TEXT("High"), TEXT("최대"))};
                Prompt = DG_HUD_FORMAT("[E] Beacon lever   /   %s   /   Enemy count x%.2f", "[E] 밝기 레버   /   %s   /   적 물량 %.2f배",
                    Levels[Mode.GetBrightnessLevel()], Mode.GetThreatMultiplier());
                if (Mode.GetDayNumber() == 5 && Story.HasPromisedSevenHelp() && Mode.GetBrightnessLevel() == 0)
                {
                    Prompt += Ui(TEXT("   /   07 support off"), TEXT("   /   7호 지원 꺼짐"));
                }
                break;
            }
            case EDGDayStation::Repair:
                Prompt = DG_HUD_FORMAT("[E] Repair lighthouse   /   %d energy", "[E] 등대 수리   /   에너지 %d", Rules.RepairCost);
                break;
            case EDGDayStation::Workshop:
                Prompt = Ui(TEXT("[E] Open weapon upgrades"), TEXT("[E] 무기 강화 열기"));
                break;
            case EDGDayStation::Bed:
                Prompt = Story.IsFirstBriefingRequired() ? Ui(TEXT("Briefing required before sleeping"), TEXT("잠들기 전에 작전관 브리핑을 받으세요"))
                    : Story.IsFirstNeighborCallRequired() ? Ui(TEXT("Wait for the neighboring lighthouse's call"), TEXT("인접 등대의 통신을 기다리세요"))
                    : Ui(TEXT("[E] Sleep until night"), TEXT("[E] 밤까지 쉬기"));
                break;
            default:
                Prompt = Ui(TEXT("Approach a station to interact."), TEXT("기기에 가까이 가서 상호작용하세요."));
                break;
            }
        }
        const float Width = FMath::Min(480.f, Canvas->ClipX - 32.f);
        DrawRect(Panel, X - Width * 0.5f, Canvas->ClipY - 124.f, Width, 49.f);
        DrawHudText(Prompt, Gold, X - Width * 0.5f + 16.f, Canvas->ClipY - 110.f, nullptr, 1.1f);
    }
    if (!Mode.GetDayMessage().IsEmpty() && !Mode.IsResting())
    {
        DrawHudText(Mode.GetDayMessage(), Ivory, 20, Canvas->ClipY - 49.f);
    }
}

void ADGDefenseHUD::DrawStory(const UDGStory& Story)
{
    if (DisplayedStoryLine == Story.GetDisplayRevision())
    {
        return;
    }
    ClearStory();
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!Viewport)
    {
        return;
    }

    const FDGStoryLine& Line = Story.GetLine();
    const float Width = FMath::Min(830.f, Canvas->ClipX - 36.f);
    static const TSharedRef<FCompositeFont> StoryFont = []()
    {
        const TSharedRef<FCompositeFont> Font = MakeShared<FCompositeFont>();
        Font->DefaultTypeface.Fonts.Emplace(TEXT("Regular"),
            FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"),
            EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        return Font;
    }();
    const FLinearColor Accent = Story.IsRadioOpen() ? FLinearColor(0.43f, 0.78f, 0.74f)
        : FLinearColor(1.f, 0.72f, 0.28f);
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FText Prompt = FText::FromString(Story.IsDoorChoiceOpen()
        ? FString(Ui(TEXT("[1] Ambush the visitor and escape    [2] Open the door"), TEXT("[1] 문 앞의 방문자를 기습해 탈출한다    [2] 문을 열어 준다")))
        : Story.IsSevenHelpChoiceOpen()
        ? FString(Ui(TEXT("[1] Turn up the beacon to help    [2] Share your concerns and hang up"), TEXT("[1] 등대 밝기를 높여 돕는다    [2] 걱정을 전하고 교신을 마친다")))
        : DG_HUD_FORMAT("[E] %s   /   %d of %d", "[E] %s   /   %d / %d",
            Story.GetLineIndex() + 1 == Story.GetLineCount() ? Ui(TEXT("Close"), TEXT("닫기")) : Ui(TEXT("Continue"), TEXT("계속")),
            Story.GetLineIndex() + 1, Story.GetLineCount()));
    StoryOverlay = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(0, 0, 0, 28)
        [
            SNew(SBox).WidthOverride(Width)
            [
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor(0.014f, 0.025f, 0.037f, 0.96f))
                .Padding(FMargin(24.f, 14.f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 9)
                    [
                        SNew(STextBlock).Text(FText::FromString(Story.IsRadioOpen() ? Ui(TEXT("RADIO"), TEXT("라디오")) : Ui(TEXT("COMMUNICATOR"), TEXT("통신기"))))
                        .ColorAndOpacity(Accent)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 9)
                    [
                        SNew(STextBlock).Text(FText::FromString(!bKoreanUI && !Line.EnglishSpeaker.IsEmpty() ? Line.EnglishSpeaker : Line.Speaker)).ColorAndOpacity(Accent)
                        .Font(FSlateFontInfo(StoryFont, 21.f, TEXT("Regular")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 13)
                    [
                        SNew(STextBlock).Text(FText::FromString(!bKoreanUI && !Line.EnglishText.IsEmpty() ? Line.EnglishText : Line.Text)).ColorAndOpacity(Ivory)
                        .Font(FSlateFontInfo(StoryFont, 19.f, TEXT("Regular"))).AutoWrapText(true)
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).Text(Prompt).ColorAndOpacity(Accent)
                        .Font(FSlateFontInfo(StoryFont, 16.f, TEXT("Regular"))).AutoWrapText(true)
                    ]
                ]
            ]
        ];
    Viewport->AddViewportWidgetContent(StoryOverlay.ToSharedRef(), 20);
    DisplayedStoryLine = Story.GetDisplayRevision();
}

void ADGDefenseHUD::ClickWorkshop(ADGDefenseMode& Mode, ADGDefender& Player) const
{
    float MouseX = 0.f;
    float MouseY = 0.f;
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Controller || !Controller->GetMousePosition(MouseX, MouseY)
        || Mode.GetDayStation(Player) != EDGDayStation::Workshop)
    {
        return;
    }
    const FVector2D Mouse(MouseX, MouseY);
    if (WorkshopClose.IsInside(Mouse))
    {
        Mode.Interact(Player);
    }
    else if (WorkshopPrevious.IsInside(Mouse))
    {
        Mode.BrowseWorkshop(Player, -1);
    }
    else if (WorkshopNext.IsInside(Mouse))
    {
        Mode.BrowseWorkshop(Player, 1);
    }
    else
    {
        for (int32 Slot = 0; Slot < WorkshopRows.Num(); ++Slot)
        {
            if (WorkshopRows[Slot].IsInside(Mouse))
            {
                Mode.SelectWorkshopItem(Player, Slot);
                return;
            }
        }
    }
}

int32 ADGDefenseHUD::GetAccessoryAtCursor() const
{
    const APlayerController* Player = GetOwningPlayerController();
    float MouseX = 0.f;
    float MouseY = 0.f;
    if (Player && Player->GetMousePosition(MouseX, MouseY))
    {
        for (int32 Slot = 0; Slot < AccessoryChoiceBounds.Num(); ++Slot)
        {
            if (AccessoryChoiceBounds[Slot].IsInside(FVector2D(MouseX, MouseY)))
            {
                return Slot;
            }
        }
    }
    return INDEX_NONE;
}

void ADGDefenseHUD::DrawAccessoryChoices(const UDGProgression& Progress)
{
    const TArray<int32>& Offers = Progress.GetOffers();
    const TArray<FDGAccessory>& Items = GetDefault<UDGSettings>()->Accessories;
    const FLinearColor Gold(1.f, 0.72f, 0.28f);
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FLinearColor Muted(0.65f, 0.75f, 0.78f);
    const float Width = FMath::Min(680.f, Canvas->ClipX - 36.f);
    const float Height = 94.f + 70.f * Offers.Num();
    const float X = (Canvas->ClipX - Width) * 0.5f;
    const int32 IconsPerRow = FMath::Max(1, FMath::FloorToInt((Width - 32.f) / 48.f));
    int32 OwnedCount = 0;
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        OwnedCount += Progress.Rank(Index) > 0;
    }
    const int32 IconRows = FMath::Max(1, FMath::DivideAndRoundUp(OwnedCount, IconsPerRow));
    const float Y = FMath::Max(32.f + IconRows * 44.f, (Canvas->ClipY - Height) * 0.5f + 28.f);
    DrawRect(FLinearColor(0.01f, 0.015f, 0.023f, 0.66f), 0, 0, Canvas->ClipX, Canvas->ClipY);
    DrawRect(FLinearColor(0.025f, 0.046f, 0.06f), X, Y, Width, Height);
    DrawRect(Gold, X, Y, Width, 3.f);
    DrawHudText(Ui(TEXT("LEVEL UP"), TEXT("레벨 상승")), Gold, X + 22.f, Y + 18.f, nullptr, 1.5f);
    DrawHudText(Ui(TEXT("Click an accessory or press 1–3"), TEXT("액세서리를 클릭하거나 1–3을 누르세요")), Ivory, X + 22.f, Y + 53.f, nullptr, 1.1f);
    AccessoryChoiceBounds.Reset(Offers.Num());
    for (int32 Slot = 0; Slot < Offers.Num(); ++Slot)
    {
        const float RowY = Y + 82.f + 70.f * Slot;
        AccessoryChoiceBounds.Emplace(FVector2D(X + 16.f, RowY), FVector2D(X + Width - 16.f, RowY + 60.f));
    }
    const int32 HoveredChoice = GetAccessoryAtCursor();

    for (int32 Slot = 0; Slot < Offers.Num(); ++Slot)
    {
        const int32 Index = Offers[Slot];
        const FDGAccessory& Item = Items[Index];
        const int32 Rank = Progress.Rank(Index);
        const float RowY = Y + 82.f + 70.f * Slot;
        DrawRect(HoveredChoice == Slot ? FLinearColor(0.22f, 0.19f, 0.12f) : FLinearColor(0.075f, 0.12f, 0.145f),
            X + 16.f, RowY, Width - 32.f, 60.f);
        DrawHudText(FString::FromInt(Slot + 1), Gold, X + 29.f, RowY + 18.f, nullptr, 1.35f);
        const FString Action = Rank == 0 ? Ui(TEXT("Acquire"), TEXT("획득")) : Ui(TEXT("Upgrade"), TEXT("강화"));
        DrawHudText(DG_HUD_FORMAT("%s    %s Lv.%d", "%s    %s %d등급", *UiData(Item.Name, Item.KoreanName), *Action, Rank + 1),
            Ivory, X + 64.f, RowY + 8.f, nullptr, 1.1f);
        DrawHudText(UiData(Item.Description, Item.KoreanDescription), Muted, X + 64.f, RowY + 34.f, nullptr, 1.f, Width - 86.f);
    }

    float MouseX = 0.f;
    float MouseY = 0.f;
    const APlayerController* Player = GetOwningPlayerController();
    const bool bHasMouse = Player && Player->GetMousePosition(MouseX, MouseY);
    const float InventoryY = Y - 3.f - IconRows * 44.f;
    int32 HoveredItem = INDEX_NONE;
    int32 IconIndex = 0;
    DrawHudText(Ui(TEXT("OWNED ACCESSORIES"), TEXT("보유 액세서리")), Muted, X + 18.f, InventoryY - 19.f);
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const int32 Rank = Progress.Rank(Index);
        if (Rank <= 0)
        {
            continue;
        }
        const FDGAccessory& Item = Items[Index];
        const float IconX = X + 18.f + (IconIndex % IconsPerRow) * 48.f;
        const float IconY = InventoryY + (IconIndex / IconsPerRow) * 44.f;
        ++IconIndex;
        const FBox2D Bounds(FVector2D(IconX, IconY), FVector2D(IconX + 42.f, IconY + 38.f));
        const bool bHovered = bHasMouse && Bounds.IsInside(FVector2D(MouseX, MouseY));
        DrawRect(bHovered ? FLinearColor(0.22f, 0.19f, 0.12f) : FLinearColor(0.075f, 0.12f, 0.145f),
            IconX, IconY, 42.f, 38.f);
        DrawHudText(FString::Printf(TEXT("%d %s"), Item.TargetFace, *Item.Icon), Gold, IconX + 5.f, IconY + 3.f);
        DrawHudText(DG_HUD_FORMAT("Lv.%d", "%d등급", Rank), Ivory, IconX + 5.f, IconY + 20.f);
        if (bHovered)
        {
            HoveredItem = Index;
        }
    }
    if (Items.IsValidIndex(HoveredItem))
    {
        const FDGAccessory& Item = Items[HoveredItem];
        DrawRect(FLinearColor(0.035f, 0.06f, 0.08f), X + 16.f, Y + 12.f, Width - 32.f, 65.f);
        DrawHudText(DG_HUD_FORMAT("%s  /  Lv.%d", "%s  /  %d등급", *UiData(Item.Name, Item.KoreanName), Progress.Rank(HoveredItem)), Gold, X + 26.f, Y + 17.f);
        DrawHudText(UiData(Item.Description, Item.KoreanDescription), Ivory, X + 26.f, Y + 42.f, nullptr, 1.f, Width - 52.f);
    }
}

void ADGDefenseHUD::DrawLoadedRounds(TConstArrayView<int32> Rounds, float X, float Y, int32 DicePerRow)
{
    const FLinearColor Ink(0.06f, 0.10f, 0.13f);
    for (int32 Index = 0; Index < Rounds.Num(); ++Index)
    {
        const float Left = X + (Index % DicePerRow) * DieSpacing;
        const float Top = Y + (Index / DicePerRow) * DieSpacing;
        const bool bSelected = Index == 0;
        const FLinearColor FaceColor = bSelected
            ? FLinearColor(1.f, 0.73f, 0.28f) : FLinearColor(0.83f, 0.86f, 0.86f);
        DrawRect(Ink, Left, Top, DieSize, DieSize);
        DrawRect(FaceColor, Left + 2.f, Top + 2.f, DieSize - 4.f, DieSize - 4.f);

        const int32 Face = Rounds[Index];
        const FVector2D Center(Left + DieSize * 0.5f, Top + DieSize * 0.5f);

        const auto DrawPip = [this, Center, Ink](float OffsetX, float OffsetY)
        {
            FCanvasNGonItem Pip(Center + FVector2D(OffsetX, OffsetY), FVector2D(3.4, 3.4), 12, Ink);
            Canvas->DrawItem(Pip);
        };
        if (Face % 2 == 1)
        {
            DrawPip(0, 0);
        }
        if (Face >= 2)
        {
            DrawPip(-12, -12);
            DrawPip(12, 12);
        }
        if (Face >= 4)
        {
            DrawPip(12, -12);
            DrawPip(-12, 12);
        }
        if (Face == 6)
        {
            DrawPip(-12, 0);
            DrawPip(12, 0);
        }
    }
}

void ADGDefenseHUD::DrawEnemyWarnings(const ADGDefenseMode& Mode)
{
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Controller || Mode.LivingEnemies() == 0)
    {
        return;
    }

    FVector ViewLocation;
    FRotator ViewRotation;
    Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
    const FQuat ViewOrientation = ViewRotation.Quaternion();
    const FVector2D Center(Canvas->ClipX * 0.5, Canvas->ClipY * 0.5);
    const FVector2D Min(FMath::Min(28.0, Center.X * 0.25), FMath::Min(180.0, Center.Y * 0.55));
    const FVector2D Max(Canvas->ClipX - Min.X, Canvas->ClipY - FMath::Min(124.0, Center.Y * 0.55));
    const auto DrawSegment = [this](FVector2D Start, FVector2D End, FLinearColor Color)
    {
        DrawLine(Start.X, Start.Y, End.X, End.Y, FLinearColor(0.015f, 0.025f, 0.035f), 5.f);
        DrawLine(Start.X, Start.Y, End.X, End.Y, Color, 2.f);
    };
    const auto IsOnScreen = [this](const FVector& Point)
    {
        return Point.X >= 0.0 && Point.X < Canvas->ClipX && Point.Y >= 0.0 && Point.Y < Canvas->ClipY;
    };

    for (const ADGSeaMonster* Enemy : Mode.GetLivingEnemies())
    {
        if (!IsValid(Enemy) || Enemy->IsDiving())
        {
            continue;
        }

        const bool bBoss = Enemy->IsBoss();
        const FVector Head = Enemy->GetHeadMarkerLocation();
        const FVector Target = bBoss ? Head : Enemy->GetActorLocation();
        const FVector Local = ViewOrientation.UnrotateVector(Target - ViewLocation);
        const FLinearColor Color = bBoss ? FLinearColor(1.f, 0.14f, 0.17f) : FLinearColor(1.f, 0.7f, 0.12f);
        const double Size = bBoss ? 14.0 : 10.0;
        if (!bBoss)
        {
            const bool bHeadInFront = ViewOrientation.UnrotateVector(Head - ViewLocation).X > 1.0;
            const FVector ProjectedHead = bHeadInFront ? Project(Head) : FVector::ZeroVector;
            const bool bHeadVisible = bHeadInFront && IsOnScreen(ProjectedHead);
            const bool bBodyVisible = Local.X > 1.0 && IsOnScreen(Project(Target));
            if (bHeadVisible)
            {
                constexpr float BarWidth = 48.f;
                const float BarX = FMath::Clamp(ProjectedHead.X - BarWidth * 0.5, 0.0, FMath::Max(0.f, Canvas->ClipX - BarWidth));
                const float BarY = FMath::Max(0.0, ProjectedHead.Y - 12.0);
                const float Fraction = FMath::Clamp(Enemy->GetHealth() / Enemy->GetMaxHealth(), 0.f, 1.f);
                DrawRect(FLinearColor(0.025f, 0.014f, 0.019f, 0.92f), BarX, BarY, BarWidth, 7.f);
                DrawRect(FLinearColor(0.96f, 0.22f, 0.20f), BarX + 1.f, BarY + 1.f, (BarWidth - 2.f) * Fraction, 5.f);
                if (Enemy->GetBombPower() > 0.f)
                {
                    DrawHudText(FString::Printf(TEXT("* %.0f"), Enemy->GetBombPower()),
                        FLinearColor(1.f, 0.7f, 0.12f), BarX, FMath::Max(0.f, BarY - 16.f));
                }
            }
            if (bHeadVisible || bBodyVisible)
            {
                continue;
            }
        }
        if (bBoss && Local.X > 1.0)
        {
            const FVector Projected = Project(Target);
            const FVector2D Point(Projected.X, Projected.Y);
            if (Point.X >= Min.X + Size && Point.X <= Max.X - Size
                && Point.Y >= Min.Y + Size && Point.Y <= Max.Y - Size)
            {
                const FVector2D Top = Point - FVector2D(0, Size);
                const FVector2D Bottom = Point + FVector2D(0, Size);
                const FVector2D Left = Point - FVector2D(Size, 0);
                const FVector2D Right = Point + FVector2D(Size, 0);
                DrawSegment(Top, Left, Color);
                DrawSegment(Left, Bottom, Color);
                DrawSegment(Bottom, Right, Color);
                DrawSegment(Right, Top, Color);
                DrawSegment(Point - FVector2D(0, 4), Point, Color);
                DrawRect(Color, Point.X - 1, Point.Y + 3, 2, 2);
                continue;
            }
        }

        FVector2D Direction(Local.Y, -Local.Z);
        if (Local.X <= 1.0)
        {
            // For targets behind the camera, show the side to turn toward.
            Direction.X = FMath::Sign(Local.Y) * FMath::Max(FMath::Abs(Local.Y), -Local.X);
        }
        Direction = Direction.GetSafeNormal();
        if (Direction.IsNearlyZero())
        {
            continue;
        }

        const double EdgeX = Direction.X < 0.0 ? Center.X - Min.X : Max.X - Center.X;
        const double EdgeY = Direction.Y < 0.0 ? Center.Y - Min.Y : Max.Y - Center.Y;
        const double Scale = FMath::Min(EdgeX / FMath::Max(0.0001, FMath::Abs(Direction.X)),
            EdgeY / FMath::Max(0.0001, FMath::Abs(Direction.Y)));
        const FVector2D Tip = Center + Direction * Scale;
        const FVector2D Base = Tip - Direction * (Size * 1.5);
        const FVector2D Side = FVector2D(-Direction.Y, Direction.X) * (Size * 0.65);
        DrawSegment(Base + Side, Tip, Color);
        DrawSegment(Tip, Base - Side, Color);
    }
}

void ADGDefenseHUD::DrawBossHealth(const ADGDefenseMode& Mode)
{
    const ADGSeaMonster* Boss = nullptr;
    for (const ADGSeaMonster* Enemy : Mode.GetLivingEnemies())
    {
        if (IsValid(Enemy) && Enemy->IsBoss())
        {
            Boss = Enemy;
            break;
        }
    }
    if (!Boss)
    {
        return;
    }
    const float Width = FMath::Min(396.f, Canvas->ClipX - 36.f);
    const float Left = (Canvas->ClipX - Width) * 0.5f;
    const float Top = Canvas->ClipX >= 1180.f ? 18.f : 198.f;
    const float Fraction = FMath::Clamp(Boss->GetHealth() / Boss->GetMaxHealth(), 0.f, 1.f);
    DrawRect(FLinearColor(0.03f, 0.015f, 0.023f, 0.93f), Left, Top, Width, 55.f);
    DrawHudText(Ui(TEXT("ABYSSAL WARDEN"), TEXT("심해의 파수꾼")), FLinearColor(1.f, 0.51f, 0.43f), Left + 12.f, Top + 8.f);
    const FString HP = FString::Printf(TEXT("%d / %d"),
        FMath::CeilToInt(Boss->GetHealth()), FMath::CeilToInt(Boss->GetMaxHealth()));
    float TextWidth = 0.f;
    float TextHeight = 0.f;
    GetTextSize(HP, TextWidth, TextHeight);
    DrawHudText(HP, FLinearColor::White, Left + Width - TextWidth - 12.f, Top + 8.f);
    DrawRect(FLinearColor(0.15f, 0.046f, 0.059f), Left + 12.f, Top + 34.f, Width - 24.f, 9.f);
    DrawRect(FLinearColor(0.97f, 0.16f, 0.23f), Left + 12.f, Top + 34.f, (Width - 24.f) * Fraction, 9.f);
    if (Boss->IsRetreating() || Boss->IsDiving() || Boss->IsCharging() || Boss->IsFiringBeam() || Boss->IsHowling()
        || Boss->GetGroggyRemaining() > 0.f)
    {
        DrawRect(FLinearColor(0.03f, 0.015f, 0.023f, 0.93f), Left, Top + 55.f, Width, 35.f);
        const FString Status = Boss->IsRetreating() ? FString(Ui(TEXT("BOSS RETREATING"), TEXT("보스 후퇴 중")))
            : Boss->IsDiving() ? FString(Ui(TEXT("BOSS DIVING"), TEXT("보스 잠수 중"))) : Boss->IsCharging()
            ? DG_HUD_FORMAT("IMMUNE   %.1fs   /   Destroy cores: %d", "무적   %.1f초   /   남은 약점 %d개", Boss->GetChargeRemaining(), Boss->GetActiveCoreCount())
            : Boss->IsFiringBeam() ? FString(Ui(TEXT("LASER FIRING"), TEXT("레이저 발사 중")))
            : Boss->IsHowling() ? FString(Ui(TEXT("HOWLING   /   REINFORCEMENTS INCOMING"), TEXT("하울링   /   괴수 증원 중")))
                : DG_HUD_FORMAT("STAGGERED   %.1fs", "그로기   %.1f초", Boss->GetGroggyRemaining());
        DrawHudText(Status, FLinearColor(0.3f, 0.93f, 1.f), Left + 12.f, Top + 61.f);
    }
}

void ADGDefenseHUD::ShowDamage(ADGSeaMonster& Enemy, float Amount)
{
    constexpr int32 MaxDamageLabels = 64;
    const double Now = GetWorld()->GetTimeSeconds();
    for (int32 Index = FloatingDamage.Num() - 1; Index >= 0 && Now - FloatingDamage[Index].StartedAt < 0.07; --Index)
    {
        FFloatingDamage& Entry = FloatingDamage[Index];
        if (Entry.Target.Get() == &Enemy)
        {
            Entry.Amount += Amount;
            return;
        }
    }
    if (FloatingDamage.Num() >= MaxDamageLabels)
    {
        FloatingDamage.RemoveAt(0);
    }
    const float Side = FloatingDamage.Num() % 2 == 0 ? 1.f : -1.f;
    FloatingDamage.Add({&Enemy, Enemy.GetHeadMarkerLocation(), Amount, Now, Side, Enemy.IsBoss()});
}

void ADGDefenseHUD::DrawFloatingDamage()
{
    constexpr double Lifetime = 0.95;
    const double Now = GetWorld()->GetTimeSeconds();
    FloatingDamage.RemoveAll([Now](const FFloatingDamage& Entry)
    {
        return Now - Entry.StartedAt >= Lifetime;
    });
    for (const FFloatingDamage& Entry : FloatingDamage)
    {
        const FVector Projected = Project(Entry.Location);
        if (Projected.Z <= 0.0 || Projected.X < 0.0 || Projected.X > Canvas->ClipX
            || Projected.Y < 0.0 || Projected.Y > Canvas->ClipY)
        {
            continue;
        }
        const float Age = (Now - Entry.StartedAt) / Lifetime;
        const float Alpha = 1.f - FMath::SmoothStep(0.37f, 1.f, Age);
        const float Scale = Entry.bBoss ? 1.35f : 1.18f;
        const FString Number = Entry.Amount < 0.1f ? TEXT("<0.1")
            : FMath::IsNearlyEqual(Entry.Amount, FMath::RoundToFloat(Entry.Amount), 0.01f)
                ? FString::FromInt(FMath::RoundToInt(Entry.Amount)) : FString::Printf(TEXT("%.1f"), Entry.Amount);
        float Width = 0.f;
        float Height = 0.f;
        GetTextSize(Number, Width, Height, nullptr, Scale);
        const float X = Projected.X - Width * 0.5f + Entry.Side * (24.f + Age * 22.f);
        const float Y = Projected.Y - Height - Age * 45.f;
        DrawHudText(Number, FLinearColor(0.015f, 0.01f, 0.012f, Alpha), X + 1.f, Y + 2.f, nullptr, Scale);
        DrawHudText(Number, Entry.bBoss ? FLinearColor(1.f, 0.45f, 0.3f, Alpha) : FLinearColor(1.f, 0.9f, 0.59f, Alpha),
            X, Y, nullptr, Scale);
    }
}
