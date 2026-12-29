
#include "Combat/CT_CombatActionComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"

UCT_CombatActionComponent::UCT_CombatActionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}


bool UCT_CombatActionComponent::RequestLightAttack()
{
    UWorld* World = GetWorld();

    if (CurrentPhase != ECT_CombatActionPhase::Ready || !World)
    {
        return false;
    }

    const uint64 ThisGeneration = ++ActionGeneration;

    SetPhase(ECT_CombatActionPhase::Startup);

    // A phase-change listener may have interrupted or
    // replaced this action during the broadcast.
    if (ActionGeneration != ThisGeneration ||
        CurrentPhase != ECT_CombatActionPhase::Startup)
    {
        return true;
    }

    World->GetTimerManager().SetTimer(
        PhaseTimerHandle,
        this,
        &UCT_CombatActionComponent::EnterActive,
        FMath::Max(StartupDuration, 0.001f),
        false
    );

    return true;
}


void UCT_CombatActionComponent::SetPhase(
    ECT_CombatActionPhase NewPhase)
{
    if (CurrentPhase == NewPhase)
    {
        return;
    }

    const ECT_CombatActionPhase OldPhase = CurrentPhase;
    CurrentPhase = NewPhase;

    OnPhaseChanged.Broadcast(OldPhase, NewPhase);

    UE_LOG(LogTemp, Display,
        TEXT("[CombatAction] %s: %s -> %s"),
        *GetNameSafe(GetOwner()),
        *UEnum::GetValueAsString(OldPhase),
        *UEnum::GetValueAsString(NewPhase));
}


void UCT_CombatActionComponent::EnterActive()
{
    if (CurrentPhase != ECT_CombatActionPhase::Startup)
    {
        return;
    }

    const uint64 ThisGeneration = ActionGeneration;

    SetPhase(ECT_CombatActionPhase::Active);

    if (ActionGeneration != ThisGeneration ||
        CurrentPhase != ECT_CombatActionPhase::Active)
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            PhaseTimerHandle,
            this,
            &UCT_CombatActionComponent::EnterRecovery,
            FMath::Max(ActiveDuration, 0.001f),
            false
        );
    }
}

void UCT_CombatActionComponent::EnterRecovery()
{
    if (CurrentPhase != ECT_CombatActionPhase::Active)
    {
        return;
    }

    const uint64 ThisGeneration = ActionGeneration;

    SetPhase(ECT_CombatActionPhase::Recovery);

    if (ActionGeneration != ThisGeneration ||
        CurrentPhase != ECT_CombatActionPhase::Recovery)
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            PhaseTimerHandle,
            this,
            &UCT_CombatActionComponent::FinishAction,
            FMath::Max(RecoveryDuration, 0.001f),
            false
        );
    }
}



void UCT_CombatActionComponent::FinishAction()
{
    if (CurrentPhase != ECT_CombatActionPhase::Recovery)
    {
        return;
    }

    SetPhase(ECT_CombatActionPhase::Ready);
}


void UCT_CombatActionComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PhaseTimerHandle);
    }

    Super::EndPlay(EndPlayReason);
}


bool UCT_CombatActionComponent::InterruptCurrentAction()
{
    if (CurrentPhase == ECT_CombatActionPhase::Ready)
    {
        return false;
    }

    ++ActionGeneration;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PhaseTimerHandle);
    }

    SetPhase(ECT_CombatActionPhase::Ready);

    UE_LOG(LogTemp, Display,
        TEXT("[CombatAction] Action interrupted on %s"),
        *GetNameSafe(GetOwner()));

    return true;
}

