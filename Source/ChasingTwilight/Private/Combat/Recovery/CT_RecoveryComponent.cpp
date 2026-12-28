
#include "Combat/Recovery/CT_RecoveryComponent.h"

#include <cmath>
#include <limits>

#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"
#include "Subsystems/CT_CombatSubsystem.h"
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

    if (UWorld* World = GetWorld())
    {
        if (UCT_CombatSubsystem* CombatSubsystem =
            World->GetSubsystem<UCT_CombatSubsystem>())
        {
            const bool bCombatRegistrationSucceeded =
                CombatSubsystem->RegisterRecoveryComponent(this);

            UE_LOG(LogTemp, Log,
                TEXT("Recovery: CombatSubsystem registration %s"),
                bCombatRegistrationSucceeded
                ? TEXT("succeeded")
                : TEXT("skipped"));
        }
    }
}



void UCT_RecoveryComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    UnbindRecoverySource();
    RecoverySource = nullptr;

    if (UWorld* World = GetWorld())
    {
        if (UCT_CombatSubsystem* CombatSubsystem =
            World->GetSubsystem<UCT_CombatSubsystem>())
        {
            CombatSubsystem->UnregisterRecoveryComponent(this);

            UE_LOG(LogTemp, Log,
                TEXT("Recovery: Unregistered from CombatSubsystem"));
        }
    }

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

    if (bDebugClockEnabled)
    {
        return DebugClockTime;
    }

    const UWorld* World = GetWorld();

    return World
        ? static_cast<double>(World->GetTimeSeconds())
        : 0.0;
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

    bDeadlineReadyForArbitration = false;
    bDeadlineEvaluationDeferred = false;
    bManualArbitrationBarrierEnabled = false;
    bManualArbitrationBarrierOpen = false;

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
    float Amount)
{
    return ApplyOrdinaryDisruptionAtTime(
        Amount,
        GetRecoveryTime());
}

bool UCT_RecoveryComponent::ApplyOrdinaryDisruptionAtTime(
    float Amount,
    double ImpactTime)
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    if (!FMath::IsFinite(Amount) ||
        Amount <= 0.0f ||
        !FMath::IsFinite(ImpactTime))
    {
        return false;
    }

    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return false;
    }

    // Reject impacts predating this recovery attempt.
    if (ImpactTime < RecoveryDeadline -
        static_cast<double>(Config.DurationSeconds))
    {
        return false;
    }

    // Ordinary impacts cannot borrow eligibility
    // from specialized reservations.
    if (ImpactTime > RecoveryDeadline)
    {
        RequestRecoveryDeadlineEvaluation();
        return false;
    }

    const float NewDisruption = Disruption + Amount;

    if (!FMath::IsFinite(NewDisruption))
    {
        return false;
    }

    Disruption = NewDisruption;

    OnDisruptionChanged.Broadcast(Disruption);

    // Delegates may change recovery state.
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

    bDeadlineReadyForArbitration = false;
    bDeadlineEvaluationDeferred = false;
    bManualArbitrationBarrierEnabled = false;
    bManualArbitrationBarrierOpen = false;


    ReconcileReservationExpirations();
    CancelOutstandingReservations();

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

    bDeadlineReadyForArbitration = false;
    bDeadlineEvaluationDeferred = false;
    bManualArbitrationBarrierEnabled = false;
    bManualArbitrationBarrierOpen = false;


    ReconcileReservationExpirations();
    CancelOutstandingReservations();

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


    RequestRecoveryDeadlineEvaluation();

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
    int32& OutReservationId)
{
    return CreateReservationAtTime(
        LifetimeSeconds,
        GetRecoveryTime(),
        OutReservationId);
}

bool UCT_RecoveryComponent::CreateReservationAtTime(
    float LifetimeSeconds,
    double CommitmentTime,
    int32& OutReservationId)
{
    OutReservationId = INDEX_NONE;

    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return false;
    }

    if (!FMath::IsFinite(LifetimeSeconds) ||
        LifetimeSeconds <= 0.0f ||
        !FMath::IsFinite(CommitmentTime))
    {
        return false;
    }

    // Reject timestamps before the current attempt began.
    if (CommitmentTime < RecoveryDeadline -
        static_cast<double>(Config.DurationSeconds))
    {
        return false;
    }

    // Exact-deadline commitment is eligible.
    if (CommitmentTime > RecoveryDeadline)
    {
        return false;
    }

    if (NextReservationId <= 0 ||
        NextReservationId == MAX_int32)
    {
        return false;
    }

    const double ExpirationTime =
        CommitmentTime + static_cast<double>(LifetimeSeconds);

    if (!FMath::IsFinite(ExpirationTime))
    {
        return false;
    }

    FCT_InterruptionReservation Entry;
    Entry.ReservationId = NextReservationId++;
    Entry.RecoveryAttemptId = AttemptId;
    Entry.State = ECT_ReservationState::Active;
    Entry.CommitmentTime = CommitmentTime;
    Entry.ExpirationTime = ExpirationTime;

    Reservations.Add(Entry);

    OutReservationId = Entry.ReservationId;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d created at %.6f for attempt %d"),
        Entry.ReservationId,
        CommitmentTime,
        AttemptId);

    return true;
}



bool UCT_RecoveryComponent::DebugCancelReservation(
    int32 ReservationId)
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    const bool bCancelled =
        CancelActiveReservation(ReservationId);

    if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }

    return bCancelled;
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
    float DisruptionAmount)
{
    return ResolveReservedEffectAtTime(
        ReservationId,
        DisruptionAmount,
        GetRecoveryTime());
}



bool UCT_RecoveryComponent::CancelActiveReservation(
    int32 ReservationId)
{
    return CancelActiveReservationAtTime(
        ReservationId,
        GetRecoveryTime());
}


void UCT_RecoveryComponent::CancelOutstandingReservations()
{
    for (FCT_InterruptionReservation& Entry : Reservations)
    {
        if (Entry.RecoveryAttemptId == AttemptId &&
            Entry.State == ECT_ReservationState::Active)
        {
            Entry.State = ECT_ReservationState::Cancelled;

            UE_LOG(LogTemp, Log,
                TEXT("Recovery: Reservation %d retired with attempt %d"),
                Entry.ReservationId,
                AttemptId);
        }
    }
}

void UCT_RecoveryComponent::ReconcileReservationExpirations()
{
    ExpireOverdueReservations(GetRecoveryTime());
}

int32 UCT_RecoveryComponent::GetArbitrationPriority(
    ECT_RecoveryEventType Type)
{
    switch (Type)
    {
    case ECT_RecoveryEventType::CancelReservation:
        return 0;

    case ECT_RecoveryEventType::ResolveReservedEffect:
        return 1;

    case ECT_RecoveryEventType::CreateReservation:
        return 2;

    case ECT_RecoveryEventType::OrdinaryDisruption:
        return 3;

    case ECT_RecoveryEventType::ReservationExpiration:
        return 4;

    case ECT_RecoveryEventType::RecoveryDeadline:
        return 5;

    default:
        return MAX_int32;
    }
}

bool UCT_RecoveryComponent::IsArbitrationEventEarlier(
    const FCT_RecoveryArbitrationEvent& A,
    const FCT_RecoveryArbitrationEvent& B)
{
    if (A.EventTime != B.EventTime)
    {
        return A.EventTime < B.EventTime;
    }

    const int32 PriorityA =
        GetArbitrationPriority(A.Type);

    const int32 PriorityB =
        GetArbitrationPriority(B.Type);

    if (PriorityA != PriorityB)
    {
        return PriorityA < PriorityB;
    }

    return A.SequenceNumber < B.SequenceNumber;
}

