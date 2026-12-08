#include "SettingsVideoWidget.h"
#include "SettingRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Controls/SettingsSubsystem.h"
#include "Engine/GameInstance.h"

namespace
{
	using SettingsRules::EWindowChoice;

	FText SettingsVideoWindowName(EWindowChoice Choice)
	{
		switch (Choice)
		{
		case EWindowChoice::Fullscreen:
			return NSLOCTEXT("Video", "Fullscreen", "Fullscreen");

		case EWindowChoice::Windowed:
			return NSLOCTEXT("Video", "Windowed", "Windowed");

		default:
			return NSLOCTEXT("Video", "Borderless", "Borderless");
		}
	}

	FText SettingsVideoOnOff(bool bOn)
	{
		return bOn ? NSLOCTEXT("Video", "On", "On") : NSLOCTEXT("Video", "Off", "Off");
	}

	FText SettingsVideoCapName(int32 Cap)
	{
		return Cap > 0 ? FText::Format(NSLOCTEXT("Video", "CapFps", "{0} fps"), Cap) : NSLOCTEXT("Video", "CapNone", "Unlimited");
	}

	/** One segment of the window mode: filled with the accent when chosen, outlined otherwise. */
	void SettingsVideoSegment(const UUIStyle* Style, UBorder* Look, UTextBlock* Text, bool bChosen)
	{
		if (!Style)
		{
			return;
		}

		Look->SetBrush(UUIStyle::MakeRounded(bChosen ? Style->Accent : FLinearColor::Transparent, 8.f));
		Text->SetColorAndOpacity(FSlateColor(bChosen ? Style->AccentText : Style->TextPrimary));
	}
}

USettingsSubsystem* USettingsVideoWidget::GetSettings() const
{
	return USettingsSubsystem::Get(this);
}

void USettingsVideoWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	FovSlider->SetMinValue(static_cast<float>(SettingsRules::FieldOfViewMin));
	FovSlider->SetMaxValue(static_cast<float>(SettingsRules::FieldOfViewMax));
	FovSlider->SetStepSize(1.f);

	FovSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsVideoWidget::HandleFovChanged);
	FovSlider->OnMouseCaptureBegin.AddUniqueDynamic(this, &USettingsVideoWidget::HandleFovPressed);
	VSyncButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleVSyncClicked);
	WindowedButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleWindowedClicked);
	BorderlessButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleBorderlessClicked);
	FullscreenButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleFullscreenClicked);
	CapCombo->OnSelectionChanged.AddUniqueDynamic(this, &USettingsVideoWidget::HandleCapChanged);
	CapCombo->OnOpening.AddUniqueDynamic(this, &USettingsVideoWidget::HandleCapOpening);
	ResolutionCombo->OnSelectionChanged.AddUniqueDynamic(this, &USettingsVideoWidget::HandleResolutionChanged);
	ResolutionCombo->OnOpening.AddUniqueDynamic(this, &USettingsVideoWidget::HandleResolutionOpening);
	ApplyButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleApplyClicked);
	ResetSettingButton->OnClicked.AddUniqueDynamic(this, &USettingsVideoWidget::HandleResetSettingClicked);

	FovRow->OnSelected.AddUObject(this, &USettingsVideoWidget::HandleRowSelected, ESetting::Fov);
	VSyncRow->OnSelected.AddUObject(this, &USettingsVideoWidget::HandleRowSelected, ESetting::VSync);
	CapRow->OnSelected.AddUObject(this, &USettingsVideoWidget::HandleRowSelected, ESetting::FrameCap);
	WindowRow->OnSelected.AddUObject(this, &USettingsVideoWidget::HandleRowSelected, ESetting::Window);
	ResolutionRow->OnSelected.AddUObject(this, &USettingsVideoWidget::HandleRowSelected, ESetting::Resolution);

	// The frame caps never change: the dropdown is filled once.
	CapCombo->ClearOptions();

	for (const int32 Cap : SettingsRules::FrameCapOptions())
	{
		CapCombo->AddOption(SettingsVideoCapName(Cap).ToString());
	}
}

void USettingsVideoWidget::NativeDestruct()
{
	OnPageHidden();

	Super::NativeDestruct();
}

