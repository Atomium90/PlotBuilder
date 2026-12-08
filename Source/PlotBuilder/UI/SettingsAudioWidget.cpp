#include "SettingsAudioWidget.h"
#include "SettingRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Controls/SettingsRules.h"
#include "Controls/SettingsSubsystem.h"

namespace
{
	FText SettingsAudioPercent(int32 Percent)
	{
		return FText::Format(INVTEXT("{0}%"), Percent);
	}

	FText SettingsAudioOnOff(bool bOn)
	{
		return bOn ? NSLOCTEXT("Audio", "On", "On") : NSLOCTEXT("Audio", "Off", "Off");
	}
}

USettingsSubsystem* USettingsAudioWidget::GetSettings() const
{
	return USettingsSubsystem::Get(this);
}

void USettingsAudioWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	for (USlider* Slider : { MasterSlider.Get(), EffectsSlider.Get() })
	{
		Slider->SetMinValue(static_cast<float>(SettingsRules::VolumeMin));
		Slider->SetMaxValue(static_cast<float>(SettingsRules::VolumeMax));
		Slider->SetStepSize(1.f);
		Slider->OnMouseCaptureEnd.AddUniqueDynamic(this, &USettingsAudioWidget::HandleSliderReleased);
	}

	MasterSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsAudioWidget::HandleMasterChanged);
	MasterSlider->OnMouseCaptureBegin.AddUniqueDynamic(this, &USettingsAudioWidget::HandleMasterPressed);
	EffectsSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsAudioWidget::HandleEffectsChanged);
	EffectsSlider->OnMouseCaptureBegin.AddUniqueDynamic(this, &USettingsAudioWidget::HandleEffectsPressed);
	MuteButton->OnClicked.AddUniqueDynamic(this, &USettingsAudioWidget::HandleMuteClicked);
	ResetSettingButton->OnClicked.AddUniqueDynamic(this, &USettingsAudioWidget::HandleResetSettingClicked);

	MasterRow->OnSelected.AddUObject(this, &USettingsAudioWidget::HandleRowSelected, ESetting::Master);
	EffectsRow->OnSelected.AddUObject(this, &USettingsAudioWidget::HandleRowSelected, ESetting::Effects);
	MuteRow->OnSelected.AddUObject(this, &USettingsAudioWidget::HandleRowSelected, ESetting::Mute);
}

void USettingsAudioWidget::NativeDestruct()
{
	OnPageHidden();

	Super::NativeDestruct();
}

void USettingsAudioWidget::OnPageShown()
{
	USettingsSubsystem* Settings = GetSettings();

	if (Settings && !ChangedHandle.IsValid())
	{
		ChangedHandle = Settings->OnChanged.AddUObject(this, &USettingsAudioWidget::HandleSettingsChanged);
	}

	Select(ESetting::Master);
	Refresh();
	OnListChanged.Broadcast();
}

void USettingsAudioWidget::OnPageHidden()
{
	if (ChangedHandle.IsValid())
	{
		if (USettingsSubsystem* Settings = GetSettings())
		{
			Settings->OnChanged.Remove(ChangedHandle);

			// A slider moved with the keyboard was never let go by a pointer: it is written here, when the page closes.
			Settings->SaveAudio();
		}

		ChangedHandle.Reset();
	}
}

void USettingsAudioWidget::ResetSection()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		Settings->ResetAudio();
	}
}

int32 USettingsAudioWidget::CountChanged() const
{
	const USettingsSubsystem* Settings = GetSettings();

	return Settings ? Settings->CountAudioChanged() : 0;
}

void USettingsAudioWidget::HandleSettingsChanged()
{
	Refresh();
	OnListChanged.Broadcast();
}

// ---- drawing

void USettingsAudioWidget::Refresh()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const SettingsRules::FAudioValues& Audio = Settings->GetAudio();

	TGuardValue<bool> Guard(bRefreshing, true);

	MasterSlider->SetValue(static_cast<float>(Audio.Master));
	MasterValueText->SetText(SettingsAudioPercent(Audio.Master));

	EffectsSlider->SetValue(static_cast<float>(Audio.Effects));
	EffectsValueText->SetText(SettingsAudioPercent(Audio.Effects));

	MuteText->SetText(SettingsAudioOnOff(Audio.bMuteInBackground));
	MuteTrack->SetHorizontalAlignment(Audio.bMuteInBackground ? HAlign_Right : HAlign_Left);

	if (Style)
	{
		MuteTrack->SetBrush(UUIStyle::MakeRounded(Audio.bMuteInBackground ? Style->Accent : Style->SlotBorder, 12.f));
	}

	ShowFooter();
	ShowSelected();
}

