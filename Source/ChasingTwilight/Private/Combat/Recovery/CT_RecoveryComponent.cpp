
#include "Combat/Recovery/CT_RecoveryComponent.h"

#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"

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

    if (RemainingOpportunities <= 0
        || !IsConfigValid())
    {
        return false;
    }

    --RemainingOpportunities;
    ++AttemptId;

    Disruption = 0.0f;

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
