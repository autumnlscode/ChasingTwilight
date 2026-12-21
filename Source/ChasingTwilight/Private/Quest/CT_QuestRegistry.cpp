
#include "Quest/CT_QuestRegistry.h"
#include "Quest/CT_QuestDataAsset.h"

bool UCT_QuestRegistry::ValidateRegistry() const
{
    bool bValid = true;
    TSet<FName> SeenQuestIds;

    if (Quests.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[CT][QUEST] Registry contains no quests."));
        return false;
    }

    for (int32 Index = 0; Index < Quests.Num(); ++Index)
    {
        const UCT_QuestDataAsset* Quest = Quests[Index];

        if (!IsValid(Quest))
        {
            UE_LOG(LogTemp, Error,
                TEXT("[CT][QUEST] Registry entry %d is invalid."),
                Index);

            bValid = false;
            continue;
        }

        if (Quest->QuestId.IsNone())
        {
            UE_LOG(LogTemp, Error,
                TEXT("[CT][QUEST] Quest %s has no QuestId."),
                *Quest->GetName());

            bValid = false;
            continue;
        }

        if (SeenQuestIds.Contains(Quest->QuestId))
        {
            UE_LOG(LogTemp, Error,
                TEXT("[CT][QUEST] Duplicate QuestId: %s"),
                *Quest->QuestId.ToString());

            bValid = false;
        }

        SeenQuestIds.Add(Quest->QuestId);

        if (Quest->Objectives.IsEmpty())
        {
            UE_LOG(LogTemp, Error,
                TEXT("[CT][QUEST] Quest %s has no objectives."),
                *Quest->QuestId.ToString());

            bValid = false;
            continue;
        }

        TSet<FName> SeenObjectiveIds;

        for (const FCT_QuestObjectiveDefinition& Objective :
            Quest->Objectives)
        {
            if (Objective.ObjectiveId.IsNone() ||
                !Objective.EventTag.IsValid() ||
                Objective.RequiredCount < 1 ||
                SeenObjectiveIds.Contains(Objective.ObjectiveId))
            {
                UE_LOG(LogTemp, Error,
                    TEXT("[CT][QUEST] Invalid objective in quest %s."),
                    *Quest->QuestId.ToString());

                bValid = false;
            }

            SeenObjectiveIds.Add(Objective.ObjectiveId);
        }
    }

    if (bValid)
    {
        UE_LOG(LogTemp, Log,
            TEXT("[CT][QUEST] Registry validation passed: %d quests."),
            Quests.Num());
    }

    return bValid;
}
