
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_EnemyCombatComponent.generated.h"

class AActor;
class UPrimitiveComponent;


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

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy",
        meta = (ClampMin = "0.0"))
    float AttackRange = 175.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy",
        meta = (ClampMin = "0.0"))
    float AttackDamage = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy",
        meta = (ClampMin = "0.01"))
    float AttackCooldown = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.0"))
    float MoveSpeed = 200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.0"))
    float StopDistance = 150.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Enemy|Movement",
        meta = (ClampMin = "0.01"))
    float PursuitUpdateInterval = 0.05f;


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


};
