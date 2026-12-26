
#include "Combat/Recovery/CT_RecoveryComponent.h"

#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"
#include "Combat/Recovery/CT_RecoverySourceComponent.h"

UCT_RecoveryComponent::UCT_RecoveryComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCT_RecoveryComponent::BeginPlay()
{
    Super::BeginPlay();
}


void UCT_RecoveryComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    UnbindRecoverySource();
    RecoverySource = nullptr;

    Super::EndPlay(EndPlayReason);
}

void UCT_RecoveryComponent::UnbindRecoverySource()
{
    if (IsValid(RecoverySource.Get()))
    {
        RecoverySource->OnSourceInvalidated.RemoveDynamic(
            this,
            &UCT_RecoveryComponent::HandleRecoverySourceInvalidated
        );
    }
}

bool UCT_RecoveryComponent::AssignRecoverySource(
    UCT_RecoverySourceComponent* NewSource
)
{
    if (NewSource && !IsValid(NewSource))
    {
        return false;
    }

    if (RecoverySource.Get() == NewSource)
    {
        return true;
    }

    // Do not allow source swapping during an active attempt.
    if (Phase == ECT_RecoveryPhase::Recovering ||
        Phase == ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    UnbindRecoverySource();
    RecoverySource = NewSource;
    bHasAssignedSourceDependency = (NewSource != nullptr);

    if (IsValid(RecoverySource.Get()))
    {
        RecoverySource->OnSourceInvalidated.AddUniqueDynamic(
            this,
            &UCT_RecoveryComponent::HandleRecoverySourceInvalidated
        );
    }

    return true;
}


bool UCT_RecoveryComponent::CanBeginRecoveryFromSource() const
{
    if (!bHasAssignedSourceDependency)
    {
        return true;
    }

    return IsValid(RecoverySource.Get()) &&
        RecoverySource->IsSourceValid();
}



void UCT_RecoveryComponent::HandleRecoverySourceInvalidated()
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    if (!bAttemptHasSource ||
        AttemptSourceMode != ECT_RecoverySourceMode::Sustaining)
    {
        return;
    }

    if (!IsActiveSustainingSourceValid())
    {
        UE_LOG(LogTemp, Log,
            TEXT("Recovery: Active sustaining source lost on %s"),
            *GetNameSafe(GetOwner()));

        FinalizeInterrupted();
    }
}



bool UCT_RecoveryComponent::IsConfigValid() const
{
    return Config.MaxOpportunities > 0
        && FMath::IsFinite(Config.DurationSeconds)
        && Config.DurationSeconds > 0.0f
        && FMath::IsFinite(Config.DisruptionThreshold)
        && Config.DisruptionThreshold > 0.0f
        && FMath::IsFinite(Config.HealthRestoration)
        && Config.HealthRestoration >= 0.0f;
}

double UCT_RecoveryComponent::GetRecoveryTime() const
{
    if (TestClock)
    {
        return TestClock();
    }

    const UWorld* World = GetWorld();

    return World ? static_cast<double>(
        World->GetTimeSeconds()
        ) : 0.0;
}

void UCT_RecoveryComponent::SetTestClock(
    TFunction<double()> InClock)
{
    TestClock = MoveTemp(InClock);
}

void UCT_RecoveryComponent::ClearTestClock()
{
    TestClock = TFunction<double()>();
}

void UCT_RecoveryComponent::ChangePhase(
    ECT_RecoveryPhase NewPhase)
{
    if (Phase == NewPhase)
    {
        return;
    }

    Phase = NewPhase;
    OnPhaseChanged.Broadcast(Phase);
}

bool UCT_RecoveryComponent::InitializeIncapacitated()
{
    if (Phase != ECT_RecoveryPhase::Inactive)
    {
        return false;
    }

    if (!IsConfigValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Recovery: Invalid configuration on %s"),
            *GetNameSafe(GetOwner()));

        return false;
    }

    RemainingOpportunities = Config.MaxOpportunities;
    Disruption = 0.0f;
    AttemptId = 0;
    RecoveryDeadline = 0.0;

    ChangePhase(ECT_RecoveryPhase::Incapacitated);

    return true;
}

bool UCT_RecoveryComponent::BeginRecovery()
{
    if (Phase != ECT_RecoveryPhase::Incapacitated
        && Phase != ECT_RecoveryPhase::Interrupted)
    {
        return false;
    }

    if (RemainingOpportunities <= 0 ||
        !IsConfigValid() ||
        !CanBeginRecoveryFromSource())
    {
        return false;
    }


    --RemainingOpportunities;
    ++AttemptId;

    Disruption = 0.0f;

    CaptureAttemptSource();

    RecoveryDeadline =
        GetRecoveryTime() + Config.DurationSeconds;

    ChangePhase(ECT_RecoveryPhase::Recovering);
    OnDisruptionChanged.Broadcast(Disruption);

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Attempt %d started on %s"),
        AttemptId,
        *GetNameSafe(GetOwner()));

    return true;
}


