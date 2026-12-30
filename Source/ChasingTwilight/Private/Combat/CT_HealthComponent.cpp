
#include "Combat/CT_HealthComponent.h"

UCT_HealthComponent::UCT_HealthComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UCT_HealthComponent::BeginPlay()
{
    Super::BeginPlay();

    CurrentHealth = FMath::Max(0.0f, MaxHealth);
}

float UCT_HealthComponent::ApplyDamage(float Amount)
{
    if (Amount <= 0.0f || IsDefeated())
    {
        return 0.0f;
    }

    const float PreviousHealth = CurrentHealth;

    CurrentHealth = FMath::Max(0.0f, CurrentHealth - Amount);

    return PreviousHealth - CurrentHealth;
}

bool UCT_HealthComponent::IsDefeated() const
{
    return CurrentHealth <= 0.0f;
}
