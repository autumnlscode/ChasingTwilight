
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Quest/CT_QuestTypes.h"
#include "CT_QuestSubsystem.generated.h"

class UCT_QuestDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FCT_OnQuestStateChanged,
    FName, QuestId,
    ECT_QuestStatus, NewStatus
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(
    FCT_OnLoopQuestsReset
);

UCLASS(Blueprintable)
class CHASINGTWILIGHT_API UCT_QuestSubsystem
    : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(
        FSubsystemCollectionBase& Collection
    ) override;

    // Register an authored quest definition.
    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    bool RegisterQuest(UCT_QuestDataAsset* QuestAsset);


    UFUNCTION(BlueprintPure, Category = "CT|Quest")
    bool IsQuestRegistered(FName QuestId) const;

    // Activate a registered quest.
    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    bool StartQuest(FName QuestId);

    // Report an event to progress matching active objectives.
    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    void ReportQuestEvent(FGameplayTag EventTag);

    UFUNCTION(BlueprintPure, Category = "CT|Quest")
    ECT_QuestStatus GetQuestStatus(FName QuestId) const;

    // Returns false if the quest has no runtime state.
    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    bool GetQuestState(
        FName QuestId,
        FCT_QuestRuntimeState& OutState
    ) const;

    UFUNCTION(BlueprintPure, Category = "CT|Quest")
    bool IsQuestCompleted(FName QuestId) const;

    // Reset only quests configured to reset each loop.
    UFUNCTION(BlueprintCallable, Category = "CT|Quest")
    void ResetLoopQuests();

    UPROPERTY(BlueprintAssignable, Category = "CT|Quest")
    FCT_OnQuestStateChanged OnQuestStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "CT|Quest")
    FCT_OnLoopQuestsReset OnLoopQuestsReset;


private:

    // Strong references keep registered definitions available.
    UPROPERTY()
    TMap<FName, TObjectPtr<UCT_QuestDataAsset>> RegisteredQuests;

    UPROPERTY()
    TMap<FName, FCT_QuestRuntimeState> QuestStates;

    bool IsValidQuestDefinition(
        const UCT_QuestDataAsset* QuestAsset
    ) const;
};
