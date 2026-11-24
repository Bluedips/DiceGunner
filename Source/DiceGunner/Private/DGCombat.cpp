#include "DGCombat.h"

#include "Camera/CameraTypes.h"
#include "Engine/OverlapResult.h"
#include "DGDefense.h"
#include "DGProjectile.h"
#include "DGSettings.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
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
            if (Rank(Index) < Items[Index].MaxRank)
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
        }
    }
    else if (!bPausedForChoice)
    {
        bPausedForChoice = UGameplayStatics::SetGamePaused(this, true);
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
        const FDGAccessory& Item = Rules.Accessories[Pair.Key];
        if (Item.TargetFace == 0 || Item.TargetFace == Face)
        {
            BonusDamage += Pair.Value * Item.DamagePerRank;
            Round.SplashRadius += Pair.Value * Item.SplashRadiusPerRank;
        }
    }
    Round.DamageMultiplier *= 1.f + BonusDamage;
    return Round;
}

void UDGWeapon::BeginPlay()
{
    Super::BeginPlay();
    LoadMagazine();
}

void UDGWeapon::LoadMagazine()
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    const int32 Minimum = FMath::Clamp(1 + BranchTotal(&FDGWeaponBranch::MinMagazinePerRank), 1, DiceSides);
    MagazineCapacity = GetCapstone() == EDGWeaponCapstone::Precision ? 1
        : FMath::RandRange(Minimum, DiceSides) * FMath::Clamp(Data.MagazineMultiplier, 1, DiceSides);
    ++MagazineGeneration;
    AutoReloadAfter = 0.0;
    LoadedRounds.Reset(MagazineCapacity);
    for (int32 Index = 0; Index < MagazineCapacity; ++Index)
    {
        LoadedRounds.Add(FMath::RandRange(1, DiceSides));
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
    const float BranchScale = FMath::Max(0.05f, 1.f + BranchTotal(&FDGWeaponBranch::DamageScalePerRank));
    return Rules.ShotDamage * Face.DamageMultiplier * Data.DamageScale * BranchScale
        * (1.f + FMath::Max(0, GetRank() - 1) * Data.DamagePerRank);
}

float UDGWeapon::GetProjectileSpeed(int32 RankOffset) const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    const int32 Upgrades = FMath::Max(0, GetRank() + RankOffset - 1);
    return FMath::Max(100.f, Data.ProjectileSpeed * (1.f + Upgrades * Data.ProjectileSpeedPerRank));
}

float UDGWeapon::GetProjectileGravityScale() const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return FMath::Max(0.f, Data.ProjectileGravityScale + FMath::Max(0, GetRank() - 1) * Data.ProjectileGravityPerRank);
}

int32 UDGWeapon::GetRank() const
{
    return Family == EDGWeaponFamily::Starter ? 0 : 1 + BranchRanks[0] + BranchRanks[1];
}

int32 UDGWeapon::GetBranchRank(int32 Slot) const
{
    return Slot >= 0 && Slot < UE_ARRAY_COUNT(BranchRanks) ? BranchRanks[Slot] : 0;
}

float UDGWeapon::BranchTotal(float FDGWeaponBranch::* Field) const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return BranchRanks[0] * (Data.FirstBranch.*Field) + BranchRanks[1] * (Data.SecondBranch.*Field);
}

int32 UDGWeapon::BranchTotal(int32 FDGWeaponBranch::* Field) const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    return BranchRanks[0] * (Data.FirstBranch.*Field) + BranchRanks[1] * (Data.SecondBranch.*Field);
}

EDGWeaponCapstone UDGWeapon::GetCapstone() const
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    const int32 Required = FMath::Max(1, Data.MaxRank - 1);
    for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(BranchRanks); ++Slot)
    {
        if (BranchRanks[Slot] >= Required)
        {
            return Data.GetBranch(Slot).Capstone;
        }
    }
    return EDGWeaponCapstone::None;
}

void UDGWeapon::EquipFamily(EDGWeaponFamily ChosenFamily)
{
    Family = ChosenFamily;
    BranchRanks[0] = BranchRanks[1] = 0;
    LoadMagazine();
}

bool UDGWeapon::UpgradeBranch(int32 Slot)
{
    const FDGWeaponFamily& Data = GetDefault<UDGSettings>()->GetWeaponFamily(Family);
    if (Family == EDGWeaponFamily::Starter || Slot < 0 || Slot >= UE_ARRAY_COUNT(BranchRanks)
        || GetRank() >= Data.MaxRank)
    {
        return false;
    }
    ++BranchRanks[Slot];
    if (GetCapstone() == EDGWeaponCapstone::Precision || Data.GetBranch(Slot).MinMagazinePerRank != 0)
    {
        LoadMagazine();
    }
    return true;
}

