#include "DGDefense.h"

#include "CanvasItem.h"
#include "DGCombat.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr float DieSize = 48.f;
    constexpr float DieSpacing = 56.f;
}

void ADGDefenseHUD::DrawHUD()
{
    Super::DrawHUD();
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    const ADGDefender* Player = Cast<ADGDefender>(GetOwningPawn());
    if (!Mode || !Player || !Canvas)
    {
        return;
    }

    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const UDGProgression& Progress = *Player->Progression;
    const UDGWeapon& Weapon = *Player->Weapon;
    const FDGWeaponFamily& Family = Rules.GetWeaponFamily(Weapon.GetFamily());
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FLinearColor Gold(1.f, 0.72f, 0.28f);
    const FLinearColor Panel(0.012f, 0.025f, 0.038f, 0.88f);
    const float X = Canvas->ClipX * 0.5f;
    const float Y = Canvas->ClipY * 0.5f;

    DrawRect(Panel, 18, 18, 374, 146);
    DrawText(FString::Printf(TEXT("LIGHTHOUSE   %.0f / %.0f"), Mode->LighthouseHP, Rules.LighthouseHP), Ivory, 32, 28, nullptr, 1.12f);
    DrawRect(FLinearColor(0.16f, 0.21f, 0.25f), 32, 55, 346, 5);
    DrawRect(Gold, 32, 55, 346 * FMath::Clamp(Mode->LighthouseHP / FMath::Max(1.f, Rules.LighthouseHP), 0.f, 1.f), 5);
    const int32 NextWave = Mode->Wave + 1;
    const FString Phase = Mode->bBreak
        ? FString::Printf(TEXT("%s %d in %ds"), NextWave % FMath::Max(1, Rules.BossEvery) == 0
            ? TEXT("BOSS WAVE") : TEXT("Wave"), NextWave, FMath::CeilToInt(Mode->PhaseTime))
        : FString::Printf(TEXT("%s %d    /    %d threats"), Mode->bBossWave ? TEXT("BOSS WAVE") : TEXT("Wave"),
            Mode->Wave, Mode->PendingEnemies + Mode->LivingEnemies());
    DrawText(Mode->IsDay() ? FString::Printf(TEXT("DAY %d"), Mode->NightNumber)
        : FString::Printf(TEXT("NIGHT %d   |   %s"), Mode->NightNumber, *Phase), Gold, 32, 70, nullptr, 1.1f);
    DrawText(FString::Printf(TEXT("Level %d    XP %d / %d"), Progress.Level, Progress.XP, Progress.XPNeeded()),
        Ivory, 32, 100);
    DrawText(FString::Printf(TEXT("SALVAGE   %d"), Mode->Salvage), Gold, 32, 126);
    if (Mode->IsDay())
    {
        DrawDayHUD(*Mode, *Player);
        return;
    }

    const bool bReloading = Weapon.IsReloading();
    const TArray<int32>& Rounds = Weapon.GetLoadedRounds();
    const float AmmoY = Canvas->ClipY - 82.f;
    DrawRect(Panel, 18, AmmoY, 182, 64);
    DrawText(FString::Printf(TEXT("AMMO   %d / %d"), Rounds.Num(), Weapon.GetMagazineCapacity()),
        Ivory, 32, AmmoY + 9, nullptr, 1.3f);
    DrawText(bReloading ? TEXT("RELOADING") : TEXT("R  Reload"), Gold, 32, AmmoY + 38);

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
        const TCHAR* DamageLabel = Family.MaxPellets > 1 ? TEXT("damage/pellet") : TEXT("damage");
        FString Preview = FString::Printf(TEXT("NEXT   %d   /   %.0f %s"),
            Rounds[0], Weapon.GetRoundDamage(NextRound), DamageLabel);
        if (NextRound.SplashRadius > 0.f)
        {
            Preview += FString::Printf(TEXT("   /   %.1fm splash"), NextRound.SplashRadius / 100.f);
        }
        DrawText(Preview, Gold, DiceX + 14, DiceY + 11);
        const int32 HiddenRounds = Rounds.Num() - ShownRounds;
        const FString QueueLabel = HiddenRounds > 0
            ? FString::Printf(TEXT("%s   /   +%d queued"), *NextRound.Label, HiddenRounds)
            : NextRound.Label;
        DrawText(QueueLabel, Ivory, DiceX + 14, DiceY + 31.f);
        DrawLoadedRounds(MakeArrayView(Rounds).Left(ShownRounds), DiceX + 14, DiceY + 59.f, DicePerRow);
    }
    else
    {
        DrawText(bReloading ? TEXT("ROLLING NEW ROUNDS") : TEXT("MAGAZINE EMPTY"), Ivory, DiceX + 14, DiceY + 11);
    }
    DrawText(Family.AimFOV > 0.f ? TEXT("WASD Move | LMB Fire | RMB Scope | R Reload")
        : TEXT("WASD Move   |   Mouse Aim   |   LMB Fire   |   R Reload"), Ivory, 18, 174);
    if (!Family.Name.IsEmpty())
    {
        const FString Detail = Family.MaxPellets > 1 && Weapon.GetLastPelletCount() > 0
            ? FString::Printf(TEXT("   /   %d pellets"), Weapon.GetLastPelletCount()) : FString();
        DrawText(FString::Printf(TEXT("%s   Lv.%d%s"), *Family.Name, Weapon.GetRank(), *Detail), Gold, 32, AmmoY - 24);
    }

    if (Mode->bDefeated)
    {
        DrawRect(Panel, X - 180, Y - 42, 360, 84);
        DrawText(TEXT("THE LIGHTHOUSE FELL"), Gold, X - 115, Y - 28, nullptr, 1.35f);
        DrawText(TEXT("Press Enter to play again"), Ivory, X - 103, Y + 8);
        return;
    }

    if (!Progress.GetOffers().IsEmpty())
    {
        DrawAccessoryChoices(Progress);
        return;
    }

    DrawEnemyWarnings(*Mode);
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
        DrawText(TEXT("WEAK POINT"), Gold, X - 44, Y + 24);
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
    const EDGWeaponFamily Current = Player.Weapon->GetFamily();
    DrawText(TEXT("WASD Move   |   E Interact"), Ivory, 18, 174);
    DrawRect(Ivory, X - 2, Y - 2, 4, 4);
    if (!Mode.IsResting() && !Mode.IsChoosingFamily())
    {
        const auto LabelStation = [this, Ivory](const FVector& StationPosition, const TCHAR* Name)
        {
            const FVector Point = Project(StationPosition + FVector(0, 0, DGInterior::Floor + 144.f), false);
            if (Point.Z > 0.0 && Point.X > 50.0 && Point.X < Canvas->ClipX - 50.0
                && Point.Y > 20.0 && Point.Y < Canvas->ClipY - 20.0)
            {
                float Width = 0.f;
                float Height = 0.f;
                GetTextSize(Name, Width, Height);
                DrawRect(FLinearColor(0.015f, 0.025f, 0.03f, 0.82f), Point.X - Width * 0.5f - 7.f, Point.Y - 3.f,
                    Width + 14.f, Height + 6.f);
                DrawText(Name, Ivory, Point.X - Width * 0.5f, Point.Y);
            }
        };
        LabelStation(DGInterior::RepairConsole, TEXT("REPAIR"));
        LabelStation(DGInterior::Workbench, TEXT("WORKBENCH"));
        LabelStation(DGInterior::Bed, TEXT("BED"));
    }
    if (Mode.IsChoosingFamily() && Station == EDGDayStation::Workshop)
    {
        const float Width = FMath::Min(510.f, Canvas->ClipX - 32.f);
        const float MenuX = X - Width * 0.5f;
        const bool bUnlocking = Current == EDGWeaponFamily::Starter;
        const float Height = bUnlocking ? 246.f : 265.f;
        const float MenuY = Y - Height * 0.5f;
        DrawRect(Panel, MenuX, MenuY, Width, Height);
        DrawRect(Gold, MenuX, MenuY, Width, 3.f);
        if (bUnlocking)
        {
            DrawText(TEXT("CHOOSE YOUR WEAPON FAMILY"), Gold, MenuX + 20, MenuY + 18, nullptr, 1.3f);
            DrawText(TEXT("Your choice determines all later weapon upgrades."), Ivory, MenuX + 20, MenuY + 52);
            const TCHAR* Descriptions[] = {TEXT("High damage and long range"), TEXT("Wide spread with multiple pellets"),
                TEXT("Hold fire for automatic shots")};
            for (int32 Slot = 0; Slot < 3; ++Slot)
            {
                const FDGWeaponFamily& Family = Rules.GetWeaponFamily(Mode.GetFamilyForSlot(Slot));
                const float Row = MenuY + 83.f + Slot * 51.f;
                DrawText(FString::Printf(TEXT("[%d]  %s   /   %d salvage"), Slot + 1, *Family.Name, Family.UnlockCost),
                    Gold, MenuX + 20, Row);
                DrawText(Descriptions[Slot], Ivory, MenuX + 48, Row + 20);
            }
        }
        else
        {
            const FDGWeaponFamily& Family = Rules.GetWeaponFamily(Current);
            DrawText(FString::Printf(TEXT("UPGRADE %s   /   %d salvage"), *Family.Name, Mode.GetUpgradeCost(Player)),
                Gold, MenuX + 20, MenuY + 18, nullptr, 1.25f);
            DrawText(TEXT("Mix paths or finish one for mastery."), Ivory, MenuX + 20, MenuY + 51);
            for (int32 Slot = 0; Slot < 2; ++Slot)
            {
                const FDGWeaponBranch& Branch = Family.GetBranch(Slot);
                const float Row = MenuY + 83.f + Slot * 82.f;
                DrawText(FString::Printf(TEXT("[%d]  %s   %d/%d"), Slot + 1, *Branch.Name,
                    Player.Weapon->GetBranchRank(Slot), FMath::Max(1, Family.MaxRank - 1)), Gold, MenuX + 20, Row);
                DrawText(Branch.Description, Ivory, MenuX + 20, Row + 22.f);
                DrawText(Branch.Mastery, Ivory, MenuX + 20, Row + 44.f);
            }
        }
    }
    else
    {
        FString Prompt;
        if (Mode.IsResting())
        {
            Prompt = TEXT("Resting...");
        }
        else
        {
            switch (Station)
            {
            case EDGDayStation::Repair:
                Prompt = FString::Printf(TEXT("[E] Repair lighthouse   /   %d salvage"), Rules.RepairCost);
                break;
            case EDGDayStation::Workshop:
                if (Current == EDGWeaponFamily::Starter)
                {
                    Prompt = TEXT("[E] Choose a weapon family");
                }
                else
                {
                    const FDGWeaponFamily& Family = Rules.GetWeaponFamily(Current);
                    Prompt = Player.Weapon->GetRank() >= Family.MaxRank
                        ? FString::Printf(TEXT("%s   /   Max rank"), *Family.Name)
                        : FString::Printf(TEXT("[E] Choose %s Lv.%d upgrade   /   %d salvage"),
                            *Family.Name, Player.Weapon->GetRank() + 1, Mode.GetUpgradeCost(Player));
                    if (Current != EDGWeaponFamily::Sniper && Player.Weapon->GetRank() < Family.MaxRank)
                    {
                        DrawText(FString::Printf(TEXT("Projectile speed   %.0f to %.0f m/s"),
                            Player.Weapon->GetProjectileSpeed() / 100.f, Player.Weapon->GetProjectileSpeed(1) / 100.f),
                            Ivory, X - 140.f, Canvas->ClipY - 151.f);
                    }
                }
                break;
            case EDGDayStation::Bed:
                Prompt = TEXT("[E] Sleep until night");
                break;
            default:
                Prompt = TEXT("Approach the repair console, workbench or bed.");
                break;
            }
        }
        const float Width = FMath::Min(480.f, Canvas->ClipX - 32.f);
        DrawRect(Panel, X - Width * 0.5f, Canvas->ClipY - 124.f, Width, 49.f);
        DrawText(Prompt, Gold, X - Width * 0.5f + 16.f, Canvas->ClipY - 110.f, nullptr, 1.1f);
    }
    if (!Mode.GetDayMessage().IsEmpty() && !Mode.IsResting())
    {
        DrawText(Mode.GetDayMessage(), Ivory, 20, Canvas->ClipY - 49.f);
    }
}

