
#pragma once

#include "CoreMinimal.h"
#include "CT_RecoveryArbitrationTypes.generated.h"

UENUM(BlueprintType)
enum class ECT_RecoveryEventType : uint8
{
    CancelReservation,
    ResolveReservedEffect,
    CreateReservation,
    OrdinaryDisruption,
    ReservationExpiration,
    RecoveryDeadline
};

USTRUCT(BlueprintType)
struct FCT_RecoveryArbitrationEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    ECT_RecoveryEventType Type =
        ECT_RecoveryEventType::RecoveryDeadline;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    int32 ReservationId = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    int32 RecoveryAttemptId = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    double EventTime = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    float DisruptionAmount = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    float ReservationLifetimeSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Recovery|Arbitration")
    int64 SequenceNumber = 0;
};
