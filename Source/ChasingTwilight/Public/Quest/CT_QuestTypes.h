
#pragma once

#include "GameplayTagContainer.h"
#include "CoreMinimal.h"
#include "CT_QuestTypes.generated.h"

// Determines what happens to quest progress when a time loop resets.
UENUM(BlueprintType)
enum class ECT_QuestPersistence : uint8
{
    ResetEachLoop UMETA(DisplayName = "Reset Each Loop"),
    PersistAcrossLoops UMETA(DisplayName = "Persist Across Loops")
};

// The current lifecycle state of a quest.
UENUM(BlueprintType)
enum class ECT_QuestStatus : uint8
{
    NotStarted UMETA(DisplayName = "Not Started"),
    Active UMETA(DisplayName = "Active"),
    Completed UMETA(DisplayName = "Completed")
};

// One objective in a quest definition.
USTRUCT(BlueprintType)
struct FCT_QuestObjectiveDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Quest")
    FName ObjectiveId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Quest")
    FText Description;

    // Gameplay event that advances this objective.
    // Example: CT.Quest.Event.SpokeToSofia
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Quest")
    FGameplayTag EventTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Quest",
        meta = (ClampMin = "1", UIMin = "1"))
    int32 RequiredCount = 1;
};

// Mutable progress for an individual objective.
USTRUCT(BlueprintType)
struct FCT_QuestObjectiveProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    FName ObjectiveId = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    int32 CurrentCount = 0;
};

// Mutable state for an entire quest.
USTRUCT(BlueprintType)
struct FCT_QuestRuntimeState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    FName QuestId = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    ECT_QuestStatus Status = ECT_QuestStatus::NotStarted;

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    int32 CurrentObjectiveIndex = 0;

    UPROPERTY(BlueprintReadOnly, Category = "CT|Quest")
    TArray<FCT_QuestObjectiveProgress> ObjectiveProgress;
};
