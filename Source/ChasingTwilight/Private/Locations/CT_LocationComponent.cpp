// Fill out your copyright notice in the Description page of Project Settings.


#include "Locations/CT_LocationComponent.h"
#include "Subsystems/CT_LocationSubsystem.h"

// Sets default values for this component's properties
UCT_LocationComponent::UCT_LocationComponent()
{
	
	PrimaryComponentTick.bCanEverTick = false;

}

FVector UCT_LocationComponent::GetLocation() const
{
	return GetOwner()->GetActorLocation();
}

FRotator UCT_LocationComponent::GetRotation() const
{
	return GetOwner()->GetActorRotation();
}

void UCT_LocationComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UCT_LocationSubsystem* LocationSubsystem =
			GI->GetSubsystem<UCT_LocationSubsystem>())
		{
			LocationSubsystem->RegisterLocation(this);
		}
	}
}

void UCT_LocationComponent::EndPlay(
	const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UCT_LocationSubsystem* LocationSubsystem =
			GI->GetSubsystem<UCT_LocationSubsystem>())
		{
			LocationSubsystem->UnregisterLocation(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}