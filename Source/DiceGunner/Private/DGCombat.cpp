#include "DGCombat.h"

#include "Camera/CameraTypes.h"
#include "Engine/OverlapResult.h"
#include "DGDefense.h"
#include "DGProjectile.h"
#include "DGImpactEffect.h"
#include "DGSettings.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
    constexpr int32 DiceSides = 6;
}

int32 UDGProgression::XPNeeded() const
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    return FMath::Max(1, Rules.FirstLevelXP + (Level - 1) * Rules.XPPerLevel);
}

int32 UDGProgression::Rank(int32 Index) const
{
    return Ranks.FindRef(Index);
}

void UDGProgression::GainXP(int32 Amount)
{
    XP += FMath::Max(0, Amount);
    while (XP >= XPNeeded())
    {
        XP -= XPNeeded();
        ++Level;
        ++PendingChoices;
    }
    if (PendingChoices > 0 && Offers.IsEmpty())
    {
        RefreshOffers();
    }
}

void UDGProgression::RefreshOffers()
{
    Offers.Reset();
    const TArray<FDGAccessory>& Items = GetDefault<UDGSettings>()->Accessories;
    if (PendingChoices > 0)
    {
        TArray<int32> Eligible;
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            if (Items[Index].MaxRank <= 0 || Rank(Index) < Items[Index].MaxRank)
            {
                Eligible.Add(Index);
            }
        }
        while (Offers.Num() < 3 && !Eligible.IsEmpty())
        {
            const int32 Pick = FMath::RandRange(0, Eligible.Num() - 1);
            Offers.Add(Eligible[Pick]);
            Eligible.RemoveAtSwap(Pick);
        }
    }

    if (Offers.IsEmpty())
    {
        PendingChoices = 0;
        if (bPausedForChoice)
        {
            UGameplayStatics::SetGamePaused(this, false);
            bPausedForChoice = false;
            ADGDefender* Player = Cast<ADGDefender>(GetOwner());
            if (APlayerController* Controller = Player ? Player->GetController<APlayerController>() : nullptr)
            {
                const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
                if (!Mode || !Mode->IsWorkshopOpen())
                {
                    Controller->bShowMouseCursor = false;
                    Controller->SetInputMode(FInputModeGameOnly());
                }
            }
        }
    }
    else if (!bPausedForChoice)
    {
        bPausedForChoice = UGameplayStatics::SetGamePaused(this, true);
        if (ADGDefender* Player = Cast<ADGDefender>(GetOwner()))
        {
            if (APlayerController* Controller = Player->GetController<APlayerController>())
            {
                FInputModeGameAndUI InputMode;
                InputMode.SetHideCursorDuringCapture(false);
                Controller->SetInputMode(InputMode);
                Controller->bShowMouseCursor = true;
            }
        }
    }
}

void UDGProgression::Choose(int32 Slot)
{
    if (Offers.IsValidIndex(Slot))
    {
        ++Ranks.FindOrAdd(Offers[Slot]);
        --PendingChoices;
        RefreshOffers();
    }
}

