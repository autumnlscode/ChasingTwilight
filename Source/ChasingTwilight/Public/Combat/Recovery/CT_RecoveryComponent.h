#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Templates/Function.h"
#include "Combat/Recovery/CT_RecoverySourceComponent.h"
#include "Combat/Recovery/CT_RecoveryReservationTypes.h"
#include "CT_RecoveryComponent.generated.h"


class UCT_RecoverySourceComponent;

UENUM(BlueprintType)
enum class ECT_RecoveryPhase : uint8
{
    Inactive,
    Incapacitated,
    Recovering,
    PendingResolution,
    Interrupted,
    Completed
};

USTRUCT(BlueprintType)
struct FCT_RecoveryConfig
{
    GENERATED_BODY()

    // Zero means unconfigured, not an approved gameplay value.

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
    int32 MaxOpportunities = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
    float DurationSeconds = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
    float DisruptionThreshold = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
    float HealthRestoration = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FCT_OnRecoveryPhaseChanged,
    ECT_RecoveryPhase, NewPhase
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FCT_OnRecoveryDisruptionChanged,
    float, NewDisruption
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FCT_OnRecoveryCompleted,
    float, HealthToRestore
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(
    FCT_OnRecoveryInterrupted
);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_RecoveryComponent
    : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_RecoveryComponent();

    virtual void BeginPlay() override;

    virtual void TickComponent(
        float DeltaTime,
        ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction
    ) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
    FCT_RecoveryConfig Config;

    UPROPERTY(BlueprintAssignable, Category = "Recovery|Events")
    FCT_OnRecoveryPhaseChanged OnPhaseChanged;

    UPROPERTY(BlueprintAssignable, Category = "Recovery|Events")
    FCT_OnRecoveryDisruptionChanged OnDisruptionChanged;

    UPROPERTY(BlueprintAssignable, Category = "Recovery|Events")
    FCT_OnRecoveryCompleted OnRecoveryCompleted;

    UPROPERTY(BlueprintAssignable, Category = "Recovery|Events")
    FCT_OnRecoveryInterrupted OnRecoveryInterrupted;

    UFUNCTION(BlueprintCallable, Category = "Recovery")
    bool InitializeIncapacitated();

    UFUNCTION(BlueprintCallable, Category = "Recovery")
    bool BeginRecovery();

    // Debug/prototype entry point only.
    // Production callers must supply validated combat effects.
    UFUNCTION(BlueprintCallable, Category = "Recovery|Debug")
    bool DebugAddDisruption(float Amount);

    UFUNCTION(BlueprintCallable, Category = "Recovery|Debug")
    bool DebugInterrupt();

    UFUNCTION(BlueprintCallable, Category = "Recovery|Debug")
    void EvaluateRecoveryDeadline();

    UFUNCTION(BlueprintPure, Category = "Recovery")
    ECT_RecoveryPhase GetPhase() const
    {
        return Phase;
    }

    UFUNCTION(BlueprintPure, Category = "Recovery")
    int32 GetRemainingOpportunities() const
    {
        return RemainingOpportunities;
    }

    UFUNCTION(BlueprintPure, Category = "Recovery")
    float GetDisruption() const
    {
        return Disruption;
    }

    UFUNCTION(BlueprintPure, Category = "Recovery")
    int32 GetAttemptId() const
    {
        return AttemptId;
    }

    // C++ test seam. Not exposed to Blueprint.
    void SetTestClock(TFunction<double()> InClock);
    void ClearTestClock();


    UFUNCTION(BlueprintCallable, Category = "Recovery|Source")
    bool AssignRecoverySource(
        UCT_RecoverySourceComponent* NewSource
    );

    UFUNCTION(BlueprintPure, Category = "Recovery|Source")
    UCT_RecoverySourceComponent* GetRecoverySource() const
    {
        return RecoverySource.Get();
    }

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

    bool bHasAssignedSourceDependency = false;

    UFUNCTION(BlueprintCallable, Category = "Recovery|Reservation")
    bool DebugCreateReservation(
        float LifetimeSeconds,
        int32& OutReservationId
    );

    UFUNCTION(BlueprintCallable, Category = "Recovery|Reservation")
    bool DebugCancelReservation(
        int32 ReservationId
    );

    UFUNCTION(BlueprintPure, Category = "Recovery|Reservation")
    bool GetReservation(
        int32 ReservationId,
        FCT_InterruptionReservation& OutReservation
    ) const;

    UFUNCTION(BlueprintPure, Category = "Recovery|Reservation")
    int32 GetActiveReservationCount() const;

    UFUNCTION(BlueprintPure, Category = "Recovery|Debug")
    double GetDebugGameplayTime() const;

    UFUNCTION(BlueprintCallable, Category = "Recovery|Reservation|Debug")
    bool DebugResolveReservedEffect(
        int32 ReservationId,
        float DisruptionAmount
    );


private:
    UPROPERTY(VisibleInstanceOnly, Category = "Recovery|State")
    ECT_RecoveryPhase Phase = ECT_RecoveryPhase::Inactive;

    UPROPERTY(VisibleInstanceOnly, Category = "Recovery|State")
    int32 RemainingOpportunities = 0;

    UPROPERTY(VisibleInstanceOnly, Category = "Recovery|State")
    int32 AttemptId = 0;

    UPROPERTY(VisibleInstanceOnly, Category = "Recovery|State")
    float Disruption = 0.0f;

    double RecoveryDeadline = 0.0;

    TFunction<double()> TestClock;

    double GetRecoveryTime() const;
    bool IsConfigValid() const;
    void ChangePhase(ECT_RecoveryPhase NewPhase);
    void FinalizeInterrupted();
    void FinalizeCompleted();



    UPROPERTY()
    TObjectPtr<UCT_RecoverySourceComponent> RecoverySource = nullptr;

    UFUNCTION()
    void HandleRecoverySourceInvalidated();

    void UnbindRecoverySource();
    bool CanBeginRecoveryFromSource() const;


    UPROPERTY()
    TWeakObjectPtr<UCT_RecoverySourceComponent>
        AttemptSource;

    ECT_RecoverySourceMode AttemptSourceMode =
        ECT_RecoverySourceMode::Sustaining;

    bool bAttemptHasSource = false;

    void CaptureAttemptSource();
    void ClearAttemptSource();
    bool IsActiveSustainingSourceValid() const;


    UPROPERTY(Transient)
    TArray<FCT_InterruptionReservation> Reservations;

    int32 NextReservationId = 1;

    FCT_InterruptionReservation* FindReservationMutable(
        int32 ReservationId
    );

    const FCT_InterruptionReservation* FindReservationInternal(
        int32 ReservationId
    ) const;


    bool HasEligibleActiveReservations(double Now) const;

    void ExpireOverdueReservations(double Now);

    void EvaluatePendingResolution();

};
