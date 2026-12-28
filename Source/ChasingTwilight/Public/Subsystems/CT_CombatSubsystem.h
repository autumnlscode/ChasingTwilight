#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/Recovery/CT_RecoveryArbitrationTypes.h"
#include "CT_CombatSubsystem.generated.h"

    class UCT_RecoveryComponent;
    class UActorComponent;


    UCLASS()
        class CHASINGTWILIGHT_API UCT_CombatSubsystem : public UWorldSubsystem
    {
        GENERATED_BODY()

    public:
        virtual void Initialize(
            FSubsystemCollectionBase& Collection) override;

        virtual void Deinitialize() override;

        bool RegisterRecoveryComponent(
            UCT_RecoveryComponent* Component);

        bool UnregisterRecoveryComponent(
            UCT_RecoveryComponent* Component);

        int32 GetRegisteredRecoveryComponentCount() const;

        bool SubmitRecoveryEvent(
            UCT_RecoveryComponent* Target,
            const FCT_RecoveryArbitrationEvent& Event);

        int32 GetPendingRecoveryEventCount() const;

        int32 DeliverPendingRecoveryEvents();

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
        bool DebugSubmitOrdinaryRecoveryDisruption(
            UCT_RecoveryComponent* Target,
            float Amount);

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
        bool DebugSubmitRecoveryReservationCreation(
            UCT_RecoveryComponent* Target,
            float LifetimeSeconds);

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
        int32 DebugDeliverPendingRecoveryEvents();

        UFUNCTION(BlueprintPure, Category = "Combat|Debug")
        int32 DebugGetPendingRecoveryEventCount() const;

        bool BeginCombatCollectionEpoch();

        bool EndCombatCollectionEpoch();

        bool IsCombatCollectionEpochOpen() const;

        uint64 GetCombatCollectionEpochId() const;

        bool RegisterCombatProducer(UActorComponent* Producer);

        bool UnregisterCombatProducer(UActorComponent* Producer);

        bool MarkCombatProducerComplete(
            UActorComponent* Producer,
            uint64 EpochId);

        int32 GetRegisteredCombatProducerCount() const;

        int32 GetOutstandingCombatProducerCount() const;

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugRegisterCombatProducer(UActorComponent* Producer);

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugUnregisterCombatProducer(UActorComponent* Producer);

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugBeginCombatCollectionEpoch();

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugEndCombatCollectionEpoch();

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugMarkCombatProducerComplete(
            UActorComponent* Producer,
            int64 EpochId);

        UFUNCTION(BlueprintPure, Category = "Combat|Debug|Collection")
        int64 DebugGetCombatCollectionEpochId() const;

        UFUNCTION(BlueprintPure, Category = "Combat|Debug|Collection")
        int32 DebugGetRegisteredCombatProducerCount() const;

        UFUNCTION(BlueprintPure, Category = "Combat|Debug|Collection")
        int32 DebugGetOutstandingCombatProducerCount() const;

        UFUNCTION(BlueprintPure, Category = "Combat|Debug|Collection")
        bool DebugIsCombatCollectionEpochOpen() const;


        bool WithdrawCombatProducer(UActorComponent* Producer);

        int32 PruneInvalidCombatProducers();

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        bool DebugWithdrawCombatProducer(UActorComponent* Producer);

        UFUNCTION(BlueprintCallable, Category = "Combat|Debug|Collection")
        int32 DebugPruneInvalidCombatProducers();

        bool SubmitRecoveryEventFromProducer(
            UActorComponent* Producer,
            uint64 EpochId,
            UCT_RecoveryComponent* Target,
            const FCT_RecoveryArbitrationEvent& Event);

        UFUNCTION(BlueprintCallable,
            Category = "Combat|Debug|Collection")
        bool DebugSubmitRecoveryDisruptionFromProducer(
            UActorComponent* Producer,
            int64 EpochId,
            UCT_RecoveryComponent* Target,
            float Amount);


    private:
        UPROPERTY(Transient)
        TArray<TWeakObjectPtr<UCT_RecoveryComponent>>
            RegisteredRecoveryComponents;

        struct FPendingRecoveryEvent
        {
            TWeakObjectPtr<UCT_RecoveryComponent> Target;
            FCT_RecoveryArbitrationEvent Event;
        };

        TArray<FPendingRecoveryEvent> PendingRecoveryEvents;

        bool bCombatCollectionEpochOpen = false;

        uint64 CombatCollectionEpochId = 0;

        TArray<TWeakObjectPtr<UActorComponent>>
            RegisteredCombatProducers;

        TArray<TWeakObjectPtr<UActorComponent>>
            OutstandingCombatProducers;

    };


