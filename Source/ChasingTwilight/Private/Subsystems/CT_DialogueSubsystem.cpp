#include "Subsystems/CT_DialogueSubsystem.h"
#include "Dialogue/CT_DialogueDataAsset.h"
#include "Quest/CT_QuestDataAsset.h"
#include "Subsystems/CT_FlagSubsystem.h"
#include "Subsystems/CT_TimeSubsystem.h"
#include "Subsystems/CT_QuestSubsystem.h"
#include "Subsystems/CT_SubsystemManagerSubsystem.h"

void UCT_DialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency(UCT_TimeSubsystem::StaticClass());
	Collection.InitializeDependency(UCT_FlagSubsystem::StaticClass());
	Collection.InitializeDependency(UCT_SubsystemManagerSubsystem::StaticClass());

	TimeSubsystem = GetGameInstance()->GetSubsystem<UCT_TimeSubsystem>();
	FlagSubsystem = GetGameInstance()->GetSubsystem<UCT_FlagSubsystem>();
	SubsystemManager = GetGameInstance()->GetSubsystem<UCT_SubsystemManagerSubsystem>();
}

void UCT_DialogueSubsystem::Deinitialize()
{
	TimeSubsystem = nullptr;
	FlagSubsystem = nullptr;
	SubsystemManager = nullptr;

	Super::Deinitialize();
}

bool UCT_DialogueSubsystem::StartDialogue(UCT_DialogueDataAsset* DialogueAsset, AActor* Speaker, AActor* Interactor)
{
	if (!DialogueAsset)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CT][DIA] StartDialogue failed: null asset"));
		return false;
	}

	Session.Asset = DialogueAsset;
	Session.Speaker = Speaker;
	Session.Interactor = Interactor;
	Session.CurrentNodeId = DialogueAsset->StartNodeId;
	Session.bInDialogue = true;
	Session.bAwaitingClose = false;


	BroadcastDialogueState(ECT_DialogueState::Started);


	Advance(); // Let Advance do the actual evaluation/speaking
	return true;
}

void UCT_DialogueSubsystem::Advance()
{
	if (!Session.bInDialogue || !Session.Asset)
	{
		return;
	}

	if (Session.bAwaitingClose)
	{
		CloseDialogue();
		return;
	}

	if (Session.CurrentNodeId.IsNone())
	{
		Session.bAwaitingClose = true;
		return;
	}

	FCT_DialogueNode Node;
	if (!GetNodeById(Session.Asset, Session.CurrentNodeId, Node))
	{
		UE_LOG(LogTemp, Warning, TEXT("[CT][DIA] Advance failed: node not found (%s)"), *Session.CurrentNodeId.ToString());
		EndDialogue();
		return;
	}

	SpeakNodeAndAdvanceState(Node);
}

void UCT_DialogueSubsystem::CloseDialogue()
{
	if (!Session.bInDialogue)
	{
		return;
	}

	EndDialogue();
}



void UCT_DialogueSubsystem::EndDialogue()
{
	if (!Session.bInDialogue)
	{
		return;
	}

	BroadcastDialogueState(ECT_DialogueState::Ended);

	Session.bInDialogue = false;
	Session.Asset = nullptr;
	Session.Speaker.Reset();
	Session.Interactor.Reset();
	Session.CurrentNodeId = NAME_None;
	Session.bAwaitingClose = false;

	LastSpokenLine = FText::GetEmpty();

}

bool UCT_DialogueSubsystem::FindNodeIndexById(const UCT_DialogueDataAsset* Asset, FName NodeId, int32& OutIndex) const
{
	OutIndex = INDEX_NONE;
	if (!Asset || NodeId.IsNone()) return false;

	for (int32 i = 0; i < Asset->Nodes.Num(); ++i)
	{
		if (Asset->Nodes[i].NodeId == NodeId)
		{
			OutIndex = i;
			return true;
		}
	}
	return false;
}

bool UCT_DialogueSubsystem::FindNodeById(const UCT_DialogueDataAsset* Asset, FName NodeId, FCT_DialogueNode& OutNode) const
{
	if (!Asset || NodeId.IsNone())
	{
		return false;
	}

	for (const FCT_DialogueNode& Node : Asset->Nodes)
	{
		if (Node.NodeId == NodeId)
		{
			OutNode = Node; // copy out for BP friendliness
			return true;
		}
	}

	return false;
}

bool UCT_DialogueSubsystem::GetNodeById(const UCT_DialogueDataAsset* Asset, FName NodeId, FCT_DialogueNode& OutNode) const
{
	int32 Index = INDEX_NONE;
	if (!FindNodeIndexById(Asset, NodeId, Index)) return false;

	OutNode = Asset->Nodes[Index];
	return true;
}

FText UCT_DialogueSubsystem::GetLastSpokenLine() const
{
	return LastSpokenLine;
}


bool UCT_DialogueSubsystem::EvaluateNode(const FCT_DialogueNode& Node, FString& OutFailReason) const
{
	if (Node.ConditionGroups.Num() == 0)
	{
		OutFailReason.Reset(); // important
		return true;
	}

	for (const FCT_ConditionGroup& Group : Node.ConditionGroups)
	{
		FString GroupFail;
		if (!SubsystemManager->CT_EvaluateConditionGroup(Group, GroupFail))
		{
			OutFailReason = GroupFail;
			return false;
		}
	}

	OutFailReason.Reset();
	return true;
}



void UCT_DialogueSubsystem::SpeakNodeAndAdvanceState(
	const FCT_DialogueNode& StartNode)
{
	if (!Session.Asset)
	{
		EndDialogue();
		return;
	}

	FCT_DialogueNode Node = StartNode;

	constexpr int32 MaxHops = 8;

	for (int32 Hop = 0; Hop < MaxHops; ++Hop)
	{
		FString FailReason;

		if (EvaluateNode(Node, FailReason))
		{
			ApplyNodeSideEffects(Node);

			LastSpokenLine = Node.LineText;
			OnLineSpoken.Broadcast(Node.LineText);

			Session.CurrentNodeId = Node.NextNodeId;
			Session.bAwaitingClose =
				Session.CurrentNodeId.IsNone();

			return;
		}

		if (Node.FallbackNodeId.IsNone())
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[CT][DIA] Node %s failed conditions: %s"),
				*Node.NodeId.ToString(),
				*FailReason);

			EndDialogue();
			return;
		}

		FCT_DialogueNode FallbackNode;

		if (!FindNodeById(
			Session.Asset,
			Node.FallbackNodeId,
			FallbackNode))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[CT][DIA] Fallback node not found: %s"),
				*Node.FallbackNodeId.ToString());

			EndDialogue();
			return;
		}

		Session.CurrentNodeId = Node.FallbackNodeId;
		Node = MoveTemp(FallbackNode);
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[CT][DIA] Fallback chain exceeded %d hops."),
		MaxHops);

	EndDialogue();
}



void UCT_DialogueSubsystem::ApplyNodeSideEffects(
	const FCT_DialogueNode& Node)
{
	UCT_QuestSubsystem* QuestSubsystem =
		GetGameInstance()
		? GetGameInstance()->GetSubsystem<UCT_QuestSubsystem>()
		: nullptr;

	for (const FCT_DialogueSideEffect& FX : Node.SideEffects)
	{
		switch (FX.Type)
		{
		case ECT_DialogueSideEffectType::AddFlagTag:
			if (FlagSubsystem && FX.Tag.IsValid())
			{
				FlagSubsystem->SetFlag(FX.Tag, true);
			}
			break;

		case ECT_DialogueSideEffectType::RemoveFlagTag:
			if (FlagSubsystem && FX.Tag.IsValid())
			{
				FlagSubsystem->SetFlag(FX.Tag, false);
			}
			break;


		case ECT_DialogueSideEffectType::StartQuest:
		{
			if (!QuestSubsystem)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[CT][DIALOGUE] Cannot start quest: subsystem unavailable."));
				break;
			}

			// Prefer the selected quest asset.
			// Legacy QuestId is used only when no asset is assigned.
			const FName ResolvedQuestId = FX.QuestAsset
				? FX.QuestAsset->QuestId
				: FX.QuestId;

			if (ResolvedQuestId.IsNone())
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[CT][DIALOGUE] Cannot start quest: QuestId is None."));
				break;
			}

			if (!QuestSubsystem->StartQuest(ResolvedQuestId))
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[CT][DIALOGUE] StartQuest failed: %s"),
					*ResolvedQuestId.ToString());
			}

			break;
		}


		case ECT_DialogueSideEffectType::ReportQuestEvent:
			if (QuestSubsystem && FX.Tag.IsValid())
			{
				QuestSubsystem->ReportQuestEvent(FX.Tag);
			}
			break;

		default:
			break;
		}
	}
}


void UCT_DialogueSubsystem::BroadcastDialogueState(ECT_DialogueState State)
{
	AActor* Speaker = Session.Speaker.Get();      // or Session.Speaker if raw
	AActor* Interactor = Session.Interactor.Get();

	// Unified event (recommended for PlayerController binding)
	OnDialogueStateChanged.Broadcast(State, Speaker, Interactor);

	// Convenience events (keep for BP compatibility)
	if (State == ECT_DialogueState::Started)
	{
		OnDialogueStarted.Broadcast(Speaker, Interactor);
	}
	else
	{
		OnDialogueEnded.Broadcast(Speaker, Interactor);
	}
}