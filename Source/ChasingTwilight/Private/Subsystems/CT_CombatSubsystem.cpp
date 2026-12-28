

#include "Subsystems/CT_CombatSubsystem.h"
#include "Components/ActorComponent.h"
#include "Combat/Recovery/CT_RecoveryComponent.h"

void UCT_CombatSubsystem::Initialize(
    FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    RegisteredRecoveryComponents.Reset();
    RegisteredCombatProducers.Reset();
    OutstandingCombatProducers.Reset();


    bCombatCollectionEpochOpen = false;
    CombatCollectionEpochId = 0;


    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Initialized"));
}

void UCT_CombatSubsystem::Deinitialize()
{
    RegisteredRecoveryComponents.Reset();

    bCombatCollectionEpochOpen = false;
    CombatCollectionEpochId = 0;


    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Deinitialized"));

    PendingRecoveryEvents.Reset();
    RegisteredCombatProducers.Reset();
    OutstandingCombatProducers.Reset();


    Super::Deinitialize();
}

bool UCT_CombatSubsystem::RegisterRecoveryComponent(
    UCT_RecoveryComponent* Component)
{
    if (!IsValid(Component))
    {
        return false;
    }

    RegisteredRecoveryComponents.RemoveAll(
        [](const TWeakObjectPtr<UCT_RecoveryComponent>& Entry)
        {
            return !Entry.IsValid();
        });

    if (RegisteredRecoveryComponents.Contains(Component))
    {
        return false;
    }

    RegisteredRecoveryComponents.Add(Component);

    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Registered recovery component"));

    return true;
}

bool UCT_CombatSubsystem::UnregisterRecoveryComponent(
    UCT_RecoveryComponent* Component)
{
    const int32 RemovedCount =
        RegisteredRecoveryComponents.RemoveAll(
            [Component](
                const TWeakObjectPtr<UCT_RecoveryComponent>& Entry)
            {
                return !Entry.IsValid() ||
                    Entry.Get() == Component;
            });

    PendingRecoveryEvents.RemoveAll(
        [Component](const FPendingRecoveryEvent& Pending)
        {
            return !Pending.Target.IsValid() ||
                Pending.Target.Get() == Component;
        });

    return RemovedCount > 0;
}

int32 UCT_CombatSubsystem::GetRegisteredRecoveryComponentCount() const
{
    int32 Count = 0;

    for (const TWeakObjectPtr<UCT_RecoveryComponent>& Entry :
        RegisteredRecoveryComponents)
    {
        if (Entry.IsValid())
        {
            ++Count;
        }
    }

    return Count;
}

bool UCT_CombatSubsystem::SubmitRecoveryEvent(
    UCT_RecoveryComponent* Target,
    const FCT_RecoveryArbitrationEvent& Event)
{
    if (!IsValid(Target))
    {
        return false;
    }

    if (!RegisteredRecoveryComponents.Contains(Target))
    {
        return false;
    }

    if (!FMath::IsFinite(Event.EventTime))
    {
        return false;
    }

    if (!FMath::IsFinite(Event.DisruptionAmount) ||
        !FMath::IsFinite(Event.ReservationLifetimeSeconds))
    {
        return false;
    }

    if (Event.RecoveryAttemptId <= 0)
    {
        return false;
    }

    FPendingRecoveryEvent Pending;
    Pending.Target = Target;
    Pending.Event = Event;

    PendingRecoveryEvents.Add(MoveTemp(Pending));

    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Queued recovery event type %d for attempt %d at %.6f"),
        static_cast<int32>(Event.Type),
        Event.RecoveryAttemptId,
        Event.EventTime);

    return true;
}

int32 UCT_CombatSubsystem::GetPendingRecoveryEventCount() const
{
    return PendingRecoveryEvents.Num();
}

int32 UCT_CombatSubsystem::DeliverPendingRecoveryEvents()
{

    if (bCombatCollectionEpochOpen)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("CombatSubsystem: Delivery rejected while collection is open"));

        return 0;
    }

    // Move the inbox aside before delivery so any events
    // submitted during callbacks enter a future batch.
    TArray<FPendingRecoveryEvent> DeliveryBatch =
        MoveTemp(PendingRecoveryEvents);

    PendingRecoveryEvents.Reset();

    int32 DeliveredCount = 0;

    for (const FPendingRecoveryEvent& Pending : DeliveryBatch)
    {
        UCT_RecoveryComponent* Target = Pending.Target.Get();

        if (!IsValid(Target))
        {
            continue;
        }

        if (!RegisteredRecoveryComponents.Contains(Target))
        {
            continue;
        }

        if (Target->ReceiveCombatArbitrationEvent(Pending.Event))
        {
            ++DeliveredCount;
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Delivered %d of %d recovery events"),
        DeliveredCount,
        DeliveryBatch.Num());

    return DeliveredCount;
}