FDGDiceFace UDGProgression::ResolveRound(int32 Face) const
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const int32 FaceIndex = Face - 1;
    FDGDiceFace Round = Rules.FireFaces.IsValidIndex(FaceIndex) ? Rules.FireFaces[FaceIndex] : FDGDiceFace{};
    float BonusDamage = 0.f;
    for (const auto& Pair : Ranks)
    {
        if (!Rules.Accessories.IsValidIndex(Pair.Key))
        {
            continue;
        }
        const FDGAccessory& Item = Rules.Accessories[Pair.Key];
        if (Item.TargetFace == 0 || Item.TargetFace == Face)
        {
            BonusDamage += Pair.Value * Item.DamagePerRank;
            Round.SplashRadius += Pair.Value * Item.SplashRadiusPerRank;
            Round.Repair += Pair.Value * Item.RepairPerRank;
            Round.Bomb += Pair.Value * Item.BombPerRank;
            Round.Slow += Pair.Value * Item.SlowPerRank;
            Round.WeakPointBonus += Pair.Value * Item.WeakPointPerRank;
            Round.RefundChance += Pair.Value * Item.RefundChancePerRank;
            Round.WeakPointRepair += Pair.Value * Item.WeakPointRepairPerRank;
            Round.SlowedDamageBonus += Pair.Value * Item.SlowedDamagePerRank;
            Round.CycleReduction += Pair.Value * Item.CycleReductionPerRank;
            Round.SpreadReduction += Pair.Value * Item.SpreadReductionPerRank;
            Round.SplashDamageBonus += Pair.Value * Item.SplashDamagePerRank;
        }
    }
    Round.DamageMultiplier *= 1.f + BonusDamage;
    return Round;
}

float UDGProgression::GetFaceWeight(int32 Face) const
{
    const TArray<FDGAccessory>& Items = GetDefault<UDGSettings>()->Accessories;
    float Weight = 1.f;
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        if (Items[Index].TargetFace == Face || Items[Index].TargetFace == 0)
        {
            Weight += Rank(Index) * Items[Index].FaceWeightPerRank;
        }
    }
    return FMath::Max(0.f, Weight);
}

int32 UDGProgression::RollRoundFace() const
{
    float Weights[DiceSides];
    float Total = 0.f;
    for (int32 Index = 0; Index < DiceSides; ++Index)
    {
        Weights[Index] = GetFaceWeight(Index + 1);
        Total += Weights[Index];
    }
    float Roll = FMath::FRand() * Total;
    for (int32 Index = 0; Index < DiceSides - 1; ++Index)
    {
        Roll -= Weights[Index];
        if (Roll < 0.f)
        {
            return Index + 1;
        }
    }
    return DiceSides;
}

void UDGWeapon::BeginPlay()
{
    Super::BeginPlay();
    LoadMagazine();
}

void UDGWeapon::LoadMagazine()
{
    MagazineCapacity = GetNodeRank(EDGWeaponNode::Precision) > 0 ? 1
        : FMath::RandRange(1, DiceSides) * GetMagazineMultiplier();
    ++MagazineGeneration;
    AutoReloadAfter = 0.0;
    LoadedRounds.Reset(MagazineCapacity);
    const ADGDefender* Player = Cast<ADGDefender>(GetOwner());
    for (int32 Index = 0; Index < MagazineCapacity; ++Index)
    {
        LoadedRounds.Add(Player ? Player->Progression->RollRoundFace() : FMath::RandRange(1, DiceSides));
    }
}

bool UDGWeapon::IsReloading() const
{
    return GetWorld()->GetTimerManager().IsTimerActive(ReloadTimer);
}

bool UDGWeapon::HasRecentWeakPointHit() const
{
    return WeakPointFeedbackUntil > GetWorld()->GetTimeSeconds();
}

float UDGWeapon::GetRoundDamage(const FDGDiceFace& Face) const
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const FDGWeaponFamily& Data = Rules.GetWeaponFamily(Family);
    return Rules.ShotDamage * Face.DamageMultiplier * Data.DamageScale;
}

float UDGWeapon::GetProjectileSpeed() const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return FMath::Max(100.f, Data.ProjectileSpeed * (1.f + NodeValue(EDGWeaponNode::Velocity)));
}

float UDGWeapon::GetProjectileGravityScale() const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return FMath::Max(0.f, Data.ProjectileGravityScale - NodeValue(EDGWeaponNode::Gravity));
}

int32 UDGWeapon::GetRank() const
{
    int32 Rank = 1;
    for (const auto& Pair : NodeRanks)
    {
        Rank += Pair.Value;
    }
    return Rank;
}

int32 UDGWeapon::GetNodeRank(EDGWeaponNode Node) const
{
    return NodeRanks.FindRef(Node);
}

