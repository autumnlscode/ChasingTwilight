
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Blueprint/UserWidget.h"
#include "CT_UITypes.h"
#include "CT_WidgetDefinition.generated.h"

UCLASS(BlueprintType)
class CHASINGTWILIGHT_API UCT_WidgetDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|UI")
    FName WidgetID = NAME_None;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|UI")
    TSubclassOf<UUserWidget> WidgetClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|UI")
    ECTUILayer Layer = ECTUILayer::HUD;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|UI")
    bool bRequestsUIFocus = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CT|UI")
    bool bSuppressInteraction = false;
};
