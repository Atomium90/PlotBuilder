#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SettingsGameWidget.generated.h"

class UBorder;
class UButton;
class USettingRowWidget;
class USettingsSubsystem;
class UTextBlock;
class UUIStyle;
class UWidget;

/**
 *  The Game page of the Settings screen: whether the controls card is open when a map starts, and "Start a new game". The switch
 *  applies and is written at once. "Start a new game" erases nothing itself: its button says it was pressed (OnNewGameRequested) and the
 *  pause menu asks the two questions (SettingsRules::FNewGameFlow) and does the erasing. The side panel says what the selected setting
 *  does; for the new game it adds the warning that it cannot be undone.
 *
 *  The widget Blueprint only lays it out: each line is a USettingRowWidget with its control laid over the right half. The names below
 *  are required unless said otherwise.
 */
UCLASS(Abstract)
class USettingsGameWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The page is shown: reads the values, binds to the subsystem. */
	void OnPageShown();

	/** The page is left. */
	void OnPageHidden();

	/** "Reset section": the controls reminder goes back to on. The progress is not touched. */
	void ResetSection();

	/** How many settings differ from their default (the number on the rail). */
	int32 CountChanged() const;

	/** Shows or removes the "Start a new game" line. The title screen removes it: it has its own New game button. */
	void SetNewGameOffered(bool bOffered);

	/** Fired when the values changed: the rail's number reads it again. */
	FSimpleMulticastDelegate OnListChanged;

	/** The "Start a new game..." button was pressed: the pause menu opens the first card. */
	FSimpleMulticastDelegate OnNewGameRequested;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> ReminderRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> NewGameRow;

	/** The "Controls reminder at start" switch: a button, its track (the knob sits left or right in it) and its "Off" or "On". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ReminderButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> ReminderTrack;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReminderText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NewGameButton;

	/** "2 changed", or empty. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FooterText;

	/** The side panel. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SelectedNameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WhatText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DefaultText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NowText;

	/** "This cannot be undone": shown while the new game is the selected line. Optional. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DangerNote;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResetSettingButton;

private:

	enum class ESetting : uint8
	{
		Reminder,
		NewGame
	};

	UFUNCTION()
	void HandleReminderClicked();

	UFUNCTION()
	void HandleNewGameClicked();

	UFUNCTION()
	void HandleResetSettingClicked();

	/** The subsystem changed a value: the page is drawn again. */
	void HandleSettingsChanged();

	void HandleRowSelected(FName Id, ESetting Setting);

	USettingsSubsystem* GetSettings() const;

	void Select(ESetting Setting);

	/** Writes the values into every control, the footer and the side panel. */
	void Refresh();

	void ShowSelected();

	ESetting Selected = ESetting::Reminder;

	FDelegateHandle ChangedHandle;
};