void ADGDefenseHUD::DrawAccessoryChoices(const UDGProgression& Progress)
{
    const TArray<int32>& Offers = Progress.GetOffers();
    const TArray<FDGAccessory>& Items = GetDefault<UDGSettings>()->Accessories;
    const FLinearColor Gold(1.f, 0.72f, 0.28f);
    const FLinearColor Ivory(1.f, 0.95f, 0.85f);
    const FLinearColor Muted(0.65f, 0.75f, 0.78f);
    const float Width = FMath::Min(560.f, Canvas->ClipX - 36.f);
    const float Height = 94.f + 70.f * Offers.Num();
    const float X = (Canvas->ClipX - Width) * 0.5f;
    const float Y = (Canvas->ClipY - Height) * 0.5f;
    DrawRect(FLinearColor(0.01f, 0.015f, 0.023f, 0.66f), 0, 0, Canvas->ClipX, Canvas->ClipY);
    DrawRect(FLinearColor(0.025f, 0.046f, 0.06f), X, Y, Width, Height);
    DrawRect(Gold, X, Y, Width, 3.f);
    DrawText(TEXT("LEVEL UP"), Gold, X + 22.f, Y + 18.f, nullptr, 1.5f);
    DrawText(TEXT("Choose an accessory to resume"), Ivory, X + 22.f, Y + 53.f, nullptr, 1.1f);

    for (int32 Slot = 0; Slot < Offers.Num(); ++Slot)
    {
        const int32 Index = Offers[Slot];
        const FDGAccessory& Item = Items[Index];
        const int32 Rank = Progress.Rank(Index);
        const float RowY = Y + 82.f + 70.f * Slot;
        DrawRect(FLinearColor(0.075f, 0.12f, 0.145f), X + 16.f, RowY, Width - 32.f, 60.f);
        DrawText(FString::FromInt(Slot + 1), Gold, X + 29.f, RowY + 18.f, nullptr, 1.35f);
        const FString Action = Rank == 0 ? TEXT("Acquire") : TEXT("Upgrade");
        DrawText(FString::Printf(TEXT("%s    %s Lv.%d"), *Item.Name, *Action, Rank + 1),
            Ivory, X + 64.f, RowY + 8.f, nullptr, 1.1f);
        TArray<FString> Effects;
        Effects.Add(Item.TargetFace == 0 ? FString(TEXT("All rounds")) : FString::Printf(TEXT("Face %d"), Item.TargetFace));
        if (!FMath::IsNearlyZero(Item.DamagePerRank))
        {
            Effects.Add(FString::Printf(TEXT("%+.0f%% damage"), Item.DamagePerRank * 100.f));
        }
        if (Item.SplashRadiusPerRank > 0.f)
        {
            Effects.Add(FString::Printf(TEXT("+%.1fm splash"), Item.SplashRadiusPerRank / 100.f));
        }
        DrawText(FString::Join(Effects, TEXT("   /   ")), Muted, X + 64.f, RowY + 34.f);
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

    for (const ADGSeaMonster* Enemy : Mode.GetLivingEnemies())
    {
        if (!IsValid(Enemy))
        {
            continue;
        }

        const FVector Target = Enemy->GetActorLocation() + FVector::UpVector * (65.0 * Enemy->GetActorScale3D().Z);
        const FVector Local = ViewOrientation.UnrotateVector(Target - ViewLocation);
        const FLinearColor Color = Enemy->IsBoss() ? FLinearColor(1.f, 0.14f, 0.17f) : FLinearColor(1.f, 0.7f, 0.12f);
        const double Size = Enemy->IsBoss() ? 14.0 : 10.0;
        if (Local.X > 1.0)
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
