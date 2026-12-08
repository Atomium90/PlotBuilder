#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SettingsAudioWidget.generated.h"

class UBorder;
class UButton;
class USettingRowWidget;
class USettingsSubsystem;
class USlider;
class UTextBlock;
class UUIStyle;

/**
 *  The Audio page of the Settings screen: master volume, effects volume and the sound in the background, with a side panel that says
 *  what the selected setting does, its default and its value now. Unlike Video there is nothing to apply: a slider changes the sound
 *  while it is dragged, and the value is written when the pointer lets go (or when the page closes). Everything is read and written
 *  through USettingsSubsystem.
 *
 *  The widget Blueprint only lays it out: each line is a USettingRowWidget with its control laid over the right half. The names below
 *  are required.
 */
UCLASS(Abstract)
class USettingsAudioWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The page is shown: reads the values, binds to the subsystem. */
	void OnPageShown();

	/** The page is left: the values are written. */
	void OnPageHidden();

	/** "Reset section": the values go back to the defaults, applied and saved. */
	void ResetSection();

	/** How many settings differ from their default (the number on the rail). */
	int32 CountChanged() const;

	/** Fired when the values changed: the rail's number reads it again. */
	FSimpleMulticastDelegate OnListChanged;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> MasterRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> EffectsRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> MuteRow;

	/** The sliders (0 to 100, their range is set here) and their value in percent. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> MasterSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MasterValueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> EffectsSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> EffectsValueText;

	/** The "Mute in the background" switch: a button, its track (the knob sits left or right in it) and its "Off" or "On". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MuteButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> MuteTrack;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MuteText;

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

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResetSettingButton;

private:

	enum class ESetting : uint8
	{
		Master,
		Effects,
		Mute
	};

	UFUNCTION()
	void HandleMasterChanged(float Value);

	UFUNCTION()
	void HandleEffectsChanged(float Value);

	UFUNCTION()
	void HandleMasterPressed();

	UFUNCTION()
	void HandleEffectsPressed();

	UFUNCTION()
	void HandleSliderReleased();

	UFUNCTION()
	void HandleMuteClicked();

	UFUNCTION()
	void HandleResetSettingClicked();

	/** The subsystem changed a value: the page is drawn again. */
	void HandleSettingsChanged();

	void HandleRowSelected(FName Id, ESetting Setting);

	USettingsSubsystem* GetSettings() const;

	void Select(ESetting Setting);

	/** Writes the values into every control, the footer and the side panel. */
	void Refresh();

	void ShowFooter();
	void ShowSelected();

	/** True while the page writes values into its own controls, whose change events must not be taken for the player's. */
	bool bRefreshing = false;

	ESetting Selected = ESetting::Master;

	FDelegateHandle ChangedHandle;
};
