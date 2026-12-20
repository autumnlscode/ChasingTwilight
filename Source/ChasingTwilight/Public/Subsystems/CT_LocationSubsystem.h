// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "CT_LocationSubsystem.generated.h"

class UCT_LocationComponent;

UCLASS()
class CHASINGTWILIGHT_API UCT_LocationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    void RegisterLocation(UCT_LocationComponent* Location);
    void UnregisterLocation(UCT_LocationComponent* Location);

    UFUNCTION(BlueprintPure, Category = "CT|Location")
    UCT_LocationComponent* FindLocation(
        const FGameplayTag& LocationTag) const;

private:

    UPROPERTY()
    TMap<FGameplayTag, TObjectPtr<UCT_LocationComponent>> Locations;
};
