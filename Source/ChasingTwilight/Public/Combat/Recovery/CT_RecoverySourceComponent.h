
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_RecoverySourceComponent.generated.h"

UENUM(BlueprintType)
enum class ECT_RecoverySourceMode : uint8
{
    Sustaining,
    OneShot
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(
    FCT_OnRecoverySourceInvalidated
);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_RecoverySourceComponent
    : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_RecoverySourceComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Recovery|Source")
    ECT_RecoverySourceMode SourceMode =
        ECT_RecoverySourceMode::Sustaining;

    UPROPERTY(BlueprintAssignable,
        Category = "Recovery|Source")
    FCT_OnRecoverySourceInvalidated OnSourceInvalidated;

    UFUNCTION(BlueprintPure, Category = "Recovery|Source")
    bool IsSourceValid() const;

    UFUNCTION(BlueprintCallable, Category = "Recovery|Source")
    bool InvalidateSource();
    
    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

private:
    UPROPERTY(VisibleInstanceOnly,
        Category = "Recovery|Source")
    bool bSourceValid = true;
};