void UCT_RecoveryComponent::DebugTestArbitrationOrdering()
{
    TArray<FCT_RecoveryArbitrationEvent> Events;

    auto AddTestEvent =
        [&Events](
            ECT_RecoveryEventType Type,
            double Time,
            int64 Sequence)
        {
            FCT_RecoveryArbitrationEvent Event;
            Event.Type = Type;
            Event.EventTime = Time;
            Event.SequenceNumber = Sequence;

            Events.Add(Event);
        };

    // Deliberately scrambled insertion order.
    AddTestEvent(
        ECT_RecoveryEventType::RecoveryDeadline,
        10.0, 1);

    AddTestEvent(
        ECT_RecoveryEventType::ResolveReservedEffect,
        10.0, 2);

    AddTestEvent(
        ECT_RecoveryEventType::CancelReservation,
        10.0, 3);

    AddTestEvent(
        ECT_RecoveryEventType::ReservationExpiration,
        10.0, 4);

    AddTestEvent(
        ECT_RecoveryEventType::OrdinaryDisruption,
        9.0, 5);

    AddTestEvent(
        ECT_RecoveryEventType::CreateReservation,
        10.0, 6);
    AddTestEvent(
        ECT_RecoveryEventType::CancelReservation,
        10.0, 7);

    Events.Sort(
        [](const FCT_RecoveryArbitrationEvent& A,
            const FCT_RecoveryArbitrationEvent& B)
        {
            return IsArbitrationEventEarlier(A, B);
        });

    for (const FCT_RecoveryArbitrationEvent& Event : Events)
    {
        UE_LOG(LogTemp, Log,
            TEXT("Arbitration: Time %.2f Priority %d Sequence %lld Type %s"),
            Event.EventTime,
            GetArbitrationPriority(Event.Type),
            static_cast<long long>(Event.SequenceNumber),
            *UEnum::GetValueAsString(Event.Type));
    }
}

bool UCT_RecoveryComponent::QueueReservationEvent(
    ECT_RecoveryEventType Type,
    int32 ReservationId,
    float DisruptionAmount)
{
    if (bIsFlushingArbitration ||
        (Phase != ECT_RecoveryPhase::Recovering &&
            Phase != ECT_RecoveryPhase::PendingResolution))
    {
        return false;
    }

    if (Type != ECT_RecoveryEventType::CancelReservation &&
        Type != ECT_RecoveryEventType::ResolveReservedEffect)
    {
        return false;
    }

    if (Type == ECT_RecoveryEventType::ResolveReservedEffect &&
        (!FMath::IsFinite(DisruptionAmount) ||
            DisruptionAmount <= 0.0f))
    {
        return false;
    }

    const FCT_InterruptionReservation* Entry =
        FindReservationInternal(ReservationId);

    if (!Entry ||
        Entry->RecoveryAttemptId != AttemptId ||
        Entry->State != ECT_ReservationState::Active)
    {
        return false;
    }


    if (!IsArbitrationWindowCurrent())
    {
        return false;
    }

    const double Now = ArbitrationWindowTime;

    if (!FMath::IsFinite(Now) ||
        Now < Entry->CommitmentTime)
    {
        return false;
    }



    if (Now > Entry->ExpirationTime)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;

    Event.Type = Type;
    Event.ReservationId = ReservationId;
    Event.RecoveryAttemptId = AttemptId;
    Event.EventTime = Now;
    Event.DisruptionAmount = DisruptionAmount;
    Event.SequenceNumber = NextArbitrationSequence++;

    PendingArbitrationEvents.Add(Event);

    UE_LOG(LogTemp, Log,
        TEXT("Arbitration: Queued %s for reservation %d at %.6f"),
        *UEnum::GetValueAsString(Type),
        ReservationId,
        Now);

    return true;
}

bool UCT_RecoveryComponent::DebugQueueReservationCancellation(
    int32 ReservationId)
{
    return QueueReservationEvent(
        ECT_RecoveryEventType::CancelReservation,
        ReservationId,
        0.0f);
}

bool UCT_RecoveryComponent::DebugQueueReservedEffect(
    int32 ReservationId,
    float DisruptionAmount)
{
    return QueueReservationEvent(
        ECT_RecoveryEventType::ResolveReservedEffect,
        ReservationId,
        DisruptionAmount);
}

