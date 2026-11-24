#include "DGDefense.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDGMovementTest, "DiceGunner.Movement.WASD",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDGMovementTest::RunTest(const FString& Parameters)
{
    APlayerController* Controller = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (World && World->IsGameWorld() && World->GetAuthGameMode<ADGDefenseMode>())
        {
            Controller = World->GetFirstPlayerController();
            break;
        }
    }
    if (!TestNotNull(TEXT("Defense player controller"), Controller)
        || !TestNotNull(TEXT("Defense pawn"), Cast<ADGDefender>(Controller->GetPawn())))
    {
        return false;
    }

    const TWeakObjectPtr<APlayerController> Player(Controller);
    const FVector Start = Controller->GetPawn()->GetActorLocation();
    const FVector Right = FRotationMatrix(FRotator(0, Controller->GetControlRotation().Yaw, 0)).GetUnitAxis(EAxis::Y);
    Controller->InputKey(FInputKeyParams(EKeys::D, IE_Pressed, 1.0));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Start, Right]()
    {
        if (APlayerController* Current = Player.Get())
        {
            const ADGDefender* Defender = CastChecked<ADGDefender>(Current->GetPawn());
            const UCharacterMovementComponent* Movement = Defender->GetCharacterMovement();
            AddInfo(FString::Printf(TEXT("Key=%d Ignore=%d Mode=%d Floor=%d Input=%s Velocity=%s"),
                Current->IsInputKeyDown(EKeys::D), Current->IsMoveInputIgnored(), int32(Movement->MovementMode),
                Movement->CurrentFloor.IsWalkableFloor(), *Defender->GetLastMovementInputVector().ToString(),
                *Defender->GetVelocity().ToString()));
            Current->InputKey(FInputKeyParams(EKeys::D, IE_Released, 0.0));
            const FVector End = Current->GetPawn()->GetActorLocation();
            TestTrue(FString::Printf(TEXT("D moves along the railing from %s to %s"), *Start.ToString(), *End.ToString()),
                FVector::DotProduct(End - Start, Right) > 15.0);
        }
        else
        {
            AddError(TEXT("Defense player was destroyed while moving"));
        }
    }, 0.35f));
    return true;
}

#endif
