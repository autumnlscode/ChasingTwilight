
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CT_QuestRegistry.generated.h"

class UCT_QuestDataAsset;

UCLASS(BlueprintType)
class CHASINGTWILIGHT_API UCT_QuestRegistry
    : public UDataAsset
{
    GENERATED_BODY()

public:

    // Authoritative list of quest definitions.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
        Category = "CT|Quest")
    TArray<TObjectPtr<UCT_QuestDataAsset>> Quests;

    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    bool ValidateRegistry() const;

};
