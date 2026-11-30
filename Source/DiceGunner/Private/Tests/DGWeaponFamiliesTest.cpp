#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "DGProjectile.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGWeaponFamiliesTest, "DiceGunner.ZZWeapons.ScopeWeakPointShotgunAR",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGWeaponFamiliesTest::RunTest(const FString& Parameters)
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
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    UDGWeapon* Weapon = Player->Weapon;
    if (Weapon->GetFamily() != EDGWeaponFamily::Sniper)
    {
        Weapon->EquipFamily(EDGWeaponFamily::Sniper);
    }
    Weapon->UpgradeNode(EDGWeaponNode::Scope);
    FMinimalViewInfo Unscoped;
    Player->CalcCamera(0.f, Unscoped);
    const TWeakObjectPtr<ADGDefender> Defender(Player);
    Player->GetController<APlayerController>()->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE,
        EKeys::RightMouseButton, IE_Pressed, FPlatformTime::Cycles64()));

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender, Unscoped]()
    {
        ADGDefender* Current = Defender.Get();
        if (!TestNotNull(TEXT("Active defender"), Current))
        {
            return;
        }
        const UDGSettings& CurrentRules = *GetDefault<UDGSettings>();
        APlayerController* Controller = Current->GetController<APlayerController>();
        FMinimalViewInfo Scoped;
        Current->CalcCamera(0.f, Scoped);
        TestTrue(TEXT("Right mouse button enters scope and narrows FOV"),
            Current->IsAiming() && Scoped.FOV < Unscoped.FOV - 20.f);
        ADGSeaMonster* Target = Current->GetWorld()->SpawnActor<ADGSeaMonster>(
            Scoped.Location + FVector(2300, 0, -175), FRotator(0, 180, 0));
        if (!TestNotNull(TEXT("Weak-point target"), Target))
        {
            return;
        }
        FDGEnemyStats Stats = CurrentRules.Monster;
        Stats.Health = 5000.f;
        Target->Initialize(Stats, false, FVector::ZeroVector);
        UStaticMeshComponent* Marker = nullptr;
        for (UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(Target))
        {
            if (Target->IsWeakPoint(Part))
            {
                Marker = Part;
                break;
            }
        }
        UDGWeapon* CurrentGun = Current->Weapon;
        if (TestNotNull(TEXT("Enemy has a weak-point collider"), Marker)
            && TestFalse(TEXT("Sniper has a loaded die"), CurrentGun->GetLoadedRounds().IsEmpty()))
        {
            const FVector Offset = Marker->GetComponentLocation() - Target->GetActorLocation();
            const double Forward = FVector::DotProduct(Offset, Target->GetActorForwardVector());
            TestTrue(TEXT("Weak point is 45 degrees upward from the enemy's front"),
                Forward > 0.0 && FMath::IsNearlyEqual(Forward, Offset.Z, 0.1));
            Controller->SetControlRotation((Marker->GetComponentLocation() - Scoped.Location).Rotation());
            Controller->PlayerCameraManager->UpdateCamera(0.f);
            FMinimalViewInfo ShotView;
            Current->CalcCamera(0.f, ShotView);
            FHitResult Trace;
            Current->GetWorld()->LineTraceSingleByChannel(Trace, ShotView.Location,
                ShotView.Location + ShotView.Rotation.Vector() * 12000.f, ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(DGWeakPointTest), false, Current));
            TestTrue(FString::Printf(TEXT("Aim ray hits the marker (hit: %s, aim: %s, marker: %s)"),
                *GetNameSafe(Trace.GetComponent()), *ShotView.Rotation.ToString(), *Marker->GetComponentLocation().ToString()),
                Target->IsWeakPoint(Trace.GetComponent()));
            const float Damage = CurrentGun->GetRoundDamage(
                Current->Progression->ResolveRound(CurrentGun->GetLoadedRounds()[0]));
            TestTrue(TEXT("Extra projectile can be purchased for the sniper"), CurrentGun->UpgradeNode(EDGWeaponNode::Pellets));
            for (int32 Rank = 0; Rank < 4; ++Rank)
            {
                CurrentGun->UpgradeNode(EDGWeaponNode::Spread);
            }
            CurrentGun->Fire();
            TestEqual(TEXT("The shot splits into two projectiles"), CurrentGun->GetLastPelletCount(), 2);
            const float Remaining = Target->TakeDamage(Stats.Health, FDamageEvent(), Controller, Current);
            TestTrue(TEXT("Two weak-point hits share one round's damage and retain the weak-point multiplier"),
                FMath::IsNearlyEqual(Stats.Health - Remaining, Damage * CurrentGun->GetWeakPointMultiplier(), 0.05f));
            TestTrue(TEXT("Weak-point feedback is active"), CurrentGun->HasRecentWeakPointHit());
            FMinimalViewInfo AfterShot;
            Current->CalcCamera(0.f, AfterShot);
            TestTrue(TEXT("Sniper recoil exceeds base recoil"),
                AfterShot.Rotation.Pitch - Controller->GetControlRotation().Pitch > CurrentRules.RecoilPitch);
        }
        else
        {
            Target->Destroy();
        }
        Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE,
            EKeys::RightMouseButton, IE_Released, FPlatformTime::Cycles64()));
        CurrentGun->EquipFamily(EDGWeaponFamily::Shotgun);
        TestTrue(TEXT("Shotgun independently upgrades projectile count"), CurrentGun->UpgradeNode(EDGWeaponNode::Pellets));
        CurrentGun->Reload();
    }, 0.45f));

    const float ReloadWait = FMath::Max(0.05f, Rules.ReloadTime) + 0.75f;
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender]()
    {
        if (ADGDefender* Current = Defender.Get())
        {
            UDGWeapon* CurrentGun = Current->Weapon;
            const int32 Before = CurrentGun->GetLoadedRounds().Num();
            CurrentGun->Fire();
            TestEqual(TEXT("Shotgun consumes exactly one die"), CurrentGun->GetLoadedRounds().Num(), Before - 1);
            TestTrue(TEXT("One extra projectile raises the shotgun roll to two through seven"),
                CurrentGun->GetLastPelletCount() >= 2 && CurrentGun->GetLastPelletCount() <= 7);
            CurrentGun->EquipFamily(EDGWeaponFamily::AR);
            for (int32 Index = 0; Index < 5; ++Index)
            {
                CurrentGun->UpgradeNode(EDGWeaponNode::Magazine);
            }
            CurrentGun->Reload();
        }
    }, ReloadWait));

    const TSharedRef<TWeakObjectPtr<ADGSeaMonster>> ProjectileTarget = MakeShared<TWeakObjectPtr<ADGSeaMonster>>();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Defender, ProjectileTarget]()
    {
        if (ADGDefender* Current = Defender.Get())
        {
            UDGWeapon* CurrentGun = Current->Weapon;
            const int32 Capacity = CurrentGun->GetMagazineCapacity();
            TestTrue(TEXT("AR magazine is d6 times six"), Capacity >= 6 && Capacity <= 36 && Capacity % 6 == 0);
            TestEqual(TEXT("AR rolls a die for every round"), CurrentGun->GetLoadedRounds().Num(), Capacity);

            const float OriginalSpeed = CurrentGun->GetProjectileSpeed();
            const float OriginalGravity = CurrentGun->GetProjectileGravityScale();
            CurrentGun->UpgradeNode(EDGWeaponNode::Velocity);
            TestTrue(TEXT("AR upgrade increases projectile speed"), CurrentGun->GetProjectileSpeed() > OriginalSpeed);
            TestEqual(TEXT("Velocity node leaves gravity scale independent"), CurrentGun->GetProjectileGravityScale(), OriginalGravity);

            AController* Controller = Current->GetController();
            Controller->SetControlRotation(FRotator::ZeroRotator);
            FMinimalViewInfo View;
            Current->CalcCamera(0.f, View);
            ADGSeaMonster* Target = Current->GetWorld()->SpawnActor<ADGSeaMonster>(
                View.Location + FVector(2700, 0, 0), FRotator(0, 180, 0));
            if (TestNotNull(TEXT("Projectile target"), Target))
            {
                FDGEnemyStats TargetStats;
                TargetStats.Health = 1.f;
                Target->Initialize(TargetStats, false, FVector::ZeroVector);
                Target->SetActorTickEnabled(false);
                *ProjectileTarget = Target;
                CurrentGun->Fire();
                TestTrue(TEXT("AR spawns a traveling projectile"), bool(TActorIterator<ADGProjectile>(Current->GetWorld())));
                TestTrue(TEXT("Target survives the frame in which the AR fires"), IsValid(Target));
            }
        }
    }, ReloadWait));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, ProjectileTarget]()
    {
        TestFalse(TEXT("AR projectile kills the target after traveling"), ProjectileTarget->IsValid());
    }, 0.65f));
    return true;
}

#endif
