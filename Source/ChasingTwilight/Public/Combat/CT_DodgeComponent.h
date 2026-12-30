
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CT_DodgeComponent.generated.h"

UENUM(BlueprintType)
enum class ECT_DodgePhase : uint8
{
    Ready UMETA(DisplayName = "Ready"),
    Startup UMETA(DisplayName = "Startup"),
    Evasion UMETA(DisplayName = "Evasion"),
    Recovery UMETA(DisplayName = "Recovery"),
    Cooldown UMETA(DisplayName = "Cooldown")
};

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class CHASINGTWILIGHT_API UCT_DodgeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCT_DodgeComponent();

    UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
    bool CanDodge() const;

    UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
    bool IsInvulnerable() const;


    UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
    ECT_DodgePhase GetDodgePhase() const
    {
        return DodgePhase;
    }


    UFUNCTION(BlueprintCallable, Category = "Combat|Dodge")
    bool TryDodge(FVector2D MovementInput);



protected:

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly,
        Category = "Combat|Dodge")
    ECT_DodgePhase DodgePhase = ECT_DodgePhase::Ready;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Dodge",
        meta = (ClampMin = "0.0"))
    float StartupDuration = 0.05f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Dodge",
        meta = (ClampMin = "0.0"))
    float EvasionDuration = 0.25f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Dodge",
        meta = (ClampMin = "0.0"))
    float RecoveryDuration = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Dodge",
        meta = (ClampMin = "0.0"))
    float DodgeDistance = 350.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Combat|Dodge",
        meta = (ClampMin = "0.0"))
    float DodgeCooldown = 0.5f;

    virtual void TickComponent(
        float DeltaTime,
        ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction
    ) override;


private:

    FTimerHandle DodgePhaseTimerHandle;

    void BeginEvasion();
    void BeginRecovery();
    void BeginCooldown();
    void FinishCooldown();

    FVector DodgeDirection = FVector::ZeroVector;


    bool CaptureDodgeDirection(const FVector2D& MovementInput);
    float DodgeDistanceTravelled = 0.0f;
    void UpdateDodgeMovement(float DeltaTime);

    void SetWalkingInputBlocked(bool bBlocked);

    bool bWalkingInputBlocked = false;

};
