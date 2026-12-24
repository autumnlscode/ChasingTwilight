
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
    if (Phase != ECT_RecoveryPhase::Recovering)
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
    float Amount)
{
    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return false;
    }

    if (!FMath::IsFinite(Amount) || Amount <= 0.0f)
    {
        return false;
    }

    // Reject late events in this preliminary evaluator.
    // Exact-boundary batching is implemented in a later pass.
    if (GetRecoveryTime() > RecoveryDeadline)
    {
        EvaluateRecoveryDeadline();
        return false;
    }

    Disruption += Amount;
    OnDisruptionChanged.Broadcast(Disruption);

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
    if (Phase != ECT_RecoveryPhase::Recovering)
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
    if (Phase != ECT_RecoveryPhase::Recovering)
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
    if (Phase != ECT_RecoveryPhase::Recovering)
    {
        return;
    }

    // A sustaining source must still be valid.
    if (!IsActiveSustainingSourceValid())
    {
        FinalizeInterrupted();
        return;
    }


    if (GetRecoveryTime() >= RecoveryDeadline)
    {
        FinalizeCompleted();
    }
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
