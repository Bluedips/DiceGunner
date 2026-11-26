#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "DGCombat.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGMagazineTest, "DiceGunner.Weapon.DiceMagazine",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGMagazineTest::RunTest(const FString& Parameters)
{
    UDGWeapon* Weapon = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (World && World->IsGameWorld() && World->GetAuthGameMode<ADGDefenseMode>())
        {
            if (APlayerController* Controller = World->GetFirstPlayerController())
            {
                if (const ADGDefender* Defender = Cast<ADGDefender>(Controller->GetPawn()))
                {
                    Weapon = Defender->Weapon;
                }
            }
            break;
        }
    }
    if (!TestNotNull(TEXT("Defense weapon"), Weapon))
    {
        return false;
    }

    TArray<int32> Expected = Weapon->GetLoadedRounds();
    if (!TestTrue(TEXT("Initial magazine holds one to six rounds"), Expected.Num() >= 1 && Expected.Num() <= 6))
    {
        return false;
    }
    Expected.RemoveAt(0);
    ADGDefender* Defender = CastChecked<ADGDefender>(Weapon->GetOwner());
    FMinimalViewInfo BeforeShot;
    Defender->CalcCamera(0.f, BeforeShot);
    Weapon->Fire();
    FMinimalViewInfo AfterShot;
    Defender->CalcCamera(0.f, AfterShot);
    const float ConfiguredPitch = FMath::Clamp(GetDefault<UDGSettings>()->RecoilPitch, 0.f, 8.f);
    const double ExpectedPitch = FMath::Min(89.9, BeforeShot.Rotation.Pitch + ConfiguredPitch);
    TestTrue(TEXT("A shot applies the configured upward camera recoil"),
        FMath::IsNearlyEqual(AfterShot.Rotation.Pitch, ExpectedPitch, 0.01));
    TestTrue(TEXT("Firing consumes exactly the first round and preserves the remaining order"),
        Weapon->GetLoadedRounds() == Expected);
    Weapon->Reload();
    TestTrue(TEXT("Manual reload starts"), Weapon->IsReloading());
    const TWeakObjectPtr<UDGWeapon> CurrentWeapon(Weapon);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, CurrentWeapon, BeforeShot, AfterShot]()
    {
        UDGWeapon* Reloaded = CurrentWeapon.Get();
        if (!TestNotNull(TEXT("Reloaded weapon"), Reloaded))
        {
            return;
        }
        TestFalse(TEXT("Reload completed"), Reloaded->IsReloading());
        FMinimalViewInfo Recovered;
        CastChecked<ADGDefender>(Reloaded->GetOwner())->CalcCamera(0.f, Recovered);
        const float RecoverySpeed = FMath::Max(0.1f, GetDefault<UDGSettings>()->RecoilRecoverySpeed);
        const UDGSettings& Rules = *GetDefault<UDGSettings>();
        if (RecoverySpeed >= 8.f && Rules.RecoilPitch > 0.f && Rules.RecoilDriftFraction > 0.f)
        {
            TestTrue(TEXT("Camera partly recovers but retains a small aim offset"),
                Recovered.Rotation.Pitch > BeforeShot.Rotation.Pitch
                && Recovered.Rotation.Pitch < AfterShot.Rotation.Pitch);
        }
        const int32 Capacity = Reloaded->GetMagazineCapacity();
        TestTrue(TEXT("Reload rolls a one-to-six-round capacity"), Capacity >= 1 && Capacity <= 6);
        TestEqual(TEXT("Each slot gets one die"), Reloaded->GetLoadedRounds().Num(), Capacity);
        for (const int32 Round : Reloaded->GetLoadedRounds())
        {
            TestTrue(TEXT("Every round is a d6 face"), Round >= 1 && Round <= 6);
        }
    }, FMath::Max(0.05f, GetDefault<UDGSettings>()->ReloadTime) + 0.75f));
    return true;
}

#endif