float UDGWeapon::NodeValue(EDGWeaponNode Node) const
{
    const FDGWeaponUpgrade* Data = GetDefault<UDGSettings>()->FindWeaponUpgrade(Node);
    return Data ? Data->Value * GetNodeRank(Node) : 0.f;
}

TArray<const FDGWeaponUpgrade*> UDGWeapon::GetAvailableNodes() const
{
    TArray<const FDGWeaponUpgrade*> Nodes;
    for (const FDGWeaponUpgrade& Data : GetDefault<UDGSettings>()->WeaponUpgrades)
    {
        if ((Data.RequiredFamily == EDGWeaponFamily::Starter || Data.RequiredFamily == Family)
            && (!Data.ProjectileOnly || Family != EDGWeaponFamily::Sniper))
        {
            Nodes.Add(&Data);
        }
    }
    return Nodes;
}

int32 UDGWeapon::GetNodeCost(EDGWeaponNode Node) const
{
    const FDGWeaponUpgrade* Data = GetDefault<UDGSettings>()->FindWeaponUpgrade(Node);
    return Data ? FMath::Max(0, Data->Cost) + FMath::Max(0, Data->CostPerRank) * GetNodeRank(Node) : 0;
}

bool UDGWeapon::CanUpgradeNode(EDGWeaponNode Node) const
{
    const FDGWeaponUpgrade* Data = GetDefault<UDGSettings>()->FindWeaponUpgrade(Node);
    return Data
        && (Data->RequiredFamily == EDGWeaponFamily::Starter || Data->RequiredFamily == Family)
        && (!Data->ProjectileOnly || Family != EDGWeaponFamily::Sniper)
        && GetNodeRank(Node) < FMath::Max(1, Data->MaxRank)
        && (Node != EDGWeaponNode::Precision || GetNodeRank(EDGWeaponNode::Magazine) == 0)
        && (Node != EDGWeaponNode::Magazine || GetNodeRank(EDGWeaponNode::Precision) == 0);
}

float UDGWeapon::GetScopeFOV() const
{
    return FMath::Clamp(NodeValue(EDGWeaponNode::Scope), 0.f, 90.f);
}

float UDGWeapon::GetWeakPointMultiplier() const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return FMath::Max(1.f, Data.WeakPointMultiplier + NodeValue(EDGWeaponNode::WeakPoint)
        + NodeValue(EDGWeaponNode::Precision));
}

int32 UDGWeapon::GetMagazineMultiplier() const
{
    return FMath::Clamp(1 + FMath::RoundToInt(NodeValue(EDGWeaponNode::Magazine)), 1, DiceSides);
}

void UDGWeapon::EquipFamily(EDGWeaponFamily ChosenFamily)
{
    Family = ChosenFamily;
    NodeRanks.Reset();
    LoadMagazine();
}

bool UDGWeapon::UpgradeNode(EDGWeaponNode Node)
{
    if (!CanUpgradeNode(Node))
    {
        return false;
    }
    ++NodeRanks.FindOrAdd(Node);
    if (Node == EDGWeaponNode::Precision || Node == EDGWeaponNode::Magazine)
    {
        LoadMagazine();
    }
    return true;
}

void UDGWeapon::StartFire()
{
    Fire();
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (Mode && !Mode->IsDay() && !Mode->bDefeated && GetNodeRank(EDGWeaponNode::Automatic) > 0)
    {
        GetWorld()->GetTimerManager().SetTimer(AutoFireTimer, this, &UDGWeapon::Fire, 0.02f, true);
    }
}

void UDGWeapon::EndFire()
{
    GetWorld()->GetTimerManager().ClearTimer(AutoFireTimer);
}

