// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/CT_UISubsystem.h"
#include "Blueprint/UserWidget.h"
#include "UI/CT_UITypes.h"
#include "UI/CT_WidgetDefinition.h"
#include "Subsystems/CT_InteractionSubsystem.h"
#include "Core/CT_GameInstance.h"

DEFINE_LOG_CATEGORY(LogCTUI);

namespace
{
	int32 LayerToZOrder(ECTUILayer Layer)
	{
		switch (Layer)
		{
		case ECTUILayer::World:         return 0;
		case ECTUILayer::HUD:           return 100;
		case ECTUILayer::Notification:  return 200;
		case ECTUILayer::Overlay:       return 300;
		case ECTUILayer::Menu:          return 400;
		case ECTUILayer::Modal:         return 500;
		case ECTUILayer::Developer:     return 1000;
		default:                        return 0;
		}
	}
}

void UCT_UISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UCT_GameInstance* CTGameInstance =
		Cast<UCT_GameInstance>(GetGameInstance());

	if (CTGameInstance)
	{
		UIRegistry = CTGameInstance->GetUIRegistry();
		
		
	}

		
	UE_LOG(LogCTUI, Log, TEXT("UI Subsystem Initialized"));

	ValidateRegistry();

}


void UCT_UISubsystem::Deinitialize()
{
	// Release every suppression request owned by the UI.
	// Do this before calling Super::Deinitialize().
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCT_InteractionSubsystem* InteractionSubsystem =
			GI->GetSubsystem<UCT_InteractionSubsystem>())
		{
			for (const TPair<FName, int32>& Entry :
				WidgetSuppressionHandles)
			{
				InteractionSubsystem->ReleaseInteractionSuppression(
					Entry.Value);
			}
		}
	}

	WidgetSuppressionHandles.Empty();

	UE_LOG(LogCTUI, Log, TEXT("UI Subsystem Shutdown"));

	Super::Deinitialize();
}




bool UCT_UISubsystem::FindWidgetDefinition(
	FName WidgetID,
	FCTWidgetDefinition& OutDefinition) const
{
	OutDefinition = FCTWidgetDefinition{};

	if (!IsValid(UIRegistry))
	{
		return false;
	}

	return UIRegistry->ResolveWidget(
		WidgetID,
		OutDefinition);
}


UUserWidget* UCT_UISubsystem::GetWidget(FName WidgetID) const
{
	if (const TObjectPtr<UUserWidget>* Widget = ActiveWidgets.Find(WidgetID))
	{
		return Widget->Get();
	}

	return nullptr;
}

bool UCT_UISubsystem::IsWidgetVisible(FName WidgetID) const
{
	if (UUserWidget* Widget = GetWidget(WidgetID))
	{
		return Widget->GetVisibility() == ESlateVisibility::Visible;
	}

	return false;
}


void UCT_UISubsystem::HideWidget(FName WidgetID)
{
	if (UUserWidget* Widget = GetWidget(WidgetID))
	{
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}

	FCTWidgetDefinition Definition;

	if (!FindWidgetDefinition(WidgetID, Definition))
	{
		UE_LOG(LogCTUI, Error,
			TEXT("HideWidget: '%s' is not in the UI Registry."),
			*WidgetID.ToString());
	}

	// Release based on ownership, not registry configuration.
	// This is safe even if no handle exists for WidgetID.
	ReleaseWidgetSuppression(WidgetID);

	RefreshInputMode();
}


UUserWidget* UCT_UISubsystem::EnsureWidget(FName WidgetID)
{
	// Already exists?
	if (UUserWidget* Existing = GetWidget(WidgetID))
	{
		return Existing;
	}

	FCTWidgetDefinition Definition;

	if (!FindWidgetDefinition(WidgetID, Definition))
	{
		return nullptr;
	}

	

	UUserWidget* Widget =
		::CreateWidget<UUserWidget>(
			GetWorld(),
			Definition.WidgetClass);

	if (!Widget)
	{
		return nullptr;
	}

	Widget->AddToViewport(
		LayerToZOrder(Definition.Layer));

	ActiveWidgets.Add(
		WidgetID,
		Widget);

	return Widget;
}

