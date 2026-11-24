#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

namespace
{
    ADGSeaMonster* SpawnTestTarget(ADGDefender& Defender, float Health, float Size)
    {
        Defender.GetController()->SetControlRotation(FRotator::ZeroRotator);
        FMinimalViewInfo View;
        Defender.CalcCamera(0.f, View);
        ADGSeaMonster* Target = Defender.GetWorld()->SpawnActor<ADGSeaMonster>(
            View.Location + FVector(1800, 0, 0), FRotator(0, 180, 0));
        if (Target)
        {
            FDGEnemyStats Stats;
            Stats.Health = Health;
            Stats.Size = Size;
            Target->Initialize(Stats, false, FVector::ZeroVector);
            Target->SetActorTickEnabled(false);
        }
        return Target;
    }

    void CompleteBranch(UDGWeapon& Weapon, EDGWeaponFamily Family, int32 Branch)
    {
        Weapon.EquipFamily(Family);
        const int32 Max = GetDefault<UDGSettings>()->GetWeaponFamily(Family).MaxRank;
        for (int32 Rank = 1; Rank < Max; ++Rank)
        {
            Weapon.UpgradeBranch(Branch);
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGWeaponBranchTest, "DiceGunner.ZZZBranches.MixedAndCapstones",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGWeaponBranchTest::RunTest(const FString& Parameters)
{
    ADGDefender* Player = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (World && World->IsGameWorld() && World->GetAuthGameMode<ADGDefenseMode>())
        {
            APlayerController* Controller = World->GetFirstPlayerController();
            Player = Controller ? Cast<ADGDefender>(Controller->GetPawn()) : nullptr;
            break;
        }
    }
    if (!TestNotNull(TEXT("Defense pawn"), Player))
    {
        return false;
    }

    UDGWeapon& Weapon = *Player->Weapon;
    Weapon.EquipFamily(EDGWeaponFamily::Sniper);
    TestTrue(TEXT("First branch can be purchased"), Weapon.UpgradeBranch(0));
    TestTrue(TEXT("Second branch can be mixed in"), Weapon.UpgradeBranch(1));
    TestEqual(TEXT("Both branch points are retained"), Weapon.GetBranchRank(0) + Weapon.GetBranchRank(1), 2);
    TestTrue(TEXT("Mixed build has no exclusive capstone"), Weapon.GetCapstone() == EDGWeaponCapstone::None);

    CompleteBranch(Weapon, EDGWeaponFamily::Sniper, 1);
    TestTrue(TEXT("Steady sniper has at least five rounds"), Weapon.GetMagazineCapacity() >= 5);
    const float SteadyDamage = Weapon.GetRoundDamage(FDGDiceFace{});
    CompleteBranch(Weapon, EDGWeaponFamily::Sniper, 0);
    TestTrue(TEXT("Steady sniper trades damage for magazine reliability"), SteadyDamage < Weapon.GetRoundDamage(FDGDiceFace{}));
    TestTrue(TEXT("Dedicated sniper unlocks precision"), Weapon.GetCapstone() == EDGWeaponCapstone::Precision);
    if (!TestEqual(TEXT("Precision has exactly one round"), Weapon.GetLoadedRounds().Num(), 1))
    {
        return false;
    }
    TestFalse(TEXT("Points cannot exceed the weapon rank limit"), Weapon.UpgradeBranch(1));

    ADGSeaMonster* PrecisionTarget = SpawnTestTarget(*Player, 5000.f, 1.35f);
    if (!TestNotNull(TEXT("Precision target"), PrecisionTarget))
    {
        return false;
    }
    FMinimalViewInfo View;
    Player->CalcCamera(0.f, View);
    for (const UStaticMeshComponent* Component : TInlineComponentArray<UStaticMeshComponent*>(PrecisionTarget))
    {
        if (PrecisionTarget->IsWeakPoint(Component))
        {
            Player->GetController()->SetControlRotation((Component->GetComponentLocation() - View.Location).Rotation());
            break;
        }
    }
    const int32 OriginalRound = Weapon.GetLoadedRounds()[0];
    Weapon.Fire();
    TestTrue(TEXT("Precision landed on the weak point"), Weapon.HasRecentWeakPointHit());
    TestTrue(TEXT("Precision preserves the same loaded die"),
        Weapon.GetLoadedRounds().Num() == 1 && Weapon.GetLoadedRounds()[0] == OriginalRound);
    PrecisionTarget->Destroy();

    const TWeakObjectPtr<ADGDefender> Defender(Player);
    const TSharedRef<TWeakObjectPtr<ADGSeaMonster>> BurstTarget = MakeShared<TWeakObjectPtr<ADGSeaMonster>>();
    const TSharedRef<float> BurstDamage = MakeShared<float>(0.f);
    constexpr float TargetHealth = 5000.f;
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender, BurstTarget, BurstDamage]()
    {
        if (ADGDefender* Current = Defender.Get())
        {
            UDGWeapon& Gun = *Current->Weapon;
            CompleteBranch(Gun, EDGWeaponFamily::AR, 0);
            TestTrue(TEXT("Dedicated AR unlocks burst"), Gun.GetCapstone() == EDGWeaponCapstone::Burst);
            *BurstTarget = SpawnTestTarget(*Current, TargetHealth, 5.f);
            const int32 Before = Gun.GetLoadedRounds().Num();
            if (!TestTrue(TEXT("Burst starts with at least three rounds"), Before >= 3))
            {
                return;
            }
            const float Multiplier = GetDefault<UDGSettings>()->AR.BurstFinisherMultiplier;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const float Damage = Gun.GetRoundDamage(Current->Progression->ResolveRound(Gun.GetLoadedRounds()[Index]));
                *BurstDamage += Damage * (Index == 2 ? Multiplier : 1.f);
            }
            Gun.Fire();
            TestEqual(TEXT("Burst only launches first round immediately"), Gun.GetLoadedRounds().Num(), Before - 1);
        }
    }, 1.0f));

    const TSharedRef<int32> RefundCapacity = MakeShared<int32>(0);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender, BurstTarget, BurstDamage, RefundCapacity]()
    {
        if (ADGDefender* Current = Defender.Get())
        {
            if (TestNotNull(TEXT("Burst target survived test shots"), BurstTarget->Get()))
            {
                const float Remaining = (*BurstTarget)->TakeDamage(TargetHealth, FDamageEvent(),
                    Current->GetController(), Current);
                TestTrue(FString::Printf(TEXT("Three hits activate finisher (expected %.2f, actual %.2f)"),
                    *BurstDamage, TargetHealth - Remaining), FMath::IsNearlyEqual(TargetHealth - Remaining, *BurstDamage, 0.05f));
            }
            UDGWeapon& Gun = *Current->Weapon;
            CompleteBranch(Gun, EDGWeaponFamily::AR, 1);
            TestTrue(TEXT("Dedicated AR unlocks refund"), Gun.GetCapstone() == EDGWeaponCapstone::Refund);
            SpawnTestTarget(*Current, 1.f, 5.f);
            *RefundCapacity = Gun.GetLoadedRounds().Num();
            Gun.Fire();
            TestEqual(TEXT("Flying round is debited until it hits"), Gun.GetLoadedRounds().Num(), *RefundCapacity - 1);
        }
    }, 0.7f));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender, RefundCapacity]()
    {
        if (ADGDefender* Current = Defender.Get())
        {
            TestEqual(TEXT("Landed suppressive AR round is returned"), Current->Weapon->GetLoadedRounds().Num(), *RefundCapacity);
        }
    }, 0.65f));
    return true;
}

#endif