void USettingsVideoWidget::OnPageShown()
{
	USettingsSubsystem* Settings = GetSettings();

	if (Settings && !ChangedHandle.IsValid())
	{
		// The window may not be what the settings say (see SyncWithDisplay): the page shows the real one.
		Settings->SyncWithDisplay();

		ChangedHandle = Settings->OnChanged.AddUObject(this, &USettingsVideoWidget::HandleSettingsChanged);
		Settings->DiscardEditedVideo();
	}

	ResolutionList.Reset();
	Select(ESetting::Fov);
	Refresh();
	OnListChanged.Broadcast();
}

void USettingsVideoWidget::OnPageHidden()
{
	if (ChangedHandle.IsValid())
	{
		if (USettingsSubsystem* Settings = GetSettings())
		{
			Settings->OnChanged.Remove(ChangedHandle);

			// What was edited and not applied does not stay behind the player's back.
			Settings->DiscardEditedVideo();
		}

		ChangedHandle.Reset();
	}
}

void USettingsVideoWidget::ResetSection()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		Settings->ResetEditedVideo();
	}
}

int32 USettingsVideoWidget::CountChanged() const
{
	const USettingsSubsystem* Settings = GetSettings();

	return Settings ? Settings->CountVideoChanged() : 0;
}

void USettingsVideoWidget::HandleSettingsChanged()
{
	Refresh();
	OnListChanged.Broadcast();
}

// ---- drawing

void USettingsVideoWidget::Refresh()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const SettingsRules::FVideoValues& Edited = Settings->GetEditedVideo();

	TGuardValue<bool> Guard(bRefreshing, true);

	FovSlider->SetValue(static_cast<float>(Edited.FieldOfView));
	FovValueText->SetText(ValueText(ESetting::Fov, Edited));

	VSyncText->SetText(SettingsVideoOnOff(Edited.bVSync));
	VSyncTrack->SetHorizontalAlignment(Edited.bVSync ? HAlign_Right : HAlign_Left);

	if (Style)
	{
		VSyncTrack->SetBrush(UUIStyle::MakeRounded(Edited.bVSync ? Style->Accent : Style->SlotBorder, 12.f));
	}

	CapCombo->SetSelectedIndex(FMath::Max(0, SettingsRules::FrameCapIndex(Edited.FrameCap)));

	ShowWindow(Edited.Window);

	// The list depends on the window mode, so it is made again only when it is not the one the dropdown holds: a rebuild would close an open dropdown.
	const TArray<FIntPoint> List = Settings->GetResolutionList();

	if (List != ResolutionList)
	{
		ResolutionList = List;
		ResolutionCombo->ClearOptions();

		// The label is the resolution alone: the native one is named in the side panel, and a longer text would need a wider box.
		for (const FIntPoint& Resolution : ResolutionList)
		{
			ResolutionCombo->AddOption(SettingsRules::ResolutionLabel(Resolution));
		}
	}

	const int32 ResolutionIndex = SettingsRules::ResolutionIndex(ResolutionList, Edited.Resolution);

	if (ResolutionIndex != INDEX_NONE)
	{
		ResolutionCombo->SetSelectedIndex(ResolutionIndex);
	}

	// Borderless fills the screen at its own resolution: the dropdown is shown but not offered.
	ResolutionCombo->SetIsEnabled(Edited.Window != EWindowChoice::Borderless);

	ShowFooter();
	ShowSelected();
}

void USettingsVideoWidget::ShowWindow(SettingsRules::EWindowChoice Choice)
{
	SettingsVideoSegment(Style, WindowedLook, WindowedText, Choice == EWindowChoice::Windowed);
	SettingsVideoSegment(Style, BorderlessLook, BorderlessText, Choice == EWindowChoice::Borderless);
	SettingsVideoSegment(Style, FullscreenLook, FullscreenText, Choice == EWindowChoice::Fullscreen);
}

void USettingsVideoWidget::ShowFooter()
{
	const USettingsSubsystem* Settings = GetSettings();
	const int32 NotApplied = Settings ? Settings->CountVideoNotApplied() : 0;
	const int32 Changed = Settings ? Settings->CountVideoChanged() : 0;

	if (NotApplied > 0)
	{
		FooterText->SetText(FText::Format(NSLOCTEXT("Video", "NotApplied", "{0} {0}|plural(one=change,other=changes) not applied"), NotApplied));
	}
	else
	{
		FooterText->SetText(Changed > 0 ? FText::Format(NSLOCTEXT("Video", "Changed", "{0} changed"), Changed) : FText::GetEmpty());
	}

	if (Style)
	{
		FooterText->SetColorAndOpacity(FSlateColor(NotApplied > 0 ? Style->Accent : Style->TextMuted));
	}

	// The button of a page with nothing to apply is greyed, and so while the card waits for its answer.
	ApplyButton->SetIsEnabled(NotApplied > 0 && Settings && !Settings->GetKeepCountdown().IsPending());
}

