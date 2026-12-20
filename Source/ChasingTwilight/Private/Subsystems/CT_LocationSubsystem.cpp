// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/CT_LocationSubsystem.h"
#include "Locations/CT_LocationComponent.h"


void UCT_LocationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
}

void UCT_LocationSubsystem::Deinitialize()
{
    Locations.Empty();

    Super::Deinitialize();
}

void UCT_LocationSubsystem::RegisterLocation(
    UCT_LocationComponent* Location)
{
    if (!IsValid(Location))
    {
        return;
    }

    const FGameplayTag Tag = Location->LocationTag;

    if (!Tag.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[CTLog] Location '%s' has no LocationTag."),
            *Location->GetOwner()->GetName());

        return;
    }

    if (Locations.Contains(Tag))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[CTLog] Duplicate LocationTag: %s"),
            *Tag.ToString());

        return;
    }

    Locations.Add(Tag, Location);

    UE_LOG(LogTemp, Log,
        TEXT("[CTLog] Registered Location: %s"),
        *Tag.ToString());
}

void UCT_LocationSubsystem::UnregisterLocation(
    UCT_LocationComponent* Location)
{
    if (!IsValid(Location))
    {
        return;
    }

    Locations.Remove(Location->LocationTag);
}

UCT_LocationComponent* UCT_LocationSubsystem::FindLocation(
    const FGameplayTag& LocationTag) const
{
    if (const TObjectPtr<UCT_LocationComponent>* Found =
        Locations.Find(LocationTag))
    {
        return *Found;
    }

    return nullptr;
}
