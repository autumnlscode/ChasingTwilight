
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_EnemyCombatComponent.generated.h"

class AActor;
class UPrimitiveComponent;

UENUM(BlueprintType)
enum class ECT_EnemyAttackPhase : uint8
{
    Ready UMETA(DisplayName = "Ready"),
    Windup UMETA(DisplayName = "Windup"),
    Recovery UMETA(DisplayName = "Recovery"),
    Cooldown UMETA(DisplayName = "Cooldown")
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FCT_OnEnemyAttackWindupStarted,
    FVector, StrikeLocation,
    float, Duration
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FCT_OnEnemyAttackStrike,
    FVector, StrikeLocation
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(
    FCT_OnEnemyAttackCancelled
);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_EnemyCombatComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_EnemyCombatComponent();

    UFUNCTION(BlueprintCallable, Category = "Combat|Enemy")
    void SetCombatTarget(AActor* NewTarget);

    UFUNCTION(BlueprintCallable, Category = "Combat|Enemy")
    void ClearCombatTarget();

    UPROPERTY(BlueprintAssignable, Category = "Combat|Enemy|Presentation")
    FCT_OnEnemyAttackWindupStarted OnAttackWindupStarted;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Enemy|Presentation")
    FCT_OnEnemyAttackStrike OnAttackStrike;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Enemy|Presentation")
    FCT_OnEnemyAttackCancelled OnAttackCancelled;


protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy",
        meta = (ClampMin = "0.0"))
    float AttackRange = 175.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy",
        meta = (ClampMin = "0.0"))
    float AttackDamage = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.0"))
    float MoveSpeed = 200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.0"))
    float StopDistance = 150.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.01"))
    float PursuitUpdateInterval = 0.05f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly,
        Category = "Combat|Enemy|Attack")
    ECT_EnemyAttackPhase AttackPhase = ECT_EnemyAttackPhase::Ready;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Enemy|Attack",
        meta = (ClampMin = "0.0"))
    float WindupDuration = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Enemy|Attack",
        meta = (ClampMin = "0.0"))
    float RecoveryDuration = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Enemy|Attack",
        meta = (ClampMin = "0.0"))
    float AttackCooldown = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Enemy|Attack",
        meta = (ClampMin = "0.0"))
    float StrikeRadius = 90.0f;

   
private:
    UPROPERTY()
    TObjectPtr<AActor> CombatTarget = nullptr;

    FTimerHandle AttackTimerHandle;

    void TryAttack();
    void StopAttacking();

    FTimerHandle PursuitTimerHandle;

    double LastPursuitUpdateTime = 0.0;

    void UpdatePursuit();
    void StopPursuit();

    UFUNCTION()
    void HandleDetectionBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    UFUNCTION()
    void HandleDetectionEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex
    );

    FVector LockedStrikeLocation = FVector::ZeroVector;

    FTimerHandle AttackPhaseTimerHandle;

    void BeginAttackWindup();
    void ExecuteCommittedStrike();
    void FinishAttackRecovery();
    void FinishAttackCooldown();
    void ResetAttackState();


};
