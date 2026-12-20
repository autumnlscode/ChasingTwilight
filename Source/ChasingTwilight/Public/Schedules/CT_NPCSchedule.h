// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/CT_ScheduleEntry.h"
#include "CT_NPCSchedule.generated.h"

/**
 * 
 */
UCLASS(BlueprintType)
class CHASINGTWILIGHT_API UCT_NPCSchedule : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Schedule")
	TArray<FCTScheduleEntry> Entries;
};