bool UCT_RecoveryComponent::DebugAddDisruption(
    float Amount
)
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    if (!FMath::IsFinite(Amount) || Amount <= 0.0f)
    {
        return false;
    }

    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return false;
    }

    const double Now = GetRecoveryTime();

    // Ordinary attacks cannot use a specialized
    // reservation to gain late interruption eligibility.
    if (Now > RecoveryDeadline)
    {
        EvaluateRecoveryDeadline();
        return false;
    }

    const float NewDisruption = Disruption + Amount;

    if (!FMath::IsFinite(NewDisruption))
    {
        return false;
    }

    Disruption = NewDisruption;

    OnDisruptionChanged.Broadcast(Disruption);

    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return true;
    }

    if (Disruption >= Config.DisruptionThreshold)
    {
        FinalizeInterrupted();
    }

    return true;
}


bool UCT_RecoveryComponent::DebugInterrupt()
{
    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return false;
    }

    FinalizeInterrupted();
    return true;
}

void UCT_RecoveryComponent::FinalizeInterrupted()
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    ChangePhase(ECT_RecoveryPhase::Interrupted);
    OnRecoveryInterrupted.Broadcast();

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Attempt %d interrupted"),
        AttemptId);
}

void UCT_RecoveryComponent::FinalizeCompleted()
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    ChangePhase(ECT_RecoveryPhase::Completed);

    // The health system will eventually consume this value.
    // This component does not own guardian health.
    OnRecoveryCompleted.Broadcast(
        Config.HealthRestoration
    );

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Attempt %d completed"),
        AttemptId);
}


void UCT_RecoveryComponent::EvaluateRecoveryDeadline()
{
    if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
        return;
    }

    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return;
    }

    // A sustaining source may invalidate recovery
    // even before the deadline.
    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return;
    }

    const double Now = GetRecoveryTime();

    ExpireOverdueReservations(Now);

    if (Now < RecoveryDeadline)
    {
        return;
    }

    if (HasEligibleActiveReservations(Now))
    {
        ChangePhase(ECT_RecoveryPhase::PendingResolution);

        UE_LOG(LogTemp, Log,
            TEXT("Recovery: Attempt %d entered PendingResolution"),
            AttemptId);

        return;
    }

    FinalizeCompleted();
}


void UCT_RecoveryComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(
        DeltaTime, TickType, ThisTickFunction
    );

    EvaluateRecoveryDeadline();
}

void UCT_RecoveryComponent::CaptureAttemptSource()
{
    AttemptSource = RecoverySource.Get();
    bAttemptHasSource = IsValid(RecoverySource.Get());

    if (bAttemptHasSource)
    {
        AttemptSourceMode = RecoverySource->SourceMode;
    }
}

void UCT_RecoveryComponent::ClearAttemptSource()
{
    AttemptSource.Reset();
    bAttemptHasSource = false;
}

bool UCT_RecoveryComponent::IsActiveSustainingSourceValid() const
{
    if (!bAttemptHasSource ||
        AttemptSourceMode != ECT_RecoverySourceMode::Sustaining)
    {
        return true;
    }

    const UCT_RecoverySourceComponent* Source =
        AttemptSource.Get();

    return IsValid(Source) && Source->IsSourceValid();
}

FCT_InterruptionReservation*
UCT_RecoveryComponent::FindReservationMutable(
    int32 ReservationId
)
{
    return Reservations.FindByPredicate(
        [ReservationId](const FCT_InterruptionReservation& Entry)
        {
            return Entry.ReservationId == ReservationId;
        }
    );
}

const FCT_InterruptionReservation*
UCT_RecoveryComponent::FindReservationInternal(
    int32 ReservationId
) const
{
    return Reservations.FindByPredicate(
        [ReservationId](const FCT_InterruptionReservation& Entry)
        {
            return Entry.ReservationId == ReservationId;
        }
    );
}

bool UCT_RecoveryComponent::DebugCreateReservation(
    float LifetimeSeconds,
    int32& OutReservationId
)
{
    OutReservationId = INDEX_NONE;

    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return false;
    }

    if (!FMath::IsFinite(LifetimeSeconds) ||
        LifetimeSeconds <= 0.0f)
    {
        return false;
    }

    const double Now = GetRecoveryTime();

    // Commitment after the deadline is ineligible.
    // Exact-deadline commitment remains eligible.
    if (Now > RecoveryDeadline)
    {
        return false;
    }

    // Prevent allocation after ID exhaustion.
    if (NextReservationId <= 0 ||
        NextReservationId == MAX_int32)
    {
        return false;
    }

    FCT_InterruptionReservation Entry;
    Entry.ReservationId = NextReservationId++;
    Entry.RecoveryAttemptId = AttemptId;
    Entry.State = ECT_ReservationState::Active;
    Entry.CommitmentTime = Now;
    Entry.ExpirationTime =
        Now + static_cast<double>(LifetimeSeconds);

    Reservations.Add(Entry);

    OutReservationId = Entry.ReservationId;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d created for attempt %d"),
        Entry.ReservationId,
        Entry.RecoveryAttemptId);

    return true;
}

bool UCT_RecoveryComponent::DebugCancelReservation(
    int32 ReservationId
)
{
    FCT_InterruptionReservation* Entry =
        FindReservationMutable(ReservationId);

    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    if (!Entry)
    {
        return false;
    }


    if (Entry->RecoveryAttemptId != AttemptId ||
        Entry->State != ECT_ReservationState::Active)
    {
        return false;
    }

    Entry->State = ECT_ReservationState::Cancelled;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d cancelled"),
        ReservationId);

    if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }
    return true;
}

bool UCT_RecoveryComponent::GetReservation(
    int32 ReservationId,
    FCT_InterruptionReservation& OutReservation
) const
{
    const FCT_InterruptionReservation* Entry =
        FindReservationInternal(ReservationId);

    if (!Entry)
    {
        return false;
    }

    OutReservation = *Entry;
    return true;
}

int32 UCT_RecoveryComponent::GetActiveReservationCount() const
{
    int32 Count = 0;

    for (const FCT_InterruptionReservation& Entry : Reservations)
    {
        if (Entry.RecoveryAttemptId == AttemptId &&
            Entry.State == ECT_ReservationState::Active)
        {
            ++Count;
        }
    }

    return Count;
}

bool UCT_RecoveryComponent::HasEligibleActiveReservations(
    double Now
) const
{
    for (const FCT_InterruptionReservation& Entry : Reservations)
    {
        if (Entry.RecoveryAttemptId != AttemptId)
        {
            continue;
        }

        if (Entry.State != ECT_ReservationState::Active)
        {
            continue;
        }

        // Exact expiration remains eligible until
        // boundary arbitration is implemented.
        if (Now <= Entry.ExpirationTime)
        {
            return true;
        }
    }

    return false;
}

void UCT_RecoveryComponent::ExpireOverdueReservations(
    double Now
)
{
    for (FCT_InterruptionReservation& Entry : Reservations)
    {
        if (Entry.RecoveryAttemptId != AttemptId ||
            Entry.State != ECT_ReservationState::Active)
        {
            continue;
        }

        if (Now > Entry.ExpirationTime)
        {
            Entry.State = ECT_ReservationState::Expired;

            UE_LOG(LogTemp, Log,
                TEXT("Recovery: Reservation %d expired"),
                Entry.ReservationId);
        }
    }
}

void UCT_RecoveryComponent::EvaluatePendingResolution()
{
    if (Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    // Sustaining source validity remains mandatory.
    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return;
    }

    const double Now = GetRecoveryTime();

    ExpireOverdueReservations(Now);

    if (!HasEligibleActiveReservations(Now))
    {
        FinalizeCompleted();
    }
}
double UCT_RecoveryComponent::GetDebugGameplayTime() const
{
    return GetRecoveryTime();
}


bool UCT_RecoveryComponent::DebugResolveReservedEffect(
    int32 ReservationId,
    float DisruptionAmount
)
{
    // Effects may resolve while recovering or pending.
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    // Reject invalid disruption amounts.
    if (!FMath::IsFinite(DisruptionAmount) ||
        DisruptionAmount <= 0.0f)
    {
        return false;
    }

    // Preserve sustaining-source dependency.
    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return false;
    }

    FCT_InterruptionReservation* Entry =
        FindReservationMutable(ReservationId);

    if (!Entry ||
        Entry->RecoveryAttemptId != AttemptId ||
        Entry->State != ECT_ReservationState::Active)
    {
        return false;
    }

    const double Now = GetRecoveryTime();

    // An effect exactly at expiration is eligible.
    // An effect after expiration is not.
    if (Now > Entry->ExpirationTime)
    {
        Entry->State = ECT_ReservationState::Expired;

        if (Phase == ECT_RecoveryPhase::PendingResolution)
        {
            EvaluatePendingResolution();
        }

        return false;
    }

    // Mark resolved before broadcasting any events.
    // This prevents the same reservation from applying twice.
    Entry->State = ECT_ReservationState::Resolved;

    const float NewDisruption =
        Disruption + DisruptionAmount;

    // Avoid introducing an infinite accumulated value.
    if (!FMath::IsFinite(NewDisruption))
    {
        Entry->State = ECT_ReservationState::Active;
        return false;
    }

    Disruption = NewDisruption;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d resolved, disruption %.2f"),
        ReservationId,
        Disruption);

    OnDisruptionChanged.Broadcast(Disruption);

    // Event listeners may have changed the phase.
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return true;
    }

    if (Disruption >= Config.DisruptionThreshold)
    {
        FinalizeInterrupted();
        return true;
    }

    if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }

    return true;
}