bool UCT_CombatSubsystem::DebugSubmitOrdinaryRecoveryDisruption(
    UCT_RecoveryComponent* Target,
    float Amount)
{
    if (!IsValid(Target) ||
        !FMath::IsFinite(Amount) ||
        Amount <= 0.0f)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;
    Event.Type = ECT_RecoveryEventType::OrdinaryDisruption;
    Event.RecoveryAttemptId = Target->GetRecoveryAttemptId();
    Event.EventTime = Target->GetDebugGameplayTime();
    Event.DisruptionAmount = Amount;

    return SubmitRecoveryEvent(Target, Event);
}

bool UCT_CombatSubsystem::DebugSubmitRecoveryReservationCreation(
    UCT_RecoveryComponent* Target,
    float LifetimeSeconds)
{
    if (!IsValid(Target) ||
        !FMath::IsFinite(LifetimeSeconds) ||
        LifetimeSeconds <= 0.0f)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;
    Event.Type = ECT_RecoveryEventType::CreateReservation;
    Event.RecoveryAttemptId = Target->GetRecoveryAttemptId();
    Event.EventTime = Target->GetDebugGameplayTime();
    Event.ReservationLifetimeSeconds = LifetimeSeconds;

    return SubmitRecoveryEvent(Target, Event);
}

int32 UCT_CombatSubsystem::DebugDeliverPendingRecoveryEvents()
{
    return DeliverPendingRecoveryEvents();
}

int32 UCT_CombatSubsystem::DebugGetPendingRecoveryEventCount() const
{
    return GetPendingRecoveryEventCount();
}

bool UCT_CombatSubsystem::BeginCombatCollectionEpoch()
{
    if (bCombatCollectionEpochOpen)
    {
        return false;
    }

    // Do not begin another collection while the previous
    // inbox still contains undelivered events.
    if (!PendingRecoveryEvents.IsEmpty())
    {
        return false;
    }

    if (CombatCollectionEpochId == MAX_uint64)
    {
        return false;
    }

    RegisteredCombatProducers.RemoveAll(
        [](const TWeakObjectPtr<UActorComponent>& Entry)
        {
            return !Entry.IsValid();
        });

    OutstandingCombatProducers = RegisteredCombatProducers;


    ++CombatCollectionEpochId;
    bCombatCollectionEpochOpen = true;

    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Collection epoch %llu opened"),
        static_cast<unsigned long long>(CombatCollectionEpochId));

    return true;
}

bool UCT_CombatSubsystem::EndCombatCollectionEpoch()
{
    if (!bCombatCollectionEpochOpen)
    {
        return false;
    }

    PruneInvalidCombatProducers();


    if (!OutstandingCombatProducers.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("CombatSubsystem: Cannot close epoch %llu; %d producers outstanding"),
            static_cast<unsigned long long>(CombatCollectionEpochId),
            OutstandingCombatProducers.Num());

        return false;
    }


    bCombatCollectionEpochOpen = false;
    OutstandingCombatProducers.Reset();


    UE_LOG(LogTemp, Log,
        TEXT("CombatSubsystem: Collection epoch %llu closed"),
        static_cast<unsigned long long>(CombatCollectionEpochId));

    return true;
}

bool UCT_CombatSubsystem::IsCombatCollectionEpochOpen() const
{
    return bCombatCollectionEpochOpen;
}

uint64 UCT_CombatSubsystem::GetCombatCollectionEpochId() const
{
    return CombatCollectionEpochId;
}

bool UCT_CombatSubsystem::RegisterCombatProducer(
    UActorComponent* Producer)
{
    if (!IsValid(Producer))
    {
        return false;
    }

    if (bCombatCollectionEpochOpen)
    {
        return false;
    }

    RegisteredCombatProducers.RemoveAll(
        [](const TWeakObjectPtr<UActorComponent>& Entry)
        {
            return !Entry.IsValid();
        });

    if (RegisteredCombatProducers.Contains(Producer))
    {
        return false;
    }

    RegisteredCombatProducers.Add(Producer);
    return true;
}

bool UCT_CombatSubsystem::UnregisterCombatProducer(
    UActorComponent* Producer)
{

    if (bCombatCollectionEpochOpen)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("CombatSubsystem: Producer unregister rejected during open epoch"));
        return false;
    }

    if (!Producer)
    {
        return false;
    }

    const int32 Removed =
        RegisteredCombatProducers.RemoveAll(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return !Entry.IsValid() ||
                    Entry.Get() == Producer;
            });

    // Unregistration does not silently satisfy an
    // active epoch's completion requirement.
    // That policy will be addressed explicitly.
    return Removed > 0;
}

bool UCT_CombatSubsystem::MarkCombatProducerComplete(
    UActorComponent* Producer,
    uint64 EpochId)
{
    if (!bCombatCollectionEpochOpen ||
        !IsValid(Producer) ||
        EpochId != CombatCollectionEpochId)
    {
        return false;
    }

    const int32 Removed =
        OutstandingCombatProducers.RemoveAll(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return Entry.Get() == Producer;
            });

    return Removed == 1;
}

int32 UCT_CombatSubsystem::GetRegisteredCombatProducerCount() const
{
    int32 Count = 0;

    for (const auto& Entry : RegisteredCombatProducers)
    {
        if (Entry.IsValid())
        {
            ++Count;
        }
    }

    return Count;
}

