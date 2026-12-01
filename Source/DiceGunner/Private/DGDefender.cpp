#include "DGDefense.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DGCombat.h"
#include "DGStory.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ADGDefender::ADGDefender()
{
    PrimaryActorTick.bCanEverTick = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->SetRelativeLocation(FVector(0, 0, 65));
    Camera->bUsePawnControlRotation = true;
    Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
    Camera->PostProcessSettings.AutoExposureBias = -1.5f;
    GunMount = CreateDefaultSubobject<USceneComponent>(TEXT("GunMount"));
    GunMount->SetupAttachment(Camera);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMeshComponent* Receiver = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Receiver"));
    Receiver->SetupAttachment(GunMount);
    Receiver->SetStaticMesh(Box.Object);
    Receiver->SetRelativeLocation(FVector(43, 21, -21));
    Receiver->SetRelativeScale3D(FVector(0.31, 0.09, 0.075));
    Receiver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Receiver->SetCastShadow(false);
    UStaticMeshComponent* Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
    Barrel->SetupAttachment(GunMount);
    Barrel->SetStaticMesh(Box.Object);
    Barrel->SetRelativeLocation(FVector(66, 21, -20));
    Barrel->SetRelativeScale3D(FVector(0.22, 0.036, 0.034));
    Barrel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Barrel->SetCastShadow(false);
    Weapon = CreateDefaultSubobject<UDGWeapon>(TEXT("Weapon"));
    Progression = CreateDefaultSubobject<UDGProgression>(TEXT("Progression"));
    GetCharacterMovement()->MaxWalkSpeed = 430.f;
    GetCharacterMovement()->bCanWalkOffLedges = false;
}

void ADGDefender::BeginPlay()
{
    Super::BeginPlay();
    UnscopedFOV = Camera->FieldOfView;
    GetCharacterMovement()->SetDefaultMovementMode();
}

void ADGDefender::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float AimFOV = Weapon->GetScopeFOV();
    const float TargetFOV = bAiming ? FMath::Clamp(AimFOV, 10.f, UnscopedFOV) : UnscopedFOV;
    if (!FMath::IsNearlyEqual(Camera->FieldOfView, TargetFOV))
    {
        Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaSeconds, 18.f));
    }
    if (RecoilOffset > 0.f)
    {
        const float Recovery = FMath::Max(0.1f, GetDefault<UDGSettings>()->RecoilRecoverySpeed);
        RecoilOffset = FMath::FInterpTo(RecoilOffset, 0.f, DeltaSeconds, Recovery);
        GunMount->SetRelativeLocation(FVector(-2.f * RecoilOffset, 0, 0));
    }
}

void ADGDefender::CalcCamera(float DeltaSeconds, FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaSeconds, OutResult);
    OutResult.Rotation.Pitch = FMath::Clamp(OutResult.Rotation.Pitch + RecoilOffset, -89.9, 89.9);
}

void ADGDefender::ApplyShotRecoil()
{
    const UDGSettings& Rules = *GetDefault<UDGSettings>();
    const float Scale = FMath::Max(0.f, Rules.GetWeaponFamily(Weapon->GetFamily()).RecoilScale);
    const float Pitch = FMath::Clamp(Rules.RecoilPitch, 0.f, 8.f) * Scale;
    const float Drift = Pitch * FMath::Clamp(Rules.RecoilDriftFraction, 0.f, 0.5f);
    float SettledPitch = 0.f;
    if (AController* AimController = GetController(); AimController && Drift > 0.f)
    {
        FRotator Aim = AimController->GetControlRotation();
        const double Before = FRotator::NormalizeAxis(Aim.Pitch);
        Aim.Pitch = FMath::Clamp(Before + Drift * FMath::FRandRange(0.55f, 1.25f), -89.5, 89.5);
        Aim.Yaw = FRotator::NormalizeAxis(Aim.Yaw + Drift * FMath::FRandRange(-0.8f, 0.8f));
        SettledPitch = FMath::Max(0.0, Aim.Pitch - Before);
        AimController->SetControlRotation(Aim);
    }
    RecoilOffset = FMath::Min(18.f, RecoilOffset + Pitch - SettledPitch);
    GunMount->SetRelativeLocation(FVector(-2.f * RecoilOffset, 0, 0));
}

void ADGDefender::EnterPhase(FVector Location, FRotator View, bool bDay)
{
    Weapon->Stop();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocationAndRotation(Location, FRotator(0, View.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    GetCharacterMovement()->SetDefaultMovementMode();
    GetController()->SetControlRotation(View);
    RecoilOffset = 0.f;
    bAiming = false;
    Camera->SetFieldOfView(UnscopedFOV);
    Camera->PostProcessSettings.bOverride_AutoExposureBias = !bDay;
    GunMount->SetRelativeLocation(FVector::ZeroVector);
    GunMount->SetVisibility(!bDay, true);
}

void ADGDefender::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis(TEXT("DGForward"), this, &ADGDefender::MoveForward);
    Input->BindAxis(TEXT("DGRight"), this, &ADGDefender::MoveRight);
    Input->BindAxis(TEXT("DGYaw"), this, &ADGDefender::LookYaw);
    Input->BindAxis(TEXT("DGPitch"), this, &ADGDefender::LookPitch);
    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ADGDefender::Fire).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ADGDefender::StopFire).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ADGDefender::StartAim);
    Input->BindKey(EKeys::RightMouseButton, IE_Released, this, &ADGDefender::StopAim).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::R, IE_Pressed, this, &ADGDefender::Reload);
    Input->BindKey(EKeys::One, IE_Pressed, this, &ADGDefender::ChooseOne).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::Two, IE_Pressed, this, &ADGDefender::ChooseTwo).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::Three, IE_Pressed, this, &ADGDefender::ChooseThree).bExecuteWhenPaused = true;
    const auto BindDialDigit = [this, Input](const FKey& Key, int32 Digit)
    {
        FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ADGDefender::EnterCommunicatorDigit, Digit);
        Input->KeyBindings.Add(MoveTemp(Binding));
    };
    const FKey TopDigits[] = {EKeys::Zero, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
    const int32 TopValues[] = {0, 4, 5, 6, 7, 8, 9};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TopDigits); ++Index)
    {
        BindDialDigit(TopDigits[Index], TopValues[Index]);
    }
    const FKey PadDigits[] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
        EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
    for (int32 Digit = 0; Digit < UE_ARRAY_COUNT(PadDigits); ++Digit)
    {
        BindDialDigit(PadDigits[Digit], Digit);
    }
    Input->BindKey(EKeys::BackSpace, IE_Pressed, this, &ADGDefender::EraseCommunicatorDigit);
    Input->BindKey(EKeys::E, IE_Pressed, this, &ADGDefender::Interact);
    Input->BindKey(EKeys::Q, IE_Pressed, this, &ADGDefender::PreviousWorkshopPage);
    Input->BindKey(EKeys::F, IE_Pressed, this, &ADGDefender::NextWorkshopPage);
    Input->BindKey(EKeys::Enter, IE_Pressed, this, &ADGDefender::Restart);
    Input->BindKey(EKeys::Escape, IE_Pressed, this, &ADGDefender::TogglePauseMenu).bExecuteWhenPaused = true;
}

