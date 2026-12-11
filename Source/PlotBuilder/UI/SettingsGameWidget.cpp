#include "SettingsGameWidget.h"
#include "SettingRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Controls/SettingsRules.h"
#include "Controls/SettingsSubsystem.h"

namespace
{
	FText SettingsGameOnOff(bool bOn)
	{
		return bOn ? NSLOCTEXT("Game", "On", "On") : NSLOCTEXT("Game", "Off", "Off");
	}
}

USettingsSubsystem* USettingsGameWidget::GetSettings() const
{
	return USettingsSubsystem::Get(this);
}

void USettingsGameWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ReminderButton->OnClicked.AddUniqueDynamic(this, &USettingsGameWidget::HandleReminderClicked);
	NewGameButton->OnClicked.AddUniqueDynamic(this, &USettingsGameWidget::HandleNewGameClicked);
	ResetSettingButton->OnClicked.AddUniqueDynamic(this, &USettingsGameWidget::HandleResetSettingClicked);

	ReminderRow->OnSelected.AddUObject(this, &USettingsGameWidget::HandleRowSelected, ESetting::Reminder);
	NewGameRow->OnSelected.AddUObject(this, &USettingsGameWidget::HandleRowSelected, ESetting::NewGame);
}

void USettingsGameWidget::NativeDestruct()
{
	OnPageHidden();

	Super::NativeDestruct();
}

void USettingsGameWidget::OnPageShown()
{
	USettingsSubsystem* Settings = GetSettings();

	if (Settings && !ChangedHandle.IsValid())
	{
		ChangedHandle = Settings->OnChanged.AddUObject(this, &USettingsGameWidget::HandleSettingsChanged);
	}

	Select(ESetting::Reminder);
	Refresh();
	OnListChanged.Broadcast();
}

void USettingsGameWidget::OnPageHidden()
{
	if (ChangedHandle.IsValid())
	{
		if (USettingsSubsystem* Settings = GetSettings())
		{
			Settings->OnChanged.Remove(ChangedHandle);
		}

		ChangedHandle.Reset();
	}
}

void USettingsGameWidget::ResetSection()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		Settings->ResetGame();
	}
}

int32 USettingsGameWidget::CountChanged() const
{
	const USettingsSubsystem* Settings = GetSettings();

	return Settings ? Settings->CountGameChanged() : 0;
}

void USettingsGameWidget::SetNewGameOffered(bool bOffered)
{
	const ESlateVisibility Shown = bOffered ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;

	// The line and its button are two widgets laid over each other.
	NewGameRow->SetVisibility(Shown);
	NewGameButton->SetVisibility(Shown);
}

void USettingsGameWidget::HandleSettingsChanged()
{
	Refresh();
	OnListChanged.Broadcast();
}

// ---- drawing

void USettingsGameWidget::Refresh()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const bool bOn = Settings->GetGame().bControlsReminder;

	ReminderText->SetText(SettingsGameOnOff(bOn));
	ReminderTrack->SetHorizontalAlignment(bOn ? HAlign_Right : HAlign_Left);

	if (Style)
	{
		ReminderTrack->SetBrush(UUIStyle::MakeRounded(bOn ? Style->Accent : Style->SlotBorder, 12.f));
		FooterText->SetColorAndOpacity(FSlateColor(Style->TextMuted));
	}

	const int32 Changed = CountChanged();
	FooterText->SetText(Changed > 0 ? FText::Format(NSLOCTEXT("Game", "Changed", "{0} changed"), Changed) : FText::GetEmpty());

	ShowSelected();
}

void USettingsGameWidget::ShowSelected()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const bool bReminder = Selected == ESetting::Reminder;

	if (bReminder)
	{
		SelectedNameText->SetText(NSLOCTEXT("Game", "ReminderName", "Controls reminder at start"));
		WhatText->SetText(NSLOCTEXT("Game", "ReminderWhat", "Opens the controls card when a map starts. You can fold it with its key at any time."));
		DefaultText->SetText(SettingsGameOnOff(Settings->GetDefaultGame().bControlsReminder));
		NowText->SetText(SettingsGameOnOff(Settings->GetGame().bControlsReminder));
	}
	else
	{
		SelectedNameText->SetText(NSLOCTEXT("Game", "NewGameName", "Start a new game"));
		WhatText->SetText(FText::Format(NSLOCTEXT("Game", "NewGameWhat", "Erases your {0}, and starts again at the warehouse. Your settings and keys stay."),
			FText::FromString(SettingsRules::NewGameErases())));
		DefaultText->SetText(FText::GetEmpty());
		NowText->SetText(FText::GetEmpty());
	}

	if (DangerNote)
	{
		DangerNote->SetVisibility(bReminder ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	ResetSettingButton->SetIsEnabled(bReminder && Settings->CountGameChanged() > 0);
}

void USettingsGameWidget::Select(ESetting Setting)
{
	Selected = Setting;

	ReminderRow->SetSelected(Setting == ESetting::Reminder);
	NewGameRow->SetSelected(Setting == ESetting::NewGame);

	ShowSelected();
}

void USettingsGameWidget::HandleRowSelected(FName /*Id*/, ESetting Setting)
{
	Select(Setting);
}

// ---- the controls

void USettingsGameWidget::HandleReminderClicked()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		SettingsRules::FGameValues Game = Settings->GetGame();
		Game.bControlsReminder = !Game.bControlsReminder;

		Select(ESetting::Reminder);
		Settings->SetGame(Game);
	}
}

void USettingsGameWidget::HandleNewGameClicked()
{
	Select(ESetting::NewGame);
	OnNewGameRequested.Broadcast();
}

void USettingsGameWidget::HandleResetSettingClicked()
{
	if (Selected == ESetting::Reminder)
	{
		ResetSection();
	}
}
