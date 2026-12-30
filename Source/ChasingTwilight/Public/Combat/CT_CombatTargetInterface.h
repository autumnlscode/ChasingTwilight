
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CT_CombatTargetInterface.generated.h"

class AActor;

UINTERFACE(BlueprintType)
class UCT_CombatTargetInterface : public UInterface
{
    GENERATED_BODY()
};

class CHASINGTWILIGHT_API ICT_CombatTargetInterface
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
    void RegisterCombatHit(AActor* Attacker, float DamageAmount);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
    bool CanReceiveCombatHit() const;
};
