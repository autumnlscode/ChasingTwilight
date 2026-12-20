// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Time/CT_TimeBlocks.h"
#include "GameplayTagContainer.h"
#include "UObject/Class.h"
#include "CT_ScheduleEntry.generated.h"

USTRUCT(BlueprintType)
struct FCTScheduleEntry
{
	GENERATED_BODY();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ECT_TimeBlocks TimeBlock;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag LocationTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Routine;

	UPROPERTY(EditAnywhere)
	bool bRequired = true;
};