FText USettingsVideoWidget::ValueText(ESetting Setting, const SettingsRules::FVideoValues& Values) const
{
	switch (Setting)
	{
	case ESetting::Fov:
		return FText::Format(INVTEXT("{0}°"), Values.FieldOfView);

	case ESetting::VSync:
		return SettingsVideoOnOff(Values.bVSync);

	case ESetting::FrameCap:
		return SettingsVideoCapName(Values.FrameCap);

	case ESetting::Window:
		return SettingsVideoWindowName(Values.Window);

	default:
		return FText::FromString(SettingsRules::ResolutionLabel(Values.Resolution));
	}
}

bool USettingsVideoWidget::SameSetting(ESetting Setting, const SettingsRules::FVideoValues& A, const SettingsRules::FVideoValues& B)
{
	switch (Setting)
	{
	case ESetting::Fov:
		return A.FieldOfView == B.FieldOfView;

	case ESetting::VSync:
		return A.bVSync == B.bVSync;

	case ESetting::FrameCap:
		return A.FrameCap == B.FrameCap;

	case ESetting::Window:
		return A.Window == B.Window;

	default:
		return A.Resolution == B.Resolution;
	}
}

void USettingsVideoWidget::ShowSelected()
{
	const USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	FText Name;
	FText What;

	switch (Selected)
	{
	case ESetting::Fov:
		Name = NSLOCTEXT("Video", "FovName", "Field of view");
		What = NSLOCTEXT("Video", "FovWhat", "How much of the scene you see. A wider view shows more at the edges and makes things look smaller.");
		break;

	case ESetting::VSync:
		Name = NSLOCTEXT("Video", "VSyncName", "V-Sync");
		What = NSLOCTEXT("Video", "VSyncWhat", "Waits for the screen to avoid tearing. It can add a little delay between a click and the picture.");
		break;

	case ESetting::FrameCap:
		Name = NSLOCTEXT("Video", "CapName", "Frame-rate cap");
		What = NSLOCTEXT("Video", "CapWhat", "The game does not draw more frames per second than this. A lower cap keeps the computer cooler and quieter.");
		break;

	case ESetting::Window:
		Name = NSLOCTEXT("Video", "WindowName", "Window mode");
		What = NSLOCTEXT("Video", "WindowWhat", "Windowed keeps a window, Borderless fills the screen without changing it, Fullscreen takes it over. It applies when you press Apply, then asks you to confirm.");
		break;

	default:
		Name = NSLOCTEXT("Video", "ResolutionName", "Resolution");
		What = Settings->GetEditedVideo().Window == EWindowChoice::Borderless
			? NSLOCTEXT("Video", "ResolutionBorderless", "Borderless fills the screen at its own resolution. Choose Windowed or Fullscreen to pick another size.")
			: NSLOCTEXT("Video", "ResolutionWhat", "The size of the picture. It applies when you press Apply, then asks you to confirm.");
		break;
	}

	const SettingsRules::FVideoValues Defaults = Settings->GetDefaultVideo();
	const SettingsRules::FVideoValues& Edited = Settings->GetEditedVideo();
	const SettingsRules::FVideoValues& Applied = Settings->GetAppliedVideo();

	SelectedNameText->SetText(Name);
	WhatText->SetText(What);

	DefaultText->SetText(Selected == ESetting::Resolution ? FText::Format(NSLOCTEXT("Video", "NativeResolution", "Native: {0}"), ValueText(Selected, Defaults)) : ValueText(Selected, Defaults));

	// The value in use; when the page holds another one, it says so.
	NowText->SetText(SameSetting(Selected, Edited, Applied)
		? ValueText(Selected, Applied)
		: FText::Format(NSLOCTEXT("Video", "NowNotApplied", "{0}, not applied yet"), ValueText(Selected, Edited)));

	ResetSettingButton->SetIsEnabled(!SameSetting(Selected, Edited, Defaults));
}

