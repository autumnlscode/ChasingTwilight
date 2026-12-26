
#pragma once

#include "CoreMinimal.h"
#include "CT_RecoveryReservationTypes.generated.h"

UENUM(BlueprintType)
enum class ECT_ReservationState : uint8
{
    Active,
    Resolved,
    Cancelled,
    Expired
};

USTRUCT(BlueprintType)
struct FCT_InterruptionReservation
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Reservation")
    int32 ReservationId = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Reservation")
    int32 RecoveryAttemptId = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Reservation")
    ECT_ReservationState State =
        ECT_ReservationState::Active;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Reservation")
    double CommitmentTime = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Reservation")
    double ExpirationTime = 0.0;
};
