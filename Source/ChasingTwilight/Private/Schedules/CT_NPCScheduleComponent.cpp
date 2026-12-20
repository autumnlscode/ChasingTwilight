// Fill out your copyright notice in the Description page of Project Settings.


#include "Schedules/CT_NPCScheduleComponent.h"
#include "Schedules/CT_NPCSchedule.h"
#include "Subsystems/CT_TimeSubsystem.h"


// Sets default values for this component's properties
UCT_NPCScheduleComponent::UCT_NPCScheduleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}


// Called when the game starts
void UCT_NPCScheduleComponent::BeginPlay()
{
	Super::BeginPlay();

    if (UGameInstance* GI = GetWorld()->GetGameInstance())
    {
        if (UCT_TimeSubsystem* TimeSubsystem =
            GI->GetSubsystem<UCT_TimeSubsystem>())
        {
            TimeSubsystem->OnTimeUpdated.AddDynamic(
                this,
                &UCT_NPCScheduleComponent::HandleTimeUpdated);

            UpdateCurrentSchedule(
                TimeSubsystem->GetTimeBlock());
        }
    }
	
}


// Called every frame
void UCT_NPCScheduleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UCT_NPCScheduleComponent::HandleTimeUpdated(
    int32 Day,
    int32 Minutes,
    ECT_TimeBlocks TimeBlock)
{
    UpdateCurrentSchedule(TimeBlock);
}

void UCT_NPCScheduleComponent::UpdateCurrentSchedule(
    ECT_TimeBlocks TimeBlock)
{
    if (!Schedule)
    {
        return;
    }

    for (const FCTScheduleEntry& Entry : Schedule->Entries)
    {
        if (Entry.TimeBlock == TimeBlock)
        {
            CurrentSchedule = Entry;
            OnScheduleChanged.Broadcast(CurrentSchedule);

            UE_LOG(LogTemp, Log,
                TEXT("%s -> %s"),
                *GetOwner()->GetName(),
                *CurrentSchedule.LocationTag.ToString());

            return;
        }
    }
}