// Copyright Epic Games, Inc. All Rights Reserved.


#include "Core/ChasingTwilightPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "ChasingTwilight.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Subsystems/CT_InteractionSubsystem.h"

void AChasingTwilightPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogChasingTwilight, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AChasingTwilightPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool AChasingTwilightPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}


void AChasingTwilightPlayerController::SetDeveloperCursorEnabled(bool bEnabled)
{
	bDeveloperCursorEnabled = bEnabled;

	if (bEnabled)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);

		SetIgnoreLookInput(true);
		SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetIgnoreLookInput(false);
		SetInputMode(InputMode);
	}
}


void AChasingTwilightPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	UE_LOG(LogTemp, Warning,
		TEXT("CT OnPossess: %s"),
		*GetNameSafe(InPawn));

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCT_InteractionSubsystem* InteractionSubsystem =
			GameInstance->GetSubsystem<UCT_InteractionSubsystem>())
		{
			InteractionSubsystem->SetInteractionPawn(InPawn);
		}
	}
}

void AChasingTwilightPlayerController::OnUnPossess()
{
	Super::OnUnPossess();
	UE_LOG(LogTemp, Warning,
		TEXT("CT OnUnPossess fired"));

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCT_InteractionSubsystem* InteractionSubsystem =
			GameInstance->GetSubsystem<UCT_InteractionSubsystem>())
		{
			InteractionSubsystem->SetInteractionPawn(nullptr);
		}
	}
}
