// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/CT_ScheduleEntry.h"
#include "Time/CT_TimeTypes.h"
#include "CT_NPCScheduleComponent.generated.h"

class UCT_NPCSchedule;
class UCT_TimeSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnScheduleChanged,
	const FCTScheduleEntry&, NewSchedule);

UCLASS( ClassGroup=(CT), meta=(BlueprintSpawnableComponent) )
class CHASINGTWILIGHT_API UCT_NPCScheduleComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UCT_NPCScheduleComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleTimeUpdated(
		int32 Day,
		int32 Minutes,
		ECT_TimeBlocks TimeBlock);

	void UpdateCurrentSchedule(ECT_TimeBlocks TimeBlock);


public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Schedule")
	TObjectPtr<UCT_NPCSchedule> Schedule;

	UPROPERTY(BlueprintReadOnly, Category = "CT|Schedule")
	FCTScheduleEntry CurrentSchedule;

	UPROPERTY(BlueprintAssignable)
	FOnScheduleChanged OnScheduleChanged;
		
};
