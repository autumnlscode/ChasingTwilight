// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CT_LocationComponent.generated.h"


UCLASS( ClassGroup=(CT), meta=(BlueprintSpawnableComponent) )
class CHASINGTWILIGHT_API UCT_LocationComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UCT_LocationComponent();

	void BeginPlay();
	void EndPlay(const EEndPlayReason::Type EEndPlayReason);

	/** Unique identifier for this world location. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Location")
	FGameplayTag LocationTag;

	/** Returns the world-space location of the owning actor. */
	UFUNCTION(BlueprintPure, Category = "CT|Location")
	FVector GetLocation() const;

	/** Returns the world rotation of the owning actor. */
	UFUNCTION(BlueprintPure, Category = "CT|Location")
	FRotator GetRotation() const;

	/*UPROPERTY(EditAnywhere)
	bool bReserved;

	UPROPERTY(EditAnywhere)
	FName GroupName;

	UPROPERTY(EditAnywhere)
	int32 Capacity = 1;

	UPROPERTY(EditAnywhere)
	float InteractionRadius = 100.f;

	UPROPERTY(EditAnywhere)
	FGameplayTagContainer Tags;*/

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CT|Location")
	FText DisplayName;
		
};