void UCT_RecoveryComponent::ProcessArbitrationEvent(
    const FCT_RecoveryArbitrationEvent& Event)
{
    if (Event.RecoveryAttemptId != AttemptId)
    {
        return;
    }

    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    switch (Event.Type)
    {
    case ECT_RecoveryEventType::CancelReservation:
    {
        const bool bCancelled =
            CancelActiveReservationAtTime(
                Event.ReservationId,
                Event.EventTime);


        UE_LOG(LogTemp, Log,
            TEXT("Arbitration: Cancellation %d result %s"),
            Event.ReservationId,
            bCancelled ? TEXT("true") : TEXT("false"));

        break;
    }

    case ECT_RecoveryEventType::ResolveReservedEffect:
    {
        const bool bResolved =
            ResolveReservedEffectAtTime(
                Event.ReservationId,
                Event.DisruptionAmount,
                Event.EventTime);


        UE_LOG(LogTemp, Log,
            TEXT("Arbitration: Resolution %d result %s"),
            Event.ReservationId,
            bResolved ? TEXT("true") : TEXT("false"));

        break;
    }

    case ECT_RecoveryEventType::CreateReservation:
    {
        int32 NewReservationId = INDEX_NONE;

        const bool bCreated = CreateReservationAtTime(
            Event.ReservationLifetimeSeconds,
            Event.EventTime,
            NewReservationId);

        UE_LOG(LogTemp, Log,
            TEXT("Arbitration: Creation result %s, reservation %d"),
            bCreated ? TEXT("true") : TEXT("false"),
            NewReservationId);

        break;
    }

    case ECT_RecoveryEventType::OrdinaryDisruption:
    {
        const bool bApplied = ApplyOrdinaryDisruptionAtTime(
            Event.DisruptionAmount,
            Event.EventTime);

        UE_LOG(LogTemp, Log,
            TEXT("Arbitration: Ordinary disruption result %s at %.6f"),
            bApplied ? TEXT("true") : TEXT("false"),
            Event.EventTime);

        break;
    }


    default:
        break;
    }
}

void UCT_RecoveryComponent::DebugFlushReservationArbitration()
{

    if (bArbitrationWindowOpen)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Arbitration: Cannot flush an open window"));
        return;
    }

    if (bIsFlushingArbitration)
    {
        return;
    }

    if (PendingArbitrationEvents.IsEmpty())
    {
        return;
    }

    bIsFlushingArbitration = true;

    TArray<FCT_RecoveryArbitrationEvent> Events =
        MoveTemp(PendingArbitrationEvents);

    PendingArbitrationEvents.Reset();

    Events.Sort(
        [](const FCT_RecoveryArbitrationEvent& A,
            const FCT_RecoveryArbitrationEvent& B)
        {
            return IsArbitrationEventEarlier(A, B);
        });

    for (const FCT_RecoveryArbitrationEvent& Event : Events)
    {
        ProcessArbitrationEvent(Event);
    }

    bIsFlushingArbitration = false;

    FlushDeferredDeadlineEvaluation();


    if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }
}

bool UCT_RecoveryComponent::IsArbitrationWindowCurrent() const
{
    const UWorld* World = GetWorld();

    return bArbitrationWindowOpen &&
        World != nullptr &&
        ArbitrationWindowFrame == GFrameCounter &&
        GetRecoveryTime() >= ArbitrationWindowTime;
}

void UCT_RecoveryComponent::ResetArbitrationWindow()
{
    bArbitrationWindowOpen = false;
    ArbitrationWindowTime = 0.0;
    ArbitrationWindowFrame = 0;
}

bool UCT_RecoveryComponent::DebugOpenArbitrationWindow()
{
    if (bArbitrationWindowOpen ||
        bIsFlushingArbitration ||
        !PendingArbitrationEvents.IsEmpty())
    {
        return false;
    }

    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    const double Now = GetRecoveryTime();

    if (!FMath::IsFinite(Now))
    {
        return false;
    }

    bArbitrationWindowOpen = true;
    ArbitrationWindowTime = Now;
    ArbitrationWindowFrame = GFrameCounter;

    UE_LOG(LogTemp, Log,
        TEXT("Arbitration: Window opened at %.6f"),
        ArbitrationWindowTime);

    return true;
}

