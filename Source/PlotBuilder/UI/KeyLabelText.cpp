#include "KeyLabelText.h"
#include "Controls/ControlsSubsystem.h"
#include "Engine/LocalPlayer.h"

void UKeyLabelText::OnWidgetRebuilt()
{
	Super::OnWidgetRebuilt();

	UControlsSubsystem* Controls = ULocalPlayer::GetSubsystem<UControlsSubsystem>(GetOwningLocalPlayer());

	if (Controls && !Action.IsNone() && !ChangedHandle.IsValid())
	{
		ChangedHandle = Controls->OnChanged.AddUObject(this, &UKeyLabelText::Refresh);
	}

	Refresh();
}

void UKeyLabelText::ReleaseSlateResources(bool bReleaseChildren)
{
	if (ChangedHandle.IsValid())
	{
		if (UControlsSubsystem* Controls = ULocalPlayer::GetSubsystem<UControlsSubsystem>(GetOwningLocalPlayer()))
		{
			Controls->OnChanged.Remove(ChangedHandle);
		}

		ChangedHandle.Reset();
	}

	Super::ReleaseSlateResources(bReleaseChildren);
}

void UKeyLabelText::Refresh()
{
	const UControlsSubsystem* Controls = ULocalPlayer::GetSubsystem<UControlsSubsystem>(GetOwningLocalPlayer());

	if (!Controls || !Controls->IsEnabled() || Action.IsNone())
	{
		return;
	}

	const FString Key = Controls->GetKeyText(Action);

	// An action left without a key shows a dash, not a stale default.
	SetText(FText::Format(Pattern, FText::FromString(Key.IsEmpty() ? FString(TEXT("-")) : Key)));
}
