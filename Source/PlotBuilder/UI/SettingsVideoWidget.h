#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Controls/SettingsRules.h"
#include "Components/ComboBoxString.h"
#include "SettingsVideoWidget.generated.h"

class UBorder;
class UButton;
class USettingRowWidget;
class USettingsSubsystem;
class USlider;
class UTextBlock;
class UUIStyle;

/**
 *  The Video page of the Settings screen: field of view, V-Sync, frame-rate cap, window mode and resolution, with Apply and a side
 *  panel that says what the selected setting does, its default and its value now. The page edits the values and the player applies
 *  them with Apply; the footer counts what is not applied yet. A new resolution or window mode then opens the "Keep these display
 *  settings?" card, which the pause menu draws (it reads USettingsSubsystem::GetKeepCountdown). Everything is read and written through
 *  USettingsSubsystem, which holds the rules.
 *
 *  The widget Blueprint only lays it out: each line is a USettingRowWidget with its control laid over the right half. The names below
 *  are required.
 */
UCLASS(Abstract)
class USettingsVideoWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The page is shown: reads the values, binds to the subsystem. */
	void OnPageShown();

	/** The page is left: the edits that were not applied are dropped. */
	void OnPageHidden();

	/** "Reset section": the edited values go back to the defaults. Not applied until Apply. */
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
	TObjectPtr<USettingRowWidget> FovRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> VSyncRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> CapRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> WindowRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingRowWidget> ResolutionRow;

	/** Field of view: the slider (its range and step are set here) and its value in degrees. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> FovSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FovValueText;

	/** The V-Sync switch: a button, its track (the knob sits left or right in it) and its "Off" or "On". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> VSyncButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> VSyncTrack;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> VSyncText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UComboBoxString> CapCombo;

	/** Window mode: three buttons side by side and the look of each. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> WindowedButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> WindowedLook;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WindowedText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BorderlessButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> BorderlessLook;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BorderlessText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> FullscreenButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> FullscreenLook;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FullscreenText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UComboBoxString> ResolutionCombo;

	/** "2 changes not applied", or "3 changed". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FooterText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ApplyButton;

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
		Fov,
		VSync,
		FrameCap,
		Window,
		Resolution
	};

	UFUNCTION()
	void HandleFovChanged(float Value);

	UFUNCTION()
	void HandleFovPressed();

	UFUNCTION()
	void HandleVSyncClicked();

	UFUNCTION()
	void HandleCapChanged(FString Item, ESelectInfo::Type SelectInfo);

	UFUNCTION()
	void HandleCapOpening();

	UFUNCTION()
	void HandleWindowedClicked();

	UFUNCTION()
	void HandleBorderlessClicked();

	UFUNCTION()
	void HandleFullscreenClicked();

	UFUNCTION()
	void HandleResolutionChanged(FString Item, ESelectInfo::Type SelectInfo);

	UFUNCTION()
	void HandleResolutionOpening();

	UFUNCTION()
	void HandleApplyClicked();

	UFUNCTION()
	void HandleResetSettingClicked();

	/** The subsystem changed a value (an edit, an apply, a revert): the page is drawn again. */
	void HandleSettingsChanged();

	void HandleRowSelected(FName Id, ESetting Setting);

	USettingsSubsystem* GetSettings() const;

	void Select(ESetting Setting);

	/** Writes the edited values into every control, the footer and the side panel. */
	void Refresh();

	void ShowWindow(SettingsRules::EWindowChoice Choice);
	void ShowFooter();
	void ShowSelected();
	void SetWindow(SettingsRules::EWindowChoice Choice);

	/** The words for one setting of a set of values: "90°", "Off", "60 fps", "Borderless", "1920 x 1080". */
	FText ValueText(ESetting Setting, const SettingsRules::FVideoValues& Values) const;

	/** True when this setting has the same value in both sets. */
	static bool SameSetting(ESetting Setting, const SettingsRules::FVideoValues& A, const SettingsRules::FVideoValues& B);

	/** The resolution dropdown holds these, in this order. */
	TArray<FIntPoint> ResolutionList;

	ESetting Selected = ESetting::Fov;

	/** True while the page writes values into its own controls, whose change events must not be taken for the player's. */
	bool bRefreshing = false;

	FDelegateHandle ChangedHandle;
};
