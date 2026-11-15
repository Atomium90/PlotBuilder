// Copyright Epic Games, Inc. All Rights Reserved.


#include "PlotBuilderPlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Controls/ControlsSubsystem.h"
#include "UI/GameHUDWidget.h"
#include "PlotBuilderCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "PlotBuilder.h"
#include "Widgets/Input/SVirtualJoystick.h"

APlotBuilderPlayerController::APlotBuilderPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = APlotBuilderCameraManager::StaticClass();
}

void APlotBuilderPlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogPlotBuilder, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void APlotBuilderPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			// Earlier entries get a higher priority, so when two contexts bind the same key to
			// different actions, the one listed first in DefaultMappingContexts wins instead of it
			// being an unspecified tie (every context used to be added at priority 0).
			int32 Priority = DefaultMappingContexts.Num();

			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, Priority--);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}

			// The controls subsystem registers these contexts with the user settings (which is what makes their marked keys remappable) and lists the lines in their order.
			if (UControlsSubsystem* Controls = ULocalPlayer::GetSubsystem<UControlsSubsystem>(GetLocalPlayer()))
			{
				Controls->AddContexts(DefaultMappingContexts);
				Controls->AddContexts(MobileExcludedMappingContexts);
			}
		}

		// Started, not Triggered: one press opens or closes the notebook once, a held key does nothing more.
		if (ToggleNotebookAction)
		{
			if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
			{
				EnhancedInput->BindAction(ToggleNotebookAction, ETriggerEvent::Started, this, &APlotBuilderPlayerController::OnToggleNotebook);
			}
		}
	}

}

void APlotBuilderPlayerController::OnToggleNotebook()
{
	// The HUD opens it only in a mission, and closes it from its own key handling while it is open.
	if (UGameHUDWidget* Hud = UGameHUDWidget::Find(this))
	{
		Hud->ToggleMenu(UGameHUDWidget::NotebookMenuName);
	}
}

bool APlotBuilderPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