UUserWidget* UCT_UISubsystem::ShowWidget(FName WidgetID)
{
	UUserWidget* Widget = EnsureWidget(WidgetID);

	if (Widget)
	{
		Widget->SetVisibility(ESlateVisibility::Visible);

		FCTWidgetDefinition Definition;

		if (FindWidgetDefinition(WidgetID, Definition))
		{
			if (Definition.bSuppressInteraction)
			{
				AcquireWidgetSuppression(WidgetID);
			}
		}
	}

	RefreshInputMode();

	return Widget;
}

UUserWidget* UCT_UISubsystem::ShowWidgetByAsset(
	UCT_WidgetDefinition* WidgetAsset)
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		UE_LOG(LogCTUI, Warning,
			TEXT("ShowWidgetByAsset: Invalid or unregistered widget asset."));
		return nullptr;
	}

	return ShowWidget(WidgetAsset->WidgetID);
}



void UCT_UISubsystem::HideWidgetByAsset(
	UCT_WidgetDefinition* WidgetAsset)
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		return;
	}

	HideWidget(WidgetAsset->WidgetID);
}



void UCT_UISubsystem::ToggleWidgetByAsset(
	UCT_WidgetDefinition* WidgetAsset)
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		return;
	}

	ToggleWidget(WidgetAsset->WidgetID);
}



UUserWidget* UCT_UISubsystem::GetWidgetByAsset(
	UCT_WidgetDefinition* WidgetAsset) const
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		return nullptr;
	}

	return GetWidget(WidgetAsset->WidgetID);
}



bool UCT_UISubsystem::IsWidgetVisibleByAsset(
	UCT_WidgetDefinition* WidgetAsset) const
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		return false;
	}

	return IsWidgetVisible(WidgetAsset->WidgetID);
}



UUserWidget* UCT_UISubsystem::EnsureWidgetByAsset(
	UCT_WidgetDefinition* WidgetAsset)
{
	if (!IsWidgetAssetRegistered(WidgetAsset))
	{
		return nullptr;
	}

	return EnsureWidget(WidgetAsset->WidgetID);
}


void UCT_UISubsystem::ValidateRegistry() const
{
	if (!UIRegistry)
	{
		UE_LOG(LogCTUI, Error,
			TEXT("No UI Registry assigned."));
		return;
	}

	UE_LOG(LogCTUI,
		Display,
		TEXT("Validating %d UI Widgets..."),
		UIRegistry->Widgets.Num());

	TSet<FName> IDs;

	for (const FCTWidgetDefinition& Widget :
		UIRegistry->Widgets)
	{
		if (Widget.WidgetID.IsNone())
		{
			UE_LOG(LogCTUI, Warning,
				TEXT("Widget with Empty ID."));
			continue;
		}

		UE_LOG(LogCTUI, Warning,
			TEXT("Registry contains WidgetID: '%s'"),
			*Widget.WidgetID.ToString());

		if (IDs.Contains(Widget.WidgetID))
		{
			UE_LOG(LogCTUI, Error,
				TEXT("Duplicate WidgetID: %s"),
				*Widget.WidgetID.ToString());
			continue;
		}

		IDs.Add(Widget.WidgetID);

		if (!Widget.WidgetClass)
		{
			UE_LOG(LogCTUI, Error,
				TEXT("%s has no WidgetClass assigned."),
				*Widget.WidgetID.ToString());
		}
	}


	// Validate asset-backed widget definitions.
	TSet<FName> AssetIDs;

	for (const TObjectPtr<UCT_WidgetDefinition>& Asset :
		UIRegistry->WidgetAssets)
	{
		if (!IsValid(Asset.Get()))
		{
			UE_LOG(LogCTUI, Error,
				TEXT("UI Registry contains an invalid widget asset reference."));
			continue;
		}

		if (Asset->WidgetID.IsNone())
		{
			UE_LOG(LogCTUI, Error,
				TEXT("Widget asset '%s' has an empty WidgetID."),
				*Asset->GetName());
			continue;
		}

		if (AssetIDs.Contains(Asset->WidgetID))
		{
			UE_LOG(LogCTUI, Error,
				TEXT("Duplicate asset-backed WidgetID: %s"),
				*Asset->WidgetID.ToString());
			continue;
		}

		AssetIDs.Add(Asset->WidgetID);

		if (!Asset->WidgetClass)
		{
			UE_LOG(LogCTUI, Error,
				TEXT("Widget asset '%s' has no WidgetClass."),
				*Asset->GetName());
		}
	}

}

