
#include "Combat/CT_DodgeComponent.h"

#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"

#include "GameFramework/Controller.h"
#include "Math/RotationMatrix.h"




UCT_DodgeComponent::UCT_DodgeComponent()
{

    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

}

bool UCT_DodgeComponent::CanDodge() const
{
    return DodgePhase == ECT_DodgePhase::Ready;
}

bool UCT_DodgeComponent::IsInvulnerable() const
{
    return DodgePhase == ECT_DodgePhase::Evasion;
}

void UCT_DodgeComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(DodgePhaseTimerHandle);
    }

    SetWalkingInputBlocked(false);
    SetComponentTickEnabled(false);

    Super::EndPlay(EndPlayReason);
}

bool UCT_DodgeComponent::TryDodge(FVector2D MovementInput)
{
    if (!CanDodge())
    {
        return false;
    }

    UWorld* World = GetWorld();

    if (!World)
    {
        return false;
    }

    if (!CaptureDodgeDirection(MovementInput))
    {
        return false;
    }

    DodgePhase = ECT_DodgePhase::Startup;

    SetWalkingInputBlocked(true);

    World->GetTimerManager().SetTimer(
        DodgePhaseTimerHandle,
        this,
        &UCT_DodgeComponent::BeginEvasion,
        FMath::Max(0.01f, StartupDuration),
        false
    );

    return true;
}

void UCT_DodgeComponent::BeginEvasion()
{
    if (DodgePhase != ECT_DodgePhase::Startup)
    {
        return;
    }

    DodgePhase = ECT_DodgePhase::Evasion;

    DodgeDistanceTravelled = 0.0f;
    SetComponentTickEnabled(true);

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            DodgePhaseTimerHandle,
            this,
            &UCT_DodgeComponent::BeginRecovery,
            FMath::Max(0.01f, EvasionDuration),
            false
        );
    }
}

void UCT_DodgeComponent::BeginRecovery()
{
    if (DodgePhase != ECT_DodgePhase::Evasion)
    {
        return;
    }

    DodgePhase = ECT_DodgePhase::Recovery;

    SetComponentTickEnabled(false);

    SetWalkingInputBlocked(false);

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            DodgePhaseTimerHandle,
            this,
            &UCT_DodgeComponent::BeginCooldown,
            FMath::Max(0.01f, RecoveryDuration),
            false
        );
    }
}

void UCT_DodgeComponent::BeginCooldown()
{
    if (DodgePhase != ECT_DodgePhase::Recovery)
    {
        return;
    }

    DodgePhase = ECT_DodgePhase::Cooldown;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            DodgePhaseTimerHandle,
            this,
            &UCT_DodgeComponent::FinishCooldown,
            FMath::Max(0.01f, DodgeCooldown),
            false
        );
    }
}

void UCT_DodgeComponent::FinishCooldown()
{
    if (DodgePhase != ECT_DodgePhase::Cooldown)
    {
        return;
    }

    DodgePhase = ECT_DodgePhase::Ready;
}


bool UCT_DodgeComponent::CaptureDodgeDirection(
    const FVector2D& MovementInput)
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());

    if (!IsValid(Character))
    {
        return false;
    }

    FVector Direction = FVector::ZeroVector;

    if (!MovementInput.IsNearlyZero())
    {
        const AController* Controller = Character->GetController();

        if (!IsValid(Controller))
        {
            return false;
        }

        const FRotator YawRotation(
            0.0f,
            Controller->GetControlRotation().Yaw,
            0.0f
        );

        const FVector ForwardDirection =
            FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

        const FVector RightDirection =
            FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

        Direction =
            ForwardDirection * MovementInput.Y +
            RightDirection * MovementInput.X;
    }
    else
    {
        Direction = Character->GetActorForwardVector();
    }

    Direction.Z = 0.0f;
    DodgeDirection = Direction.GetSafeNormal();

    return !DodgeDirection.IsNearlyZero();
}


void UCT_DodgeComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (DodgePhase == ECT_DodgePhase::Evasion)
    {
        UpdateDodgeMovement(DeltaTime);
    }
}

void UCT_DodgeComponent::UpdateDodgeMovement(float DeltaTime)
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());

    if (!IsValid(Character))
    {
        return;
    }

    UCharacterMovementComponent* Movement =
        Character->GetCharacterMovement();

    if (!IsValid(Movement))
    {
        return;
    }

    const float DodgeSpeed =
        DodgeDistance / FMath::Max(0.01f, EvasionDuration);

    const float RemainingDistance =
        DodgeDistance - DodgeDistanceTravelled;

    if (RemainingDistance <= 0.0f)
    {
        return;
    }

    const float StepDistance = FMath::Min(
        DodgeSpeed * DeltaTime,
        RemainingDistance
    );

    const FVector MovementDelta =
        DodgeDirection * StepDistance;


    const FVector LocationBeforeMove = Character->GetActorLocation();

    FHitResult Hit;

    Movement->SafeMoveUpdatedComponent(
        MovementDelta,
        Character->GetActorRotation(),
        true,
        Hit
    );

    const FVector LocationAfterMove = Character->GetActorLocation();

    DodgeDistanceTravelled += FVector::Dist2D(
        LocationBeforeMove,
        LocationAfterMove
    );

}

void UCT_DodgeComponent::SetWalkingInputBlocked(bool bBlocked)
{
    ACharacter* Character = Cast<ACharacter>(GetOwner());

    if (!IsValid(Character))
    {
        return;
    }

    AController* Controller = Character->GetController();

    if (!IsValid(Controller))
    {
        return;
    }

    if (bBlocked == bWalkingInputBlocked)
    {
        return;
    }

    Controller->SetIgnoreMoveInput(bBlocked);
    bWalkingInputBlocked = bBlocked;
}