bool UCT_RecoveryComponent::DebugCloseArbitrationWindow()
{
    if (!bArbitrationWindowOpen)
    {
        return false;
    }

    if (!IsArbitrationWindowCurrent())
    {
        PendingArbitrationEvents.Reset();
        ResetArbitrationWindow();
        return false;
    }

    // Preserve the captured timestamp for this batch.
    const double ClosedWindowTime = ArbitrationWindowTime;

    // Close submission before invoking event callbacks.
    ResetArbitrationWindow();

    DebugFlushReservationArbitration();

    FlushDeferredDeadlineEvaluation();


    UE_LOG(LogTemp, Log,
        TEXT("Arbitration: Window closed at %.6f"),
        ClosedWindowTime);

    return true;
}

bool UCT_RecoveryComponent::ResolveReservedEffectAtTime(
    int32 ReservationId,
    float DisruptionAmount,
    double EffectTime)
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    if (!FMath::IsFinite(EffectTime) ||
        !FMath::IsFinite(DisruptionAmount) ||
        DisruptionAmount <= 0.0f)
    {
        return false;
    }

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

    // A reserved effect is valid through its exact
    // expiration timestamp.

    if (EffectTime < Entry->CommitmentTime)
    {
        return false;
    }

    if (EffectTime > Entry->ExpirationTime)
    {
        Entry->State = ECT_ReservationState::Expired;

        if (Phase == ECT_RecoveryPhase::PendingResolution)
        {
            EvaluatePendingResolution();
        }

        return false;
    }

    const float NewDisruption =
        Disruption + DisruptionAmount;

    if (!FMath::IsFinite(NewDisruption))
    {
        return false;
    }

    // Consume before broadcasting events.
    Entry->State = ECT_ReservationState::Resolved;
    Disruption = NewDisruption;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d resolved at %.6f, disruption %.2f"),
        ReservationId,
        EffectTime,
        Disruption);

    OnDisruptionChanged.Broadcast(Disruption);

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

    // During an arbitration flush, defer PendingResolution
    // evaluation until the whole batch has been processed.
    if (Phase == ECT_RecoveryPhase::PendingResolution &&
        !bIsFlushingArbitration)
    {
        EvaluatePendingResolution();
    }

    return true;
}

bool UCT_RecoveryComponent::CancelActiveReservationAtTime(
    int32 ReservationId,
    double CancellationTime)
{
    if (!FMath::IsFinite(CancellationTime))
    {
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

    if (CancellationTime < Entry->CommitmentTime)
    {
        return false;
    }


    if (CancellationTime > Entry->ExpirationTime)
    {
        Entry->State = ECT_ReservationState::Expired;
        return false;
    }

    Entry->State = ECT_ReservationState::Cancelled;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Reservation %d cancelled at %.6f"),
        ReservationId,
        CancellationTime);

    return true;
}

bool UCT_RecoveryComponent::DebugTestPreCommitmentRejection(
    int32 ReservationId)
{
    const FCT_InterruptionReservation* Entry =
        FindReservationInternal(ReservationId);

    if (!Entry ||
        Entry->RecoveryAttemptId != AttemptId ||
        Entry->State != ECT_ReservationState::Active)
    {
        return false;
    }

    const double InvalidTime =
        std::nextafter(
            Entry->CommitmentTime,
            -std::numeric_limits<double>::infinity());

    const float DisruptionBefore = Disruption;

    const bool bAccepted = ResolveReservedEffectAtTime(
        ReservationId,
        120.0f,
        InvalidTime);

    const FCT_InterruptionReservation* After =
        FindReservationInternal(ReservationId);

    const bool bPassed =
        !bAccepted &&
        After != nullptr &&
        After->State == ECT_ReservationState::Active &&
        Disruption == DisruptionBefore;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery Test G: PreCommitmentRejected=%s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"));

    return bPassed;
}

