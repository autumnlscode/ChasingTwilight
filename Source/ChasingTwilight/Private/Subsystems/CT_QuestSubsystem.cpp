
#include "Subsystems/CT_QuestSubsystem.h"
#include "Core/CT_GameInstance.h"
#include "Quest/CT_QuestRegistry.h"
#include "Quest/CT_QuestDataAsset.h"



void UCT_QuestSubsystem::Initialize(
    FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UCT_GameInstance* CTGameInstance =
        Cast<UCT_GameInstance>(GetGameInstance());

    if (!CTGameInstance)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[CT][QUEST] Expected CT_GameInstance."));
        return;
    }

    UCT_QuestRegistry* Registry =
        CTGameInstance->GetQuestRegistry();

    if (!IsValid(Registry))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[CT][QUEST] No quest registry configured."));
        return;
    }

    // Validate everything before registering anything.
    if (!Registry->ValidateRegistry())
    {
        UE_LOG(LogTemp, Error,
            TEXT("[CT][QUEST] Registry validation failed. "
                "Automatic registration aborted."));
        return;
    }

    int32 RegisteredCount = 0;

    for (UCT_QuestDataAsset* Quest : Registry->Quests)
    {
        if (RegisterQuest(Quest))
        {
            ++RegisteredCount;
        }
        else
        {
            UE_LOG(LogTemp, Error,
                TEXT("[CT][QUEST] Failed to register quest: %s"),
                IsValid(Quest)
                ? *Quest->GetName()
                : TEXT("None"));
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("[CT][QUEST] Automatic registration: %d/%d quests."),
        RegisteredCount,
        Registry->Quests.Num());
}

bool UCT_QuestSubsystem::IsValidQuestDefinition(
    const UCT_QuestDataAsset* QuestAsset) const
{
    if (!IsValid(QuestAsset) ||
        QuestAsset->QuestId.IsNone() ||
        QuestAsset->Objectives.IsEmpty())
    {
        return false;
    }

    TSet<FName> ObjectiveIds;

    for (const FCT_QuestObjectiveDefinition& Objective :
        QuestAsset->Objectives)
    {
        if (Objective.ObjectiveId.IsNone() ||
            !Objective.EventTag.IsValid() ||
            Objective.RequiredCount < 1 ||
            ObjectiveIds.Contains(Objective.ObjectiveId))
        {
            return false;
        }

        ObjectiveIds.Add(Objective.ObjectiveId);
    }

    return true;
}

bool UCT_QuestSubsystem::RegisterQuest(
    UCT_QuestDataAsset* QuestAsset)
{
    if (!IsValidQuestDefinition(QuestAsset))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Quest registration rejected: invalid definition."));
        return false;
    }

    const FName QuestId = QuestAsset->QuestId;

    if (RegisteredQuests.Contains(QuestId))
    {
        // Re-registering the same asset is harmless.
        return RegisteredQuests[QuestId] == QuestAsset;
    }

    RegisteredQuests.Add(QuestId, QuestAsset);

    UE_LOG(LogTemp, Log,
        TEXT("Quest registered: %s"),
        *QuestId.ToString());

    return true;
}

bool UCT_QuestSubsystem::IsQuestRegistered(
    FName QuestId) const
{
    if (QuestId.IsNone())
    {
        return false;
    }

    const TObjectPtr<UCT_QuestDataAsset>* Definition =
        RegisteredQuests.Find(QuestId);

    return Definition && IsValid(Definition->Get());
}

bool UCT_QuestSubsystem::StartQuest(FName QuestId)
{
    const TObjectPtr<UCT_QuestDataAsset>* Definition =
        RegisteredQuests.Find(QuestId);

    if (!Definition || !IsValid(Definition->Get()))
    {
        return false;
    }

    // Prevent restarting active or completed quests.
    if (const FCT_QuestRuntimeState* Existing =
        QuestStates.Find(QuestId))
    {
        if (Existing->Status != ECT_QuestStatus::NotStarted)
        {
            return false;
        }
    }

    FCT_QuestRuntimeState NewState;
    NewState.QuestId = QuestId;
    NewState.Status = ECT_QuestStatus::Active;
    NewState.CurrentObjectiveIndex = 0;

    for (const FCT_QuestObjectiveDefinition& Objective :
        (*Definition)->Objectives)
    {
        FCT_QuestObjectiveProgress Progress;
        Progress.ObjectiveId = Objective.ObjectiveId;
        Progress.CurrentCount = 0;

        NewState.ObjectiveProgress.Add(Progress);
    }

    QuestStates.Add(QuestId, MoveTemp(NewState));

    OnQuestStateChanged.Broadcast(
        QuestId, ECT_QuestStatus::Active);

    UE_LOG(LogTemp, Log,
        TEXT("Quest started: %s"),
        *QuestId.ToString());

    return true;
}