void UDGWeapon::StartFire()
{
    Fire();
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (Mode && !Mode->IsDay() && !Mode->bDefeated && GetCapstone() != EDGWeaponCapstone::Burst
        && GetDefault<UDGSettings>()->GetWeaponFamily(Family).Automatic)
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
    if (GetCapstone() != EDGWeaponCapstone::Burst)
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
        const float Interval = FMath::Max(0.05f, Rules.ShotInterval * Weapon.IntervalScale);
        NextFireAt = GetWorld()->GetTimeSeconds() + (Burst ? FMath::Max(Interval, Weapon.BurstInterval * 3.f) : Interval);
    }
    const TSharedRef<FDGShot> Shot = MakeShared<FDGShot>();
    Shot->Damage = GetRoundDamage(Face);
    Shot->WeakPointMultiplier = FMath::Max(1.f, Weapon.WeakPointMultiplier + BranchTotal(&FDGWeaponBranch::WeakPointBonusPerRank));
    Shot->SplashRadius = Face.SplashRadius;
    const EDGWeaponCapstone Capstone = GetCapstone();
    Shot->bRefundOnHit = Capstone == EDGWeaponCapstone::Refund;
    Shot->bRefundOnWeakPoint = Capstone == EDGWeaponCapstone::Precision;
    Shot->RoundFace = RoundFace;
    Shot->MagazineGeneration = MagazineGeneration;
    Shot->Burst = Burst;
    Shot->BurstIndex = BurstIndex;

    FMinimalViewInfo ShotView;
    Player->CalcCamera(0.f, ShotView);
    const FVector Origin = ShotView.Location;
    const FRotator Aim = ShotView.Rotation;
    Player->ApplyShotRecoil();
    const int32 MinPellets = FMath::Clamp(Weapon.MinPellets + BranchTotal(&FDGWeaponBranch::MinPelletsPerRank), 1, 16);
    const int32 MaxPellets = FMath::Clamp(Weapon.MaxPellets + BranchTotal(&FDGWeaponBranch::MaxPelletsPerRank), MinPellets, 16);
    const int32 PelletCount = FMath::RandRange(MinPellets, MaxPellets);
    LastPelletCount = PelletCount;
    const float Spread = FMath::DegreesToRadians(FMath::Clamp(Weapon.SpreadDegrees + BranchTotal(&FDGWeaponBranch::SpreadPerRank), 0.f, 25.f));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DGShot), false, Player);
    FActorSpawnParameters ProjectileSpawn;
    ProjectileSpawn.Owner = Player;
    ProjectileSpawn.Instigator = Player;
    ProjectileSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const float Range = Rules.Range * FMath::Max(0.1f, Weapon.RangeScale + BranchTotal(&FDGWeaponBranch::RangeScalePerRank));
    const float Speed = GetProjectileSpeed();
    const float GravityScale = GetProjectileGravityScale();
    if (Shot->bRefundOnHit && LoadedRounds.IsEmpty())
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
            const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Origin, End, ECC_Visibility, Query);
            DrawDebugLine(GetWorld(), Origin - FVector::UpVector * 18.f + Aim.RotateVector(FVector(0, 18, 0)),
                bHit ? Hit.ImpactPoint : End, FColor(255, 194, 93), false, 0.09f, 0, 2.f);
            if (bHit)
            {
                ResolveImpact(Hit, *Shot);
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
    if (bWeakPoint)
    {
        WeakPointFeedbackUntil = GetWorld()->GetTimeSeconds() + 0.3;
    }
    if (Shot.SplashRadius > 0.f && !Shot.bSplashApplied)
    {
        Shot.bSplashApplied = true;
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
                UGameplayStatics::ApplyDamage(Other, Shot.Damage * 0.6f, Player->GetController(), Player, nullptr);
            }
        }
    }
    if (Shot.bRefundOnHit || (Shot.bRefundOnWeakPoint && bWeakPoint))
    {
        RestoreRound(Shot);
        Shot.bRefundOnHit = false;
        Shot.bRefundOnWeakPoint = false;
    }
    float Damage = Shot.Damage * (bWeakPoint ? Shot.WeakPointMultiplier : 1.f);
    if (Shot.Burst && Shot.BurstIndex >= 0)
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
    UGameplayStatics::ApplyDamage(Monster, Damage, Player->GetController(), Player, nullptr);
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
    const float ReloadScale = FMath::Max(0.25f, 1.f + BranchTotal(&FDGWeaponBranch::ReloadScalePerRank));
    GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UDGWeapon::LoadMagazine,
        FMath::Max(0.05f, Rules.ReloadTime * ReloadScale), false);
}

void UDGWeapon::Stop()
{
    GetWorld()->GetTimerManager().ClearTimer(ReloadTimer);
    EndFire();
    StopBurst();
}