bool UCT_RecoveryComponent::DebugTestPreCommitmentCancellation(
    int32 ReservationId)
{
    const FCT_InterruptionReservation* Entry =
        FindReservationInternal(ReservationId);

    if (!Entry ||
        Entry->RecoveryAttemptId != AttemptId ||
        Entry->State != ECT_ReservationState::Active)
    {
        return false;
    }

    const double InvalidTime =
        std::nextafter(
            Entry->CommitmentTime,
            -std::numeric_limits<double>::infinity());

    const bool bAccepted = CancelActiveReservationAtTime(
        ReservationId,
        InvalidTime);

    const FCT_InterruptionReservation* After =
        FindReservationInternal(ReservationId);

    const bool bPassed =
        !bAccepted &&
        After != nullptr &&
        After->State == ECT_ReservationState::Active;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery Test G2: PreCommitmentCancellation=%s"),
        bPassed ? TEXT("PASS") : TEXT("FAIL"));

    return bPassed;
}


void UCT_RecoveryComponent::RequestRecoveryDeadlineEvaluation()
{
    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return;
    }

    if (Phase == ECT_RecoveryPhase::Recovering)
    {
        MarkDeadlineReadyForArbitration();
    }


    if (bManualArbitrationBarrierOpen ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        bDeadlineEvaluationDeferred = true;
        return;
    }


    if (bDeadlineReadyForArbitration)
    {
        ResolveDeadlineAfterArbitration();
    }
    else if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }
}



void UCT_RecoveryComponent::FlushDeferredDeadlineEvaluation()
{
    if (!bDeadlineEvaluationDeferred &&
        !bDeadlineReadyForArbitration)
    {
        return;
    }


    if (bManualArbitrationBarrierOpen ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        return;
    }


    bDeadlineEvaluationDeferred = false;

    if (bDeadlineReadyForArbitration)
    {
        ResolveDeadlineAfterArbitration();
    }
    else if (Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluatePendingResolution();
    }
}


void UCT_RecoveryComponent::MarkDeadlineReadyForArbitration()
{
    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return;
    }

    const double Now = GetRecoveryTime();

    if (Now < RecoveryDeadline)
    {
        return;
    }

    bDeadlineReadyForArbitration = true;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery: Deadline ready for arbitration at %.6f"),
        Now);
}

void UCT_RecoveryComponent::ResolveDeadlineAfterArbitration()
{
    if (!bDeadlineReadyForArbitration)
    {
        return;
    }

    if (bArbitrationWindowOpen || bIsFlushingArbitration)
    {
        return;
    }

    bDeadlineReadyForArbitration = false;

    if (Phase == ECT_RecoveryPhase::Recovering ||
        Phase == ECT_RecoveryPhase::PendingResolution)
    {
        EvaluateRecoveryDeadline();
    }
}

bool UCT_RecoveryComponent::DebugEnableManualArbitrationBarrier()
{
    if (bManualArbitrationBarrierEnabled ||
        Phase != ECT_RecoveryPhase::Recovering)
    {
        return false;
    }

    bManualArbitrationBarrierEnabled = true;
    return true;
}

bool UCT_RecoveryComponent::DebugOpenManualArbitrationBarrier()
{
    if (!bManualArbitrationBarrierEnabled ||
        bManualArbitrationBarrierOpen ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        return false;
    }

    bManualArbitrationBarrierOpen = true;
    return true;
}

bool UCT_RecoveryComponent::DebugCloseManualArbitrationBarrier()
{
    if (!bManualArbitrationBarrierEnabled ||
        !bManualArbitrationBarrierOpen)
    {
        return false;
    }

    if (bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        return false;
    }

    bManualArbitrationBarrierOpen = false;

    EvaluateAfterArbitrationBarrier();
    return true;
}

void UCT_RecoveryComponent::EvaluateAfterArbitrationBarrier()
{
    if (bManualArbitrationBarrierOpen ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        return;
    }

    FlushDeferredDeadlineEvaluation();
}

bool UCT_RecoveryComponent::DebugQueueReservationCreation(
    float LifetimeSeconds)
{
    if (bIsFlushingArbitration ||
        Phase != ECT_RecoveryPhase::Recovering ||
        !IsArbitrationWindowCurrent())
    {
        return false;
    }

    if (!FMath::IsFinite(LifetimeSeconds) ||
        LifetimeSeconds <= 0.0f)
    {
        return false;
    }

    const double EventTime = ArbitrationWindowTime;

    if (EventTime > RecoveryDeadline)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;
    Event.Type = ECT_RecoveryEventType::CreateReservation;
    Event.RecoveryAttemptId = AttemptId;
    Event.EventTime = EventTime;
    Event.ReservationLifetimeSeconds = LifetimeSeconds;
    Event.SequenceNumber = NextArbitrationSequence++;

    PendingArbitrationEvents.Add(Event);

    UE_LOG(LogTemp, Log,
        TEXT("Arbitration: Queued reservation creation at %.6f"),
        EventTime);

    return true;
}