void UCT_QuestSubsystem::ReportQuestEvent(
    FGameplayTag EventTag)
{
    if (!EventTag.IsValid())
    {
        return;
    }

    // Collect changes first, broadcast afterward.
    // Listeners may query or modify quest state.
    TArray<TPair<FName, ECT_QuestStatus>> ChangedQuests;

    for (TPair<FName, FCT_QuestRuntimeState>& Entry :
        QuestStates)
    {
        FCT_QuestRuntimeState& State = Entry.Value;

        if (State.Status != ECT_QuestStatus::Active)
        {
            continue;
        }

        const TObjectPtr<UCT_QuestDataAsset>* Definition =
            RegisteredQuests.Find(Entry.Key);

        if (!Definition || !IsValid(Definition->Get()))
        {
            continue;
        }

        const TArray<FCT_QuestObjectiveDefinition>& Objectives =
            (*Definition)->Objectives;

        const int32 Index = State.CurrentObjectiveIndex;

        if (!Objectives.IsValidIndex(Index) ||
            !State.ObjectiveProgress.IsValidIndex(Index))
        {
            continue;
        }

        const FCT_QuestObjectiveDefinition& Objective =
            Objectives[Index];

        // Exact tag match: unrelated parent/child events
        // must not accidentally progress this objective.
        if (!Objective.EventTag.MatchesTagExact(EventTag))
        {
            continue;
        }

        FCT_QuestObjectiveProgress& Progress =
            State.ObjectiveProgress[Index];

        Progress.CurrentCount = FMath::Min(
            Progress.CurrentCount + 1,
            Objective.RequiredCount);

        if (Progress.CurrentCount >= Objective.RequiredCount)
        {
            ++State.CurrentObjectiveIndex;

            if (State.CurrentObjectiveIndex >= Objectives.Num())
            {
                State.Status = ECT_QuestStatus::Completed;
            }
        }

        ChangedQuests.Emplace(Entry.Key, State.Status);
    }

    for (const TPair<FName, ECT_QuestStatus>& Change :
        ChangedQuests)
    {
        OnQuestStateChanged.Broadcast(
            Change.Key, Change.Value);

        UE_LOG(LogTemp, Log,
            TEXT("Quest updated: %s, Status: %d"),
            *Change.Key.ToString(),
            static_cast<int32>(Change.Value));
    }
}

ECT_QuestStatus UCT_QuestSubsystem::GetQuestStatus(
    FName QuestId) const
{
    const FCT_QuestRuntimeState* State =
        QuestStates.Find(QuestId);

    return State
        ? State->Status
        : ECT_QuestStatus::NotStarted;
}

bool UCT_QuestSubsystem::GetQuestState(
    FName QuestId,
    FCT_QuestRuntimeState& OutState) const
{
    const FCT_QuestRuntimeState* State =
        QuestStates.Find(QuestId);

    if (!State)
    {
        OutState = FCT_QuestRuntimeState();
        return false;
    }

    OutState = *State;
    return true;
}

bool UCT_QuestSubsystem::IsQuestCompleted(
    FName QuestId) const
{
    return GetQuestStatus(QuestId) ==
        ECT_QuestStatus::Completed;
}

void UCT_QuestSubsystem::ResetLoopQuests()
{
    TArray<FName> ResetQuestIds;

    for (auto It = QuestStates.CreateIterator(); It; ++It)
    {
        const TObjectPtr<UCT_QuestDataAsset>* Definition =
            RegisteredQuests.Find(It.Key());

        if (!Definition || !IsValid(Definition->Get()))
        {
            continue;
        }

        if ((*Definition)->Persistence ==
            ECT_QuestPersistence::ResetEachLoop)
        {
            ResetQuestIds.Add(It.Key());
            It.RemoveCurrent();
        }
    }

    for (const FName QuestId : ResetQuestIds)
    {
        OnQuestStateChanged.Broadcast(
            QuestId, ECT_QuestStatus::NotStarted);
    }

    OnLoopQuestsReset.Broadcast();

    UE_LOG(LogTemp, Log,
        TEXT("[CT][QUEST] Loop quest reset notification broadcast."));

}