void ADGDefender::TogglePauseMenu()
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        StopFire();
        StopAim();
        Mode->TogglePauseMenu();
    }
}

void ADGDefender::MoveForward(float Value)
{
    AddMovementInput(FRotator(0, GetControlRotation().Yaw, 0).Vector(), Value);
}

void ADGDefender::LookYaw(float Value)
{
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    AddControllerYawInput(Value * (Mode ? Mode->GetLookScale(false) : 1.f));
}

void ADGDefender::LookPitch(float Value)
{
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    AddControllerPitchInput(Value * (Mode ? Mode->GetLookScale(true) : 1.f));
}

void ADGDefender::MoveRight(float Value)
{
    AddMovementInput(FRotationMatrix(FRotator(0, GetControlRotation().Yaw, 0)).GetUnitAxis(EAxis::Y), Value);
}

void ADGDefender::Fire()
{
    if (!Progression->GetOffers().IsEmpty())
    {
        APlayerController* Player = GetController<APlayerController>();
        if (ADGDefenseHUD* HUD = Player ? Cast<ADGDefenseHUD>(Player->GetHUD()) : nullptr)
        {
            Progression->Choose(HUD->GetAccessoryAtCursor());
        }
        return;
    }
    if (UGameplayStatics::IsGamePaused(this))
    {
        return;
    }
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>(); Mode && Mode->IsWorkshopOpen())
    {
        APlayerController* Player = GetController<APlayerController>();
        if (ADGDefenseHUD* HUD = Player ? Cast<ADGDefenseHUD>(Player->GetHUD()) : nullptr)
        {
            HUD->ClickWorkshop(*Mode, *this);
        }
        return;
    }
    Weapon->StartFire();
}

void ADGDefender::StopFire()
{
    Weapon->EndFire();
}

void ADGDefender::Reload()
{
    Weapon->Reload();
}

void ADGDefender::StartAim()
{
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (Mode && !Mode->IsDay() && !Mode->bDefeated && Weapon->GetScopeFOV() > 0.f)
    {
        bAiming = true;
        GunMount->SetVisibility(false, true);
    }
}

void ADGDefender::PreviousWorkshopPage()
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        Mode->BrowseWorkshop(*this, -1);
    }
}

void ADGDefender::NextWorkshopPage()
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        Mode->BrowseWorkshop(*this, 1);
    }
}

void ADGDefender::StopAim()
{
    bAiming = false;
    if (const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        GunMount->SetVisibility(!Mode->IsDay(), true);
    }
}

void ADGDefender::Interact()
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        Mode->Interact(*this);
    }
}

void ADGDefender::ChooseOne()
{
    ChooseSlot(0);
}

void ADGDefender::ChooseTwo()
{
    ChooseSlot(1);
}

void ADGDefender::ChooseThree()
{
    ChooseSlot(2);
}

void ADGDefender::ChooseSlot(int32 Slot)
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>())
    {
        if (Mode->IsDay())
        {
            if (Mode->GetStory().IsDialOpen())
            {
                Mode->GetStory().EnterDialDigit(Slot + 1);
                return;
            }
            if (!Mode->ChooseStoryOption(Slot))
            {
                Mode->SelectWorkshopItem(*this, Slot);
            }
        }
        else
        {
            Progression->Choose(Slot);
        }
    }
}

void ADGDefender::EnterCommunicatorDigit(int32 Digit)
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>(); Mode && Mode->IsDay())
    {
        Mode->GetStory().EnterDialDigit(Digit);
    }
}

void ADGDefender::EraseCommunicatorDigit()
{
    if (ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>(); Mode && Mode->IsDay())
    {
        Mode->GetStory().EraseDialDigit();
    }
}

void ADGDefender::Restart()
{
    const ADGDefenseMode* Mode = GetWorld()->GetAuthGameMode<ADGDefenseMode>();
    if (Mode && Mode->IsDay() && Mode->GetStory().IsDialOpen())
    {
        if (Mode->GetDayStation(*this) == EDGDayStation::Communicator)
        {
            Mode->GetStory().SubmitDial();
        }
        else
        {
            Mode->GetStory().CloseDial();
        }
        return;
    }
    if (Mode && (Mode->bDefeated || Mode->GetStory().IsEndingFinished()))
    {
        UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
    }
}