bool UCT_RecoveryComponent::DebugQueueOrdinaryDisruption(
    float Amount)
{
    if (bIsFlushingArbitration ||
        (Phase != ECT_RecoveryPhase::Recovering &&
            Phase != ECT_RecoveryPhase::PendingResolution) ||
        !IsArbitrationWindowCurrent())
    {
        return false;
    }

    if (!FMath::IsFinite(Amount) ||
        Amount <= 0.0f)
    {
        return false;
    }

    const double EventTime = ArbitrationWindowTime;

    if (EventTime > RecoveryDeadline)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;
    Event.Type = ECT_RecoveryEventType::OrdinaryDisruption;
    Event.RecoveryAttemptId = AttemptId;
    Event.EventTime = EventTime;
    Event.DisruptionAmount = Amount;
    Event.SequenceNumber = NextArbitrationSequence++;

    PendingArbitrationEvents.Add(Event);

    UE_LOG(LogTemp, Log,
        TEXT("Arbitration: Queued ordinary disruption %.2f at %.6f"),
        Amount,
        EventTime);

    return true;
}

bool UCT_RecoveryComponent::DebugEnableFixedClock(
    double InitialTime)
{
    if (Phase == ECT_RecoveryPhase::Recovering ||
        Phase == ECT_RecoveryPhase::PendingResolution ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration ||
        !FMath::IsFinite(InitialTime))
    {
        return false;
    }

    bDebugClockEnabled = true;
    DebugClockTime = InitialTime;
    return true;
}

bool UCT_RecoveryComponent::DebugSetFixedClockTime(
    double NewTime)
{
    if (!bDebugClockEnabled ||
        TestClock ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration ||
        !FMath::IsFinite(NewTime) ||
        NewTime < DebugClockTime)
    {
        return false;
    }

    DebugClockTime = NewTime;
    return true;
}

void UCT_RecoveryComponent::DebugDisableFixedClock()
{
    if (Phase == ECT_RecoveryPhase::Recovering ||
        Phase == ECT_RecoveryPhase::PendingResolution ||
        bArbitrationWindowOpen ||
        bIsFlushingArbitration)
    {
        return;
    }

    bDebugClockEnabled = false;
}

bool UCT_RecoveryComponent::ReceiveCombatArbitrationEvent(
    const FCT_RecoveryArbitrationEvent& Event)
{
    if (bIsFlushingArbitration)
    {
        return false;
    }

    if (Event.RecoveryAttemptId != AttemptId)
    {
        return false;
    }

    if (Phase != ECT_RecoveryPhase::Recovering &&
        Phase != ECT_RecoveryPhase::PendingResolution)
    {
        return false;
    }

    if (!FMath::IsFinite(Event.EventTime) ||
        !FMath::IsFinite(Event.DisruptionAmount) ||
        !FMath::IsFinite(Event.ReservationLifetimeSeconds))
    {
        return false;
    }

    // Only the four currently supported event types
    // can enter through this production-facing receiver.
    switch (Event.Type)
    {
    case ECT_RecoveryEventType::CancelReservation:
    case ECT_RecoveryEventType::ResolveReservedEffect:
    case ECT_RecoveryEventType::CreateReservation:
    case ECT_RecoveryEventType::OrdinaryDisruption:
        break;

    default:
        return false;
    }

    // Preserve the original event timestamp.
    // Sequence numbers are local to this component's
    // arbitration queue.
    FCT_RecoveryArbitrationEvent QueuedEvent = Event;
    QueuedEvent.SequenceNumber = NextArbitrationSequence++;

    PendingArbitrationEvents.Add(MoveTemp(QueuedEvent));

    return true;
}