void UDGWeapon::Fire()
{
    if (GetNodeRank(EDGWeaponNode::Burst) == 0)
    {
        FireRound();
        return;
    }
    if (ActiveBurst || GetWorld()->GetTimeSeconds() < NextFireAt)
    {
        return;
    }
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    const TSharedRef<FDGBurst> Burst = MakeShared<FDGBurst>();
    Burst->BonusMultiplier = FMath::Max(1.f, Data.BurstFinisherMultiplier);
    if (FireRound(Burst, 0) && !LoadedRounds.IsEmpty())
    {
        ActiveBurst = Burst;
        NextBurstIndex = 1;
        GetWorld()->GetTimerManager().SetTimer(BurstTimer, this, &UDGWeapon::ContinueBurst,
            FMath::Max(0.03f, Data.BurstInterval), true);
    }
}

void UDGWeapon::ContinueBurst()
{
    if (!FireRound(ActiveBurst, NextBurstIndex++) || NextBurstIndex >= 3 || LoadedRounds.IsEmpty())
    {
        StopBurst();
    }
}

void UDGWeapon::StopBurst()
{
    GetWorld()->GetTimerManager().ClearTimer(BurstTimer);
    ActiveBurst.Reset();
}

bool UDGWeapon::FireRound(const TSharedPtr<FDGBurst>& Burst, int32 BurstIndex)
{
    ADGDefender* Player = Cast<ADGDefender>(GetOwner());
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (!Player || !Player->GetController() || !Mode || Mode->IsDay() || Mode->bDefeated
        || IsReloading() || (BurstIndex <= 0 && GetWorld()->GetTimeSeconds() < NextFireAt))
    {
        return false;
    }
    if (LoadedRounds.IsEmpty())
    {
        if (BurstIndex <= 0 && GetWorld()->GetTimeSeconds() >= AutoReloadAfter)
        {
            Reload();
        }
        return false;
    }

    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const FDGWeaponFamily& Weapon = Rules.GetWeaponFamily(Family);
    const int32 RoundFace = LoadedRounds[0];
    const FDGDiceFace Face = Player->Progression->ResolveRound(RoundFace);
    LoadedRounds.RemoveAt(0, 1, EAllowShrinking::No);
    if (BurstIndex <= 0)
    {
        const float CycleScale = FMath::Max(0.35f, 1.f - NodeValue(EDGWeaponNode::FireRate) - Face.CycleReduction);
        const float Interval = FMath::Max(0.05f, Rules.ShotInterval * Weapon.IntervalScale * CycleScale);
        NextFireAt = GetWorld()->GetTimeSeconds() + (Burst ? FMath::Max(Interval, Weapon.BurstInterval * 3.f) : Interval);
    }
    const TSharedRef<FDGShot> Shot = MakeShared<FDGShot>();
    Shot->RoundDamage = GetRoundDamage(Face);
    Shot->WeakPointMultiplier = GetWeakPointMultiplier() + Face.WeakPointBonus;
    Shot->SplashRadius = Face.SplashRadius;
    Shot->Repair = Face.Repair;
    Shot->Bomb = Face.Bomb;
    Shot->Slow = Face.Slow;
    Shot->RefundChance = FMath::Clamp(Face.RefundChance, 0.f, 1.f);
    Shot->WeakPointRepair = Face.WeakPointRepair;
    Shot->SlowedDamageBonus = Face.SlowedDamageBonus;
    Shot->SplashDamageBonus = Face.SplashDamageBonus;
    Shot->bRefundOnHit = GetNodeRank(EDGWeaponNode::Refund) > 0;
    Shot->bRefundOnWeakPoint = GetNodeRank(EDGWeaponNode::Precision) > 0;
    Shot->RoundFace = RoundFace;
    Shot->MagazineGeneration = MagazineGeneration;
    Shot->Burst = Burst;
    Shot->BurstIndex = BurstIndex;

    FMinimalViewInfo ShotView;
    Player->CalcCamera(0.f, ShotView);
    const FVector Origin = ShotView.Location;
    const FRotator Aim = ShotView.Rotation;
    Player->ApplyShotRecoil();
    const int32 Extra = FMath::RoundToInt(NodeValue(EDGWeaponNode::Pellets));
    const int32 MinPellets = FMath::Clamp(Weapon.MinPellets + Extra, 1, 16);
    const int32 MaxPellets = FMath::Clamp(Weapon.MaxPellets + Extra, MinPellets, 16);
    const int32 PelletCount = FMath::RandRange(MinPellets, MaxPellets);
    Shot->ProjectileCount = PelletCount;
    LastPelletCount = PelletCount;
    const float BaseSpread = PelletCount > 1 ? FMath::Max(2.f, Weapon.SpreadDegrees) : 0.f;
    const float Spread = FMath::DegreesToRadians(FMath::Clamp(
        BaseSpread - NodeValue(EDGWeaponNode::Spread) - Face.SpreadReduction, 0.f, 25.f));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DGShot), false, Player);
    FActorSpawnParameters ProjectileSpawn;
    ProjectileSpawn.Owner = Player;
    ProjectileSpawn.Instigator = Player;
    ProjectileSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const float Range = Rules.Range * Weapon.RangeScale * FMath::Max(0.1f, 1.f + NodeValue(EDGWeaponNode::Range));
    const float Speed = GetProjectileSpeed();
    const float GravityScale = GetProjectileGravityScale();
    if ((Shot->bRefundOnHit || Shot->RefundChance > 0.f) && LoadedRounds.IsEmpty())
    {
        AutoReloadAfter = GetWorld()->GetTimeSeconds() + Range / Speed + 0.15;
    }
    for (int32 Index = 0; Index < PelletCount; ++Index)
    {
        const FVector Direction = Index == 0 ? Aim.Vector() : FMath::VRandCone(Aim.Vector(), Spread);
        if (Family == EDGWeaponFamily::Sniper)
        {
            const FVector End = Origin + Direction * Range;
            FHitResult Hit;
            FVector WaterImpact;
            const bool bWater = ADGImpactEffect::FindWaterImpact(Origin, End, WaterImpact);
            const FVector TraceEnd = bWater ? WaterImpact : End;
            const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Origin, TraceEnd, ECC_Visibility, Query);
            DrawDebugLine(GetWorld(), Origin - FVector::UpVector * 18.f + Aim.RotateVector(FVector(0, 18, 0)),
                bHit ? Hit.ImpactPoint : TraceEnd, FColor(255, 194, 93), false, 0.09f, 0, 2.f);
            if (bHit)
            {
                ResolveImpact(Hit, *Shot);
            }
            else if (bWater)
            {
                ADGImpactEffect::Spawn(*GetWorld(), WaterImpact, true);
            }
        }
        else if (ADGProjectile* Projectile = GetWorld()->SpawnActor<ADGProjectile>(Origin, Direction.Rotation(), ProjectileSpawn))
        {
            Projectile->Launch(*this, Shot, Direction, Speed, GravityScale, Range);
        }
    }
    return true;
}

