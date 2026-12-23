// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/CT_InteractionSubsystem.h"
#include "Interaction/CT_InteractionRegistry.h"
#include "Interaction/CT_InteractableInterface.h"
#include "Interaction/CT_InteractableComponent.h"




void UCT_InteractionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Registry = NewObject<UCT_InteractionRegistry>(this);

	UE_LOG(LogTemp, Log, TEXT("Interaction Subsystem Initialized."))
}


void UCT_InteractionSubsystem::Deinitialize()
{
    // Stop world-owned focus updates before subsystem teardown.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FocusUpdateTimer);
    }

    FocusUpdateTimer.Invalidate();

    // Release references to the previous gameplay world.
    InteractionPawn = nullptr;
    FocusedInteraction = nullptr;

    bCanInteract = false;
    CurrentInteractionPrompt = FText::GetEmpty();
    CurrentInteractionPriority = 0;

    Registry = nullptr;

    Super::Deinitialize();
}


UCT_InteractionRegistry* UCT_InteractionSubsystem::GetRegistry() const
{
	return Registry;
}

UCT_InteractableComponent*
UCT_InteractionSubsystem::FindBestInteractable(APawn* PlayerPawn) const
{

    //V2 Add Radius - Distance > Interaction Radius? -> Skip
    //V3 Add Facing - Distance + View Angle
    //V4 Add Priority - Distance + Angle + Priority
    //V5 Add Trace Bonus - Distance + Angle + Priority + Trace Hit
    


    if (!PlayerPawn || !Registry)
    {
        return nullptr;
    }

    Registry->CleanupInvalidInteractables();

    UCT_InteractableComponent* Best = nullptr;
    float BestDistance = TNumericLimits<float>::Max();

    for (const TWeakObjectPtr<UCT_InteractableComponent>& Entry :
        Registry->GetInteractables())
    {
        UCT_InteractableComponent* Interactable = Entry.Get();

        if (!Interactable)
        {
            continue;
        }

        if (!Interactable->IsInteractionEnabled())
        {
            continue;
        }

        const float Distance =
            FVector::Distance(
                PlayerPawn->GetActorLocation(),
                Interactable->GetInteractionLocation());

        if (Distance > Interactable->GetInteractionRadius())
        {
            continue;
        }

        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            Best = Interactable;
        }
    }

    return Best;
}

UCT_InteractableComponent*
UCT_InteractionSubsystem::GetFocusedInteraction() const
{
    return FocusedInteraction;
}



