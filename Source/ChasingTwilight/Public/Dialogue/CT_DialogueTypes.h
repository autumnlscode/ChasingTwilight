#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Core/Conditions/CT_ConditionTypes.h"
#include "CT_DialogueTypes.generated.h"

class UCT_DialogueDataAsset;
class UCT_QuestDataAsset;


UENUM(BlueprintType)
enum class ECT_DialogueSideEffectType : uint8
{
	AddFlagTag    UMETA(DisplayName = "Add Flag Tag"),
	RemoveFlagTag UMETA(DisplayName = "Remove Flag Tag"),

	StartQuest UMETA(DisplayName = "Start Quest"),
	ReportQuestEvent UMETA(DisplayName = "Report Quest Event"),
};

USTRUCT(BlueprintType)
struct FCT_DialogueSideEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	ECT_DialogueSideEffectType Type =
		ECT_DialogueSideEffectType::AddFlagTag;

	// Used by AddFlagTag, RemoveFlagTag, and ReportQuestEvent.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FGameplayTag Tag;

	// Used by StartQuest.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FName QuestId = NAME_None;


	// Preferred quest reference for StartQuest.
	// The runtime will resolve this asset's QuestId.
	UPROPERTY(EditAnywhere, BlueprintReadWrite,
		Category = "CT|Dialogue",
		meta = (EditCondition = "Type == ECT_DialogueSideEffectType::StartQuest",
			EditConditionHides))
	TObjectPtr<UCT_QuestDataAsset> QuestAsset = nullptr;

};

USTRUCT(BlueprintType)
struct FCT_DialogueNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FName NodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FText LineText;

	// Multiple groups = AND between groups
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	TArray<FCT_ConditionGroup> ConditionGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	TArray<FCT_DialogueSideEffect> SideEffects;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FName NextNodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CT|Dialogue")
	FName FallbackNodeId = NAME_None;
};

USTRUCT(BlueprintType)
struct FCT_DialogueSessionState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	TObjectPtr<UCT_DialogueDataAsset> Asset = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	TWeakObjectPtr<AActor> Speaker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	TWeakObjectPtr<AActor> Interactor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	FName CurrentNodeId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	bool bInDialogue = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CT|Dialogue")
	bool bAwaitingClose = false;

};