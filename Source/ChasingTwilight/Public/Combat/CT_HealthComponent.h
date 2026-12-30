
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_HealthComponent.generated.h"

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_HealthComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_HealthComponent();

    UFUNCTION(BlueprintCallable, Category = "Combat|Health")
    float ApplyDamage(float Amount);

    UFUNCTION(BlueprintPure, Category = "Combat|Health")
    bool IsDefeated() const;

    UFUNCTION(BlueprintPure, Category = "Combat|Health")
    float GetCurrentHealth() const { return CurrentHealth; }

    UFUNCTION(BlueprintPure, Category = "Combat|Health")
    float GetMaxHealth() const { return MaxHealth; }

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Health",
        meta = (ClampMin = "0.0"))
    float MaxHealth = 100.0f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Combat|Health")
    float CurrentHealth = 100.0f;
};