void UCT_InteractionSubsystem::SetInteractionPawn(APawn* NewPawn)
{
    // Re-registering the same pawn does not require a reset.


    if (NewPawn != nullptr &&
        IsValid(NewPawn) &&
        InteractionPawn.Get() == NewPawn)
    {
        return;
    }



    UCT_InteractableComponent* OldFocus =
        FocusedInteraction;

    const FText PreviousPrompt =
        CurrentInteractionPrompt;

    const bool bPreviouslyCanInteract =
        bCanInteract;

    // Clear state belonging to the previous pawn.
    FocusedInteraction = nullptr;
    bCanInteract = false;
    CurrentInteractionPrompt = FText::GetEmpty();
    CurrentInteractionPriority = 0;

    InteractionPawn = NewPawn;

    // Notify focus listeners only when focus actually changed.
    if (OldFocus != nullptr)
    {
        OnFocusedInteractableChanged.Broadcast(
            OldFocus,
            nullptr);
    }

    const bool bPromptChanged =
        !CurrentInteractionPrompt.EqualTo(PreviousPrompt);

    const bool bAvailabilityChanged =
        bCanInteract != bPreviouslyCanInteract;

    if (bPromptChanged || bAvailabilityChanged)
    {
        OnInteractionPresentationChanged.Broadcast();
    }

    if (UWorld* World = GetWorld())
    {
        FTimerManager& TimerManager =
            World->GetTimerManager();

        // Stop any timer associated with the previous pawn.
        TimerManager.ClearTimer(FocusUpdateTimer);

        if (IsValid(NewPawn))
        {
            TimerManager.SetTimer(
                FocusUpdateTimer,
                this,
                &UCT_InteractionSubsystem::UpdateFocusedInteraction,
                0.1f,
                true);

            // Establish focus without waiting for the first tick.
            if (!bInteractionSuppressed)
            {
                UpdateFocusedInteraction();
            }
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("Interaction Pawn Set: %s"),
        *GetNameSafe(NewPawn));
}



void UCT_InteractionSubsystem::ClearInteractionPawn()
{
    SetInteractionPawn(nullptr);
}



void UCT_InteractionSubsystem::UpdateFocusedInteraction()
{

    if (bInteractionSuppressed)
    {
        return;
    }


    if (!IsValid(InteractionPawn.Get()))
    {
        SetInteractionPawn(nullptr);
        return;
    }

    APawn* CurrentPawn = InteractionPawn.Get();

    const FText PreviousPrompt = CurrentInteractionPrompt;
    const bool bPreviouslyCanInteract = bCanInteract;


    UCT_InteractableComponent* NewFocus =
        FindBestInteractable(CurrentPawn);
  

    UCT_InteractableComponent* OldFocus = FocusedInteraction;

    FocusedInteraction = NewFocus;

    bCanInteract = false;
    CurrentInteractionPrompt = FText::GetEmpty();

    CurrentInteractionPriority = 0;

    if (FocusedInteraction)
    {
        AActor* Owner = FocusedInteraction->GetOwner();

        if (Owner &&
            Owner->Implements<UCT_InteractableInterface>())
        {
            FText FailReason;

            bCanInteract =
                ICT_InteractableInterface::Execute_CanInteract(
                    Owner,
                    CurrentPawn,
                    FailReason);

            CurrentInteractionPrompt =
                ICT_InteractableInterface::Execute_GetInteractionPrompt(
                    Owner,
                    CurrentPawn);

            CurrentInteractionPriority =
                ICT_InteractableInterface::Execute_GetInteractionPriority(
                    Owner,
                    CurrentPawn);
        }
    }
    if (NewFocus != OldFocus)
    {

        UE_LOG(LogTemp, Log,
            TEXT("Focus Changed: %s -> %s"),
            *GetNameSafe(OldFocus ? OldFocus->GetOwner() : nullptr),
            *GetNameSafe(NewFocus ? NewFocus->GetOwner() : nullptr));

        OnFocusedInteractableChanged.Broadcast(
            OldFocus,
            NewFocus);

        UE_LOG(LogTemp, Warning, TEXT("Broadcasting Focus Changed"));
    }

    const bool bPromptChanged =
        !CurrentInteractionPrompt.EqualTo(PreviousPrompt);

    const bool bAvailabilityChanged =
        bCanInteract != bPreviouslyCanInteract;

    if (bPromptChanged || bAvailabilityChanged)
    {
        OnInteractionPresentationChanged.Broadcast();
    }

}

bool UCT_InteractionSubsystem::TryInteract()
{

    if (bInteractionSuppressed)
    {
        return false;
    }

    if (!FocusedInteraction)
    {
        return false;
    }

    if (!InteractionPawn.IsValid())
    {
        return false;
    }

    if (!bCanInteract)
    {
        return false;
    }

    FocusedInteraction->ExecuteInteraction(
        InteractionPawn.Get());

    return true;
}


void UCT_InteractionSubsystem::SetInteractionSuppressed(
    bool bSuppressed)
{
    bLegacyInteractionSuppressed = bSuppressed;

    RefreshInteractionSuppression();
}




int32 UCT_InteractionSubsystem::AcquireInteractionSuppression()
{
    constexpr int32 MaxHandle = MAX_int32;

    // Find an unused positive handle without signed overflow.
    const int32 StartHandle = NextSuppressionHandle;

    do
    {
        const int32 Candidate = NextSuppressionHandle;

        // Wrap explicitly before incrementing beyond INT32_MAX.
        NextSuppressionHandle =
            (NextSuppressionHandle == MaxHandle)
            ? 1
            : NextSuppressionHandle + 1;

        if (!ActiveSuppressionHandles.Contains(Candidate))
        {
            ActiveSuppressionHandles.Add(Candidate);

            RefreshInteractionSuppression();

            return Candidate;
        }

    } while (NextSuppressionHandle != StartHandle);

    UE_LOG(LogTemp, Error,
        TEXT("Interaction suppression handle allocation failed: "
            "no available handles."));

    return INDEX_NONE;
}


void UCT_InteractionSubsystem::ReleaseInteractionSuppression(
    int32 Handle)
{
    if (Handle == INDEX_NONE)
    {
        return;
    }


    const int32 Removed =
        ActiveSuppressionHandles.Remove(Handle);

    UE_LOG(LogTemp, Warning,
        TEXT("SUPPRESSION RELEASE: Handle=%d Removed=%d Active=%d"),
        Handle,
        Removed,
        ActiveSuppressionHandles.Num());

    if (Removed > 0)
    {
        RefreshInteractionSuppression();
    }

}



void UCT_InteractionSubsystem::RefreshInteractionSuppression()
{
    const bool bShouldSuppress =
        bLegacyInteractionSuppressed ||
        ActiveSuppressionHandles.Num() > 0;

    if (bInteractionSuppressed == bShouldSuppress)
    {
        return;
    }

    bInteractionSuppressed = bShouldSuppress;

    if (bInteractionSuppressed)
    {
        UCT_InteractableComponent* OldFocus =
            FocusedInteraction;

        const FText PreviousPrompt =
            CurrentInteractionPrompt;

        const bool bPreviouslyCanInteract =
            bCanInteract;

        FocusedInteraction = nullptr;
        bCanInteract = false;
        CurrentInteractionPrompt = FText::GetEmpty();
        CurrentInteractionPriority = 0;

        // Preserve existing focus-change behavior.
        OnFocusedInteractableChanged.Broadcast(
            OldFocus,
            nullptr);

        const bool bPromptChanged =
            !CurrentInteractionPrompt.EqualTo(PreviousPrompt);

        const bool bAvailabilityChanged =
            bCanInteract != bPreviouslyCanInteract;

        if (bPromptChanged || bAvailabilityChanged)
        {
            OnInteractionPresentationChanged.Broadcast();
        }
    }
    else
    {
        UpdateFocusedInteraction();

        // Ensure presentation listeners refresh after suppression ends.
        OnInteractionPresentationChanged.Broadcast();
    }
}