void UDGWeapon::ResolveImpact(const FHitResult& Hit, FDGShot& Shot)
{
    ADGSeaMonster* Monster = Cast<ADGSeaMonster>(Hit.GetActor());
    ADGDefender* Player = Cast<ADGDefender>(GetOwner());
    if (!Monster || !Player || !Player->GetController())
    {
        return;
    }
    const bool bWeakPoint = Monster->IsWeakPoint(Hit.GetComponent());
    if (Monster->IsCharging() && !bWeakPoint)
    {
        return;
    }
    if (bWeakPoint)
    {
        WeakPointFeedbackUntil = GetWorld()->GetTimeSeconds() + 0.3;
    }
    const bool bWasSlowed = Monster->IsSlowed();
    const float ProjectileDamage = Shot.RoundDamage / Shot.ProjectileCount;
    if (Shot.SplashRadius > 0.f)
    {
        TArray<FOverlapResult> Nearby;
        GetWorld()->OverlapMultiByObjectType(Nearby, Hit.ImpactPoint, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldDynamic), FCollisionShape::MakeSphere(Shot.SplashRadius));
        TSet<AActor*> Damaged;
        Damaged.Add(Monster);
        for (const FOverlapResult& Overlap : Nearby)
        {
            ADGSeaMonster* Other = Cast<ADGSeaMonster>(Overlap.GetActor());
            if (Other && !Damaged.Contains(Other))
            {
                Damaged.Add(Other);
                UGameplayStatics::ApplyDamage(Other, ProjectileDamage * (0.6f + Shot.SplashDamageBonus),
                    Player->GetController(), Player, nullptr);
            }
        }
    }
    if (!Monster->IsCharging())
    {
        Monster->ApplyRoundStatus(Shot.Bomb, Shot.Slow);
        const float Repair = Shot.Repair + (bWeakPoint ? Shot.WeakPointRepair : 0.f);
        if (Repair > 0.f)
        {
            if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
            {
                Mode->LighthouseHP = FMath::Min(GetDefault<UDGSettings>()->LighthouseHP, Mode->LighthouseHP + Repair);
            }
        }
    }
    if (Shot.bRefundOnHit || (Shot.bRefundOnWeakPoint && bWeakPoint)
        || (Shot.RefundChance > 0.f && FMath::FRand() < Shot.RefundChance))
    {
        RestoreRound(Shot);
        Shot.bRefundOnHit = false;
        Shot.bRefundOnWeakPoint = false;
        Shot.RefundChance = 0.f;
    }
    float Damage = ProjectileDamage * (bWeakPoint ? Shot.WeakPointMultiplier : 1.f)
        * (bWasSlowed ? 1.f + Shot.SlowedDamageBonus : 1.f);
    if (Shot.Burst && Shot.BurstIndex >= 0 && (Shot.Burst->HitMask & (1 << Shot.BurstIndex)) == 0)
    {
        FDGBurst& Burst = *Shot.Burst;
        const uint8 Before = Burst.HitMask;
        Burst.HitMask |= 1 << Shot.BurstIndex;
        if (Shot.BurstIndex == 2 && Burst.HitMask == 0b111 && Before != 0b111)
        {
            Damage *= Burst.BonusMultiplier;
        }
        else if (Shot.BurstIndex == 2)
        {
            Burst.ThirdTarget = Monster;
            Burst.ThirdDamage = Damage;
        }
        else if (Burst.HitMask == 0b111 && Before != 0b111 && Burst.ThirdTarget.IsValid())
        {
            UGameplayStatics::ApplyDamage(Burst.ThirdTarget.Get(), Burst.ThirdDamage * (Burst.BonusMultiplier - 1.f),
                Player->GetController(), Player, nullptr);
        }
    }
    UGameplayStatics::ApplyPointDamage(Monster, Damage, -Hit.ImpactNormal, Hit, Player->GetController(), Player, nullptr);
}

void UDGWeapon::RestoreRound(const FDGShot& Shot)
{
    if (Shot.MagazineGeneration == MagazineGeneration && LoadedRounds.Num() < MagazineCapacity)
    {
        LoadedRounds.Add(Shot.RoundFace);
    }
}

void UDGWeapon::Reload()
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (!Mode || Mode->IsDay() || Mode->bDefeated || IsReloading())
    {
        return;
    }
    StopBurst();
    const float ReloadScale = FMath::Max(0.25f, 1.f - NodeValue(EDGWeaponNode::Reload));
    GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UDGWeapon::LoadMagazine,
        FMath::Max(0.05f, Rules.ReloadTime * ReloadScale), false);
}

void UDGWeapon::Stop()
{
    GetWorld()->GetTimerManager().ClearTimer(ReloadTimer);
    EndFire();
    StopBurst();
}
