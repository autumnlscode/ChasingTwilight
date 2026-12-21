
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Quest/CT_QuestTypes.h"
#include "CT_QuestDataAsset.generated.h"

UCLASS(BlueprintType)
class CHASINGTWILIGHT_API UCT_QuestDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // Stable identifier. Do not change after quests are released.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|Quest")
    FName QuestId = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|Quest")
    FText QuestTitle;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|Quest",
        meta = (MultiLine = "true"))
    FText Description;

    // Controls whether quest progress survives a time-loop reset.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|Quest")
    ECT_QuestPersistence Persistence =
        ECT_QuestPersistence::ResetEachLoop;

    // Objectives are completed sequentially, in array order.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|Quest")
    TArray<FCT_QuestObjectiveDefinition> Objectives;
};
