#include "ControlRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

void UControlRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	LabelButton->OnClicked.AddUniqueDynamic(this, &UControlRowWidget::HandleLabel);
	PrimaryButton->OnClicked.AddUniqueDynamic(this, &UControlRowWidget::HandlePrimary);
	AlternateButton->OnClicked.AddUniqueDynamic(this, &UControlRowWidget::HandleAlternate);
	ResetButton->OnClicked.AddUniqueDynamic(this, &UControlRowWidget::HandleReset);
}

void UControlRowWidget::ShowGroup(const FText& Title)
{
	bGroup = true;
	Id = NAME_None;

	GroupText->SetText(Title);
	GroupText->SetVisibility(ESlateVisibility::HitTestInvisible);
	LineContent->SetVisibility(ESlateVisibility::Collapsed);
	RowBackground->SetBrush(UUIStyle::MakeRounded(FLinearColor::Transparent, 0.f));

	if (SelectBar)
	{
		SelectBar->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UControlRowWidget::ShowLine(const FControlsLine& Line, const FText& SharedWithLabel)
{
	bGroup = false;
	bFixed = Line.Row.bFixed;
	Id = Line.Row.Id;
	PrimaryKey = Line.Row.Primary;
	AlternateKey = Line.Row.Alternate;
	FixedKeyText = Line.FixedKeyText;

	GroupText->SetVisibility(ESlateVisibility::Collapsed);
	LineContent->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	LabelText->SetText(Line.Label);

	if (Style)
	{
		LabelText->SetColorAndOpacity(FSlateColor(bFixed ? Style->TextMuted : Style->TextPrimary));
	}

	if (SharedPill)
	{
		const bool bShared = !SharedWithLabel.IsEmpty();
		SharedPill->SetVisibility(bShared ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		if (bShared && SharedText)
		{
			SharedText->SetText(FText::Format(NSLOCTEXT("Controls", "SharedWith", "Shared with {0}"), SharedWithLabel));
		}
	}

	if (ChangedDot)
	{
		ChangedDot->SetVisibility(Line.bChanged ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// A fixed line has a padlock and nothing to click, a changed one has its Reset link.
	if (LockMark)
	{
		LockMark->SetVisibility(bFixed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	ResetButton->SetVisibility(Line.bChanged && !bFixed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LabelButton->SetIsEnabled(!bFixed);
	PrimaryButton->SetIsEnabled(!bFixed);
	AlternateButton->SetIsEnabled(!bFixed);

	SetCapState(ControlsRules::ESlot::Primary, EKeyCapState::Normal);
	SetCapState(ControlsRules::ESlot::Alternate, EKeyCapState::Normal);
}

void UControlRowWidget::SetSelected(bool bSelected)
{
	if (bGroup || !Style)
	{
		return;
	}

	RowBackground->SetBrush(UUIStyle::MakeRounded(bSelected ? Style->RowActive : FLinearColor::Transparent, 0.f));

	if (SelectBar)
	{
		SelectBar->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UControlRowWidget::SetCapState(ControlsRules::ESlot KeySlot, EKeyCapState State)
{
	const bool bPrimary = KeySlot == ControlsRules::ESlot::Primary;
	UBorder* Cap = bPrimary ? PrimaryCap.Get() : AlternateCap.Get();
	UTextBlock* Text = bPrimary ? PrimaryText.Get() : AlternateText.Get();
	const FKey& Key = bPrimary ? PrimaryKey : AlternateKey;

	// Normal means "whatever the line says": a fixed line is fixed, no key is an empty cap, a key is a key.
	if (State == EKeyCapState::Normal)
	{
		State = bFixed ? EKeyCapState::Fixed : (Key.IsValid() ? EKeyCapState::Normal : EKeyCapState::Empty);
	}

	ApplyCap(Cap, Text, Key, bPrimary ? FixedKeyText : FText::FromString(TEXT("-")), State);
}

void UControlRowWidget::ApplyCap(UBorder* Cap, UTextBlock* Text, const FKey& Key, const FText& FixedText, EKeyCapState State) const
{
	if (!Style)
	{
		return;
	}

	FLinearColor Fill = Style->FieldBackground;
	FLinearColor Outline = Style->SlotBorder;
	FLinearColor Ink = Style->TextPrimary;
	float OutlineWidth = 1.f;
	FText Label = FText::FromString(ControlsRules::KeyLabel(Key));

	switch (State)
	{
	case EKeyCapState::Normal:
		break;

	case EKeyCapState::Empty:
		Fill = FLinearColor::Transparent;
		Outline = Style->Line;
		Ink = Style->TextMuted;
		Label = FText::FromString(TEXT("+"));
		break;

	case EKeyCapState::Fixed:
		Fill = FLinearColor::Transparent;
		Outline = Style->Line;
		Ink = Style->TextMuted;
		Label = FixedText;
		break;

	case EKeyCapState::Capturing:
		Fill = Style->RowActive;
		Outline = Style->Accent;
		Ink = Style->Accent;
		OutlineWidth = 2.f;
		Label = NSLOCTEXT("Controls", "PressAKey", "Press a key...");
		break;

	case EKeyCapState::Conflict:
		Outline = Style->Danger;
		OutlineWidth = 2.f;
		break;
	}

	Cap->SetBrush(UUIStyle::MakeRounded(Fill, 6.f, Outline, OutlineWidth));
	Text->SetText(Label);
	Text->SetColorAndOpacity(FSlateColor(Ink));
}

void UControlRowWidget::HandleLabel()
{
	OnSelected.Broadcast(Id);
}

void UControlRowWidget::HandlePrimary()
{
	OnSlotClicked.Broadcast(Id, ControlsRules::ESlot::Primary);
}

void UControlRowWidget::HandleAlternate()
{
	OnSlotClicked.Broadcast(Id, ControlsRules::ESlot::Alternate);
}

void UControlRowWidget::HandleReset()
{
	OnResetClicked.Broadcast(Id);
}