void USettingsVideoWidget::Select(ESetting Setting)
{
	Selected = Setting;

	FovRow->SetSelected(Setting == ESetting::Fov);
	VSyncRow->SetSelected(Setting == ESetting::VSync);
	CapRow->SetSelected(Setting == ESetting::FrameCap);
	WindowRow->SetSelected(Setting == ESetting::Window);
	ResolutionRow->SetSelected(Setting == ESetting::Resolution);

	ShowSelected();
}

void USettingsVideoWidget::HandleRowSelected(FName /*Id*/, ESetting Setting)
{
	Select(Setting);
}

// ---- the controls

void USettingsVideoWidget::HandleFovChanged(float Value)
{
	USettingsSubsystem* Settings = GetSettings();

	if (bRefreshing || !Settings)
	{
		return;
	}

	SettingsRules::FVideoValues Values = Settings->GetEditedVideo();
	Values.FieldOfView = FMath::RoundToInt(Value);

	Select(ESetting::Fov);
	Settings->SetEditedVideo(Values);
}

void USettingsVideoWidget::HandleFovPressed()
{
	Select(ESetting::Fov);
}

void USettingsVideoWidget::HandleVSyncClicked()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		SettingsRules::FVideoValues Values = Settings->GetEditedVideo();
		Values.bVSync = !Values.bVSync;

		Select(ESetting::VSync);
		Settings->SetEditedVideo(Values);
	}
}

void USettingsVideoWidget::HandleCapChanged(FString /*Item*/, ESelectInfo::Type SelectInfo)
{
	USettingsSubsystem* Settings = GetSettings();
	const int32 Index = CapCombo->GetSelectedIndex();

	if (bRefreshing || !Settings || !SettingsRules::FrameCapOptions().IsValidIndex(Index))
	{
		return;
	}

	SettingsRules::FVideoValues Values = Settings->GetEditedVideo();
	Values.FrameCap = SettingsRules::FrameCapOptions()[Index];

	Select(ESetting::FrameCap);
	Settings->SetEditedVideo(Values);
}

void USettingsVideoWidget::HandleCapOpening()
{
	Select(ESetting::FrameCap);
}

void USettingsVideoWidget::SetWindow(SettingsRules::EWindowChoice Choice)
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		SettingsRules::FVideoValues Values = Settings->GetEditedVideo();
		Values.Window = Choice;

		Select(ESetting::Window);
		Settings->SetEditedVideo(Values);
	}
}

void USettingsVideoWidget::HandleWindowedClicked()
{
	SetWindow(EWindowChoice::Windowed);
}

void USettingsVideoWidget::HandleBorderlessClicked()
{
	SetWindow(EWindowChoice::Borderless);
}

void USettingsVideoWidget::HandleFullscreenClicked()
{
	SetWindow(EWindowChoice::Fullscreen);
}

void USettingsVideoWidget::HandleResolutionChanged(FString /*Item*/, ESelectInfo::Type SelectInfo)
{
	USettingsSubsystem* Settings = GetSettings();
	const int32 Index = ResolutionCombo->GetSelectedIndex();

	if (bRefreshing || !Settings || !ResolutionList.IsValidIndex(Index))
	{
		return;
	}

	SettingsRules::FVideoValues Values = Settings->GetEditedVideo();
	Values.Resolution = ResolutionList[Index];

	Select(ESetting::Resolution);
	Settings->SetEditedVideo(Values);
}

void USettingsVideoWidget::HandleResolutionOpening()
{
	Select(ESetting::Resolution);
}

void USettingsVideoWidget::HandleApplyClicked()
{
	if (USettingsSubsystem* Settings = GetSettings())
	{
		Settings->ApplyVideo();
	}
}

void USettingsVideoWidget::HandleResetSettingClicked()
{
	USettingsSubsystem* Settings = GetSettings();

	if (!Settings)
	{
		return;
	}

	const SettingsRules::FVideoValues Defaults = Settings->GetDefaultVideo();
	SettingsRules::FVideoValues Values = Settings->GetEditedVideo();

	switch (Selected)
	{
	case ESetting::Fov:
		Values.FieldOfView = Defaults.FieldOfView;
		break;

	case ESetting::VSync:
		Values.bVSync = Defaults.bVSync;
		break;

	case ESetting::FrameCap:
		Values.FrameCap = Defaults.FrameCap;
		break;

	case ESetting::Window:
		Values.Window = Defaults.Window;
		break;

	default:
		Values.Resolution = Defaults.Resolution;
		break;
	}

	Settings->SetEditedVideo(Values);
}