int32 UCT_CombatSubsystem::GetOutstandingCombatProducerCount() const
{
    return OutstandingCombatProducers.Num();
}

bool UCT_CombatSubsystem::DebugRegisterCombatProducer(
    UActorComponent* Producer)
{
    return RegisterCombatProducer(Producer);
}

bool UCT_CombatSubsystem::DebugUnregisterCombatProducer(
    UActorComponent* Producer)
{
    return UnregisterCombatProducer(Producer);
}

bool UCT_CombatSubsystem::DebugBeginCombatCollectionEpoch()
{
    return BeginCombatCollectionEpoch();
}

bool UCT_CombatSubsystem::DebugEndCombatCollectionEpoch()
{
    return EndCombatCollectionEpoch();
}

bool UCT_CombatSubsystem::DebugMarkCombatProducerComplete(
    UActorComponent* Producer,
    int64 EpochId)
{
    if (EpochId <= 0)
    {
        return false;
    }

    return MarkCombatProducerComplete(
        Producer,
        static_cast<uint64>(EpochId));
}

int64 UCT_CombatSubsystem::DebugGetCombatCollectionEpochId() const
{
    return static_cast<int64>(GetCombatCollectionEpochId());
}

int32 UCT_CombatSubsystem::DebugGetRegisteredCombatProducerCount() const
{
    return GetRegisteredCombatProducerCount();
}

int32 UCT_CombatSubsystem::DebugGetOutstandingCombatProducerCount() const
{
    return GetOutstandingCombatProducerCount();
}

bool UCT_CombatSubsystem::DebugIsCombatCollectionEpochOpen() const
{
    return IsCombatCollectionEpochOpen();
}

bool UCT_CombatSubsystem::WithdrawCombatProducer(
    UActorComponent* Producer)
{
    if (!Producer)
    {
        return false;
    }

    const int32 RemovedFromRegistry =
        RegisteredCombatProducers.RemoveAll(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return Entry.Get() == Producer;
            });

    const int32 RemovedFromOutstanding =
        OutstandingCombatProducers.RemoveAll(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return Entry.Get() == Producer;
            });

    if (RemovedFromOutstanding > 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("CombatSubsystem: Producer withdrew during epoch %llu"),
            static_cast<unsigned long long>(CombatCollectionEpochId));
    }

    return RemovedFromRegistry > 0 ||
        RemovedFromOutstanding > 0;
}

int32 UCT_CombatSubsystem::PruneInvalidCombatProducers()
{
    const int32 RemovedRegistered =
        RegisteredCombatProducers.RemoveAll(
            [](const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return !Entry.IsValid();
            });

    const int32 RemovedOutstanding =
        OutstandingCombatProducers.RemoveAll(
            [](const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return !Entry.IsValid();
            });

    if (RemovedOutstanding > 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("CombatSubsystem: Pruned %d invalid outstanding producers"),
            RemovedOutstanding);
    }

    return RemovedRegistered + RemovedOutstanding;
}

bool UCT_CombatSubsystem::DebugWithdrawCombatProducer(
    UActorComponent* Producer)
{
    return WithdrawCombatProducer(Producer);
}

int32 UCT_CombatSubsystem::DebugPruneInvalidCombatProducers()
{
    return PruneInvalidCombatProducers();
}

bool UCT_CombatSubsystem::SubmitRecoveryEventFromProducer(
    UActorComponent* Producer,
    uint64 EpochId,
    UCT_RecoveryComponent* Target,
    const FCT_RecoveryArbitrationEvent& Event)
{
    if (!bCombatCollectionEpochOpen)
    {
        return false;
    }

    if (EpochId != CombatCollectionEpochId)
    {
        return false;
    }

    if (!IsValid(Producer) || !IsValid(Target))
    {
        return false;
    }

    const bool bProducerRegistered =
        RegisteredCombatProducers.ContainsByPredicate(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return Entry.Get() == Producer;
            });

    if (!bProducerRegistered)
    {
        return false;
    }

    const bool bProducerOutstanding =
        OutstandingCombatProducers.ContainsByPredicate(
            [Producer](
                const TWeakObjectPtr<UActorComponent>& Entry)
            {
                return Entry.Get() == Producer;
            });

    if (!bProducerOutstanding)
    {
        return false;
    }

    return SubmitRecoveryEvent(Target, Event);
}

bool UCT_CombatSubsystem::
DebugSubmitRecoveryDisruptionFromProducer(
    UActorComponent* Producer,
    int64 EpochId,
    UCT_RecoveryComponent* Target,
    float Amount)
{
    if (EpochId <= 0 ||
        !IsValid(Target) ||
        !FMath::IsFinite(Amount) ||
        Amount <= 0.0f)
    {
        return false;
    }

    FCT_RecoveryArbitrationEvent Event;
    Event.Type =
        ECT_RecoveryEventType::OrdinaryDisruption;

    Event.RecoveryAttemptId =
        Target->GetRecoveryAttemptId();

    Event.EventTime =
        Target->GetDebugGameplayTime();

    Event.DisruptionAmount = Amount;

    return SubmitRecoveryEventFromProducer(
        Producer,
        static_cast<uint64>(EpochId),
        Target,
        Event);
}
