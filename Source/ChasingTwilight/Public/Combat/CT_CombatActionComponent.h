
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_CombatActionComponent.generated.h"

UENUM(BlueprintType)
enum class ECT_CombatActionPhase : uint8
{
    Ready,
    Startup,
    Active,
    Recovery
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FCT_OnCombatActionPhaseChanged,
    ECT_CombatActionPhase, OldPhase,
    ECT_CombatActionPhase, NewPhase
);

UCLASS(ClassGroup = (ChasingTwilight), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_CombatActionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_CombatActionComponent();

    UFUNCTION(BlueprintCallable, Category = "CT|Combat")
    bool RequestLightAttack();

    UFUNCTION(BlueprintPure, Category = "CT|Combat")
    ECT_CombatActionPhase GetCurrentPhase() const
    {
        return CurrentPhase;
    }

    UPROPERTY(BlueprintAssignable, Category = "CT|Combat")
    FCT_OnCombatActionPhaseChanged OnPhaseChanged;

    UFUNCTION(BlueprintCallable, Category = "CT|Combat")
    bool InterruptCurrentAction();


protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(VisibleAnywhere, Category = "CT|Combat")
    ECT_CombatActionPhase CurrentPhase = ECT_CombatActionPhase::Ready;

    UPROPERTY(EditDefaultsOnly, Category = "CT|Combat|Debug")
    float StartupDuration = 0.15f;

    UPROPERTY(EditDefaultsOnly, Category = "CT|Combat|Debug")
    float ActiveDuration = 0.12f;

    UPROPERTY(EditDefaultsOnly, Category = "CT|Combat|Debug")
    float RecoveryDuration = 0.25f;

    FTimerHandle PhaseTimerHandle;

    void SetPhase(ECT_CombatActionPhase NewPhase);
    void EnterActive();
    void EnterRecovery();
    void FinishAction();

    uint64 ActionGeneration = 0;

};