void UCT_UISubsystem::ToggleWidget(FName WidgetID)
{
	if (IsWidgetVisible(WidgetID))
	{
		HideWidget(WidgetID);
	}
	else
	{
		ShowWidget(WidgetID);
	}
}


void UCT_UISubsystem::RefreshInputMode()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	bool bWantsUIFocus = false;
	UUserWidget* FocusWidget = nullptr;

	for (const auto& Pair : ActiveWidgets)
	{
		UUserWidget* Widget = Pair.Value.Get();

		if (!Widget)
		{
			continue;
		}

		if (Widget->GetVisibility() != ESlateVisibility::Visible)
		{
			continue;
		}

		FCTWidgetDefinition Definition;

		if (!FindWidgetDefinition(Pair.Key, Definition))
		{
			continue;
		}

		if (Definition.bRequestsUIFocus)
		{
			bWantsUIFocus = true;
			FocusWidget = Widget;
			break;
		}
	}

	if (bWantsUIFocus && FocusWidget)
	{
		PC->bShowMouseCursor = true;

		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(
			EMouseLockMode::DoNotLock);

		Mode.SetWidgetToFocus(FocusWidget->TakeWidget());

		PC->SetInputMode(Mode);
		FocusWidget->SetFocus();
		PC->SetIgnoreLookInput(true);
	}
	else
	{
		PC->bShowMouseCursor = false;

		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
		PC->SetIgnoreLookInput(false);
	}
}


bool UCT_UISubsystem::IsWidgetAssetRegistered(
	const UCT_WidgetDefinition* WidgetAsset) const
{
	if (!IsValid(WidgetAsset))
	{
		return false;
	}

	if (WidgetAsset->WidgetID.IsNone())
	{
		return false;
	}

	if (!IsValid(UIRegistry))
	{
		return false;
	}

	return UIRegistry->WidgetAssets.Contains(WidgetAsset);
}


void UCT_UISubsystem::AcquireWidgetSuppression(FName WidgetID)
{
	if (WidgetID.IsNone() ||
		WidgetSuppressionHandles.Contains(WidgetID))
	{
		return;
	}

	UGameInstance* GI = GetGameInstance();

	if (!GI)
	{
		return;
	}

	UCT_InteractionSubsystem* InteractionSubsystem =
		GI->GetSubsystem<UCT_InteractionSubsystem>();

	if (!InteractionSubsystem)
	{
		return;
	}

	const int32 Handle =
		InteractionSubsystem->AcquireInteractionSuppression();

	if (Handle != INDEX_NONE)
	{
		WidgetSuppressionHandles.Add(WidgetID, Handle);
	}
}


void UCT_UISubsystem::ReleaseWidgetSuppression(FName WidgetID)
{
	int32 Handle = INDEX_NONE;

	if (!WidgetSuppressionHandles.RemoveAndCopyValue(
		WidgetID, Handle))
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCT_InteractionSubsystem* InteractionSubsystem =
			GI->GetSubsystem<UCT_InteractionSubsystem>())
		{
			InteractionSubsystem->ReleaseInteractionSuppression(
				Handle);
		}
	}
}