void USettingsAudioWidget::ShowFooter()
{
	const int32 Changed = CountChanged();

	FooterText->SetText(Changed > 0 ? FText::Format(NSLOCTEXT("Audio", "Changed", "{0} changed"), Changed) : FText::GetEmpty());

	if (Style)
	{
		FooterText->SetColorAndOpacity(FSlateColor(Style->TextMuted));
	}
}

void USettingsAudioWidget::ShowSelected()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const SettingsRules::FAudioValues& Audio = Settings->GetAudio();
	const SettingsRules::FAudioValues Defaults = Settings->GetDefaultAudio();

	FText Name;
	FText What;
	FText Default;
	FText Now;
	bool bChanged = false;

	switch (Selected)
	{
	case ESetting::Master:
		Name = NSLOCTEXT("Audio", "MasterName", "Master volume");
		What = NSLOCTEXT("Audio", "MasterWhat", "The loudness of everything you hear. It changes while you drag.");
		Default = SettingsAudioPercent(Defaults.Master);
		Now = SettingsAudioPercent(Audio.Master);
		bChanged = Audio.Master != Defaults.Master;
		break;

	case ESetting::Effects:
		Name = NSLOCTEXT("Audio", "EffectsName", "Effects volume");
		What = NSLOCTEXT("Audio", "EffectsWhat", "The loudness of impacts, collapses, tools and the truck, on top of the master volume. It changes while you drag.");
		Default = SettingsAudioPercent(Defaults.Effects);
		Now = SettingsAudioPercent(Audio.Effects);
		bChanged = Audio.Effects != Defaults.Effects;
		break;

	default:
		Name = NSLOCTEXT("Audio", "MuteName", "Mute in the background");
		What = NSLOCTEXT("Audio", "MuteWhat", "Silences the game when its window is not in front, so a game left open does not make noise.");
		Default = SettingsAudioOnOff(Defaults.bMuteInBackground);
		Now = SettingsAudioOnOff(Audio.bMuteInBackground);
		bChanged = Audio.bMuteInBackground != Defaults.bMuteInBackground;
		break;
	}

	SelectedNameText->SetText(Name);
	WhatText->SetText(What);
	DefaultText->SetText(Default);
	NowText->SetText(Now);
	ResetSettingButton->SetIsEnabled(bChanged);
}

void USettingsAudioWidget::Select(ESetting Setting)
{
	Selected = Setting;

	MasterRow->SetSelected(Setting == ESetting::Master);
	EffectsRow->SetSelected(Setting == ESetting::Effects);
	MuteRow->SetSelected(Setting == ESetting::Mute);

	ShowSelected();
}

void USettingsAudioWidget::HandleRowSelected(FName /*Id*/, ESetting Setting)
{
	Select(Setting);
}

// ---- the controls

void USettingsAudioWidget::HandleMasterChanged(float Value)
{
	USettingsSubsystem* Settings = GetSettings();

	if (bRefreshing || !Settings)
	{
		return;
	}

	SettingsRules::FAudioValues Audio = Settings->GetAudio();
	Audio.Master = FMath::RoundToInt(Value);

	Select(ESetting::Master);

	// While the slider is dragged only the sound moves; it is written once, when the pointer lets go.
	Settings->SetAudio(Audio, false);
}

void USettingsAudioWidget::HandleEffectsChanged(float Value)
{
	USettingsSubsystem* Settings = GetSettings();

	if (bRefreshing || !Settings)
	{
		return;
	}

	SettingsRules::FAudioValues Audio = Settings->GetAudio();
	Audio.Effects = FMath::RoundToInt(Value);

	Select(ESetting::Effects);
	Settings->SetAudio(Audio, false);
}

void USettingsAudioWidget::HandleMasterPressed()
{
	Select(ESetting::Master);
}

void USettingsAudioWidget::HandleEffectsPressed()
{
	Select(ESetting::Effects);
}

void USettingsAudioWidget::HandleSliderReleased()
{
	if (const USettingsSubsystem* Settings = GetSettings())
	{
		Settings->SaveAudio();
	}
}

void USettingsAudioWidget::HandleMuteClicked()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		SettingsRules::FAudioValues Audio = Settings->GetAudio();
		Audio.bMuteInBackground = !Audio.bMuteInBackground;

		Select(ESetting::Mute);
		Settings->SetAudio(Audio);
	}
}

void USettingsAudioWidget::HandleResetSettingClicked()
{
	USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const SettingsRules::FAudioValues Defaults = Settings->GetDefaultAudio();
	SettingsRules::FAudioValues Audio = Settings->GetAudio();

	switch (Selected)
	{
	case ESetting::Master:
		Audio.Master = Defaults.Master;
		break;

	case ESetting::Effects:
		Audio.Effects = Defaults.Effects;
		break;

	default:
		Audio.bMuteInBackground = Defaults.bMuteInBackground;
		break;
	}

	Settings->SetAudio(Audio);
}
