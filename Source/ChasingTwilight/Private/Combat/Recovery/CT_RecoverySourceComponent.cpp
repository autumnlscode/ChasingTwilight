
#include "Combat/Recovery/CT_RecoverySourceComponent.h"

UCT_RecoverySourceComponent::UCT_RecoverySourceComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UCT_RecoverySourceComponent::IsSourceValid() const
{
    return bSourceValid;
}

bool UCT_RecoverySourceComponent::InvalidateSource()
{
    if (!bSourceValid)
    {
        return false;
    }

    bSourceValid = false;

    UE_LOG(LogTemp, Log,
        TEXT("Recovery Source: Invalidated on %s"),
        *GetNameSafe(GetOwner()));

    OnSourceInvalidated.Broadcast();

    return true;
}

void UCT_RecoverySourceComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    // Notify listeners before component teardown.
    InvalidateSource();

    Super::EndPlay(EndPlayReason);
}
