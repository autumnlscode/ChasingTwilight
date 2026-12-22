// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/CT_UIRegistry.h"
#include "UI/CT_WidgetDefinition.h"
#include "Subsystems/CT_UISubsystem.h"




bool UCT_UIRegistry::ResolveWidget(
    FName WidgetID,
    FCTWidgetDefinition& OutDefinition) const
{
    OutDefinition = FCTWidgetDefinition{};

    if (WidgetID.IsNone())
    {
        return false;
    }

    // Asset definitions take precedence.
    for (const TObjectPtr<UCT_WidgetDefinition>& Asset : WidgetAssets)
    {
        if (!IsValid(Asset.Get()))
        {
            continue;
        }

        if (Asset->WidgetID != WidgetID)
        {
            continue;
        }

        OutDefinition.WidgetID = Asset->WidgetID;
        OutDefinition.WidgetClass = Asset->WidgetClass;
        OutDefinition.Layer = Asset->Layer;
        OutDefinition.bRequestsUIFocus = Asset->bRequestsUIFocus;
        OutDefinition.bSuppressInteraction = Asset->bSuppressInteraction;

        return true;
    }

    // Legacy fallback during migration.
    for (const FCTWidgetDefinition& Widget : Widgets)
    {
        if (Widget.WidgetID == WidgetID)
        {
            OutDefinition = Widget;
            return true;
        }
    }

    return false;
}
