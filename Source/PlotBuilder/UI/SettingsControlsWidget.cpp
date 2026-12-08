#include "SettingsControlsWidget.h"
#include "ControlRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/LocalPlayer.h"
#include "PlotBuilder.h"

namespace
{
	/** The label of the line that may share a key with this one on purpose (Interact and Rotate right), or empty: the "Shared with" pill of the row. */
	FText SettingsControlsSharedLabel(const UControlsSubsystem* Controls, const TArray<FControlsLine>& Lines, const FControlsLine& Line)
	{
		if (!Controls || Line.Row.bFixed)
		{
			return FText::GetEmpty();
		}

		FName Other = Controls->SharedWith(Line.Row.Id, ControlsRules::ESlot::Primary);

		if (Other.IsNone())
		{
			Other = Controls->SharedWith(Line.Row.Id, ControlsRules::ESlot::Alternate);
		}

		const FControlsLine* OtherLine = Lines.FindByPredicate([Other](const FControlsLine& Candidate) { return Candidate.Row.Id == Other; });

		return OtherLine ? OtherLine->Label : FText::GetEmpty();
	}

	/** What the sensitivity slider says: the speed of the look as a share of the original one (25% at the left end, 100% in the middle, 400% at the right end), not the position of the slider. */
	FText SettingsControlsMouseText(float Slider)
	{
		return FText::Format(INVTEXT("{0}%"), FMath::RoundToInt(ControlsRules::LookScale(Slider) * 100.f));
	}
}

UControlsSubsystem* USettingsControlsWidget::GetControls() const
{
	return ULocalPlayer::GetSubsystem<UControlsSubsystem>(GetOwningLocalPlayer());
}

void USettingsControlsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	MouseSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsControlsWidget::HandleSliderChanged);
	MouseSlider->OnMouseCaptureEnd.AddUniqueDynamic(this, &USettingsControlsWidget::HandleSliderReleased);
	InvertButton->OnClicked.AddUniqueDynamic(this, &USettingsControlsWidget::HandleInvertClicked);
	CancelButton->OnClicked.AddUniqueDynamic(this, &USettingsControlsWidget::HandleCancelClicked);
	SwapButton->OnClicked.AddUniqueDynamic(this, &USettingsControlsWidget::HandleSwapClicked);
	ResetRowButton->OnClicked.AddUniqueDynamic(this, &USettingsControlsWidget::HandleResetRowClicked);

	if (SearchBox)
	{
		SearchBox->OnTextChanged.AddUniqueDynamic(this, &USettingsControlsWidget::HandleSearchChanged);
	}
}

void USettingsControlsWidget::NativeDestruct()
{
	OnPageHidden();

	Super::NativeDestruct();
}

void USettingsControlsWidget::OnPageShown()
{
	UControlsSubsystem* Controls = GetControls();

	if (Controls && !ChangedHandle.IsValid())
	{
		ChangedHandle = Controls->OnChanged.AddUObject(this, &USettingsControlsWidget::HandleControlsChanged);
	}

	SelectedId = NAME_None;
	bCapturing = false;
	bConflictOpen = false;

	// The list always starts whole. The query is cleared first, so the box's own change notice finds nothing to redo.
	SearchQuery.Reset();

	if (SearchBox)
	{
		SearchBox->SetText(FText::GetEmpty());
	}

	RebuildList();
	ShowMouse();
	ShowSelected();
	ShowFooter();
	CloseQuestion();
	SetMessage(FText::GetEmpty(), false);
	OnListChanged.Broadcast();
}

void USettingsControlsWidget::OnPageHidden()
{
	if (ChangedHandle.IsValid())
	{
		if (UControlsSubsystem* Controls = GetControls())
		{
			Controls->OnChanged.Remove(ChangedHandle);

			// The slider writes the file when the pointer lets go; a value moved another way (the keyboard) is written here, when the page closes.
			Controls->SaveMouse();
		}

		ChangedHandle.Reset();
	}

	CancelOpenState();
}

bool USettingsControlsWidget::CancelOpenState()
{
	if (bCapturing)
	{
		EndCapture();
		SetMessage(FText::GetEmpty(), false);
		return true;
	}

	if (bConflictOpen)
	{
		CloseQuestion();
		return true;
	}

	return false;
}

int32 USettingsControlsWidget::CountChanged() const
{
	int32 Count = 0;

	for (const FControlsLine& Line : Lines)
	{
		Count += Line.bChanged ? 1 : 0;
	}

	return Count;
}

void USettingsControlsWidget::ResetAll()
{
	CancelOpenState();

	if (UControlsSubsystem* Controls = GetControls())
	{
		Controls->ResetAll();
	}
}

// ---- the list

void USettingsControlsWidget::RebuildList()
{
	ListHost->ClearChildren();
	Rows.Reset();

	UControlsSubsystem* Controls = GetControls();
	Lines = Controls ? Controls->GetLines() : TArray<FControlsLine>();

	if (!RowClass)
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("USettingsControlsWidget: no RowClass set, the list stays empty."));
		return;
	}

	const auto NewRow = [this]() -> UControlRowWidget*
	{
		UControlRowWidget* Row = CreateWidget<UControlRowWidget>(this, RowClass);

		if (Row)
		{
			Row->OnSelected.AddUObject(this, &USettingsControlsWidget::HandleRowSelected);
			Row->OnSlotClicked.AddUObject(this, &USettingsControlsWidget::HandleSlotClicked);
			Row->OnResetClicked.AddUObject(this, &USettingsControlsWidget::HandleRowReset);
		}

		return Row;
	};

	FString Group;
	int32 Shown = 0;

	for (const FControlsLine& Line : Lines)
	{
		// The search hides the lines that do not match, and the title of a group with no line left.
		if (!IsShownBySearch(Line))
		{
			continue;
		}

		++Shown;
		const FString LineGroup = Line.Category.ToString();

		if (LineGroup != Group)
		{
			Group = LineGroup;

			if (UControlRowWidget* Title = NewRow())
			{
				Title->ShowGroup(Line.Category);
				ListHost->AddChild(Title);
			}
		}

		if (UControlRowWidget* Row = NewRow())
		{
			Row->ShowLine(Line, SettingsControlsSharedLabel(Controls, Lines, Line));
			Rows.Add(Line.Row.Id, Row);
			ListHost->AddChild(Row);
		}
	}

	if (NoResultText)
	{
		NoResultText->SetVisibility(Shown == 0 && !Lines.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (SearchBox)
	{
		SearchBox->SetHintText(FText::Format(NSLOCTEXT("Controls", "SearchHint", "Search {0} actions"), Lines.Num()));
	}
}

bool USettingsControlsWidget::IsShownBySearch(const FControlsLine& Line) const
{
	const FText Keys = Line.Row.bFixed ? Line.FixedKeyText : KeysText(Line.Row.Primary, Line.Row.Alternate);

	return ControlsRules::MatchesSearch(SearchQuery, Line.Label.ToString(), Line.Category.ToString(), Keys.ToString());
}

void USettingsControlsWidget::HandleSearchChanged(const FText& Text)
{
	const FString Typed = Text.ToString();

	if (Typed == SearchQuery)
	{
		return;
	}

	// A key cap waiting for a key or a question about a swap does not survive its line leaving the list.
	CancelOpenState();

	SearchQuery = Typed;
	RebuildList();
	ShowSelected();
}

void USettingsControlsWidget::RefreshList()
{
	UControlsSubsystem* Controls = GetControls();
	TArray<FControlsLine> Fresh = Controls ? Controls->GetLines() : TArray<FControlsLine>();

	bool bSame = Fresh.Num() == Lines.Num();

	for (int32 Index = 0; bSame && Index < Fresh.Num(); ++Index)
	{
		bSame = Fresh[Index].Row.Id == Lines[Index].Row.Id;
	}

	// A search on a key's name can change which lines show when a key changes: the list is made again then.
	if (!bSame || !SearchQuery.IsEmpty())
	{
		RebuildList();
		return;
	}

	// The same lines: the rows are written again in place, so the list keeps where it was scrolled to.
	Lines = MoveTemp(Fresh);

	for (const FControlsLine& Line : Lines)
	{
		TObjectPtr<UControlRowWidget>* Row = Rows.Find(Line.Row.Id);

		if (!Row)
		{
			continue;
		}

		(*Row)->ShowLine(Line, SettingsControlsSharedLabel(Controls, Lines, Line));
	}
}

void USettingsControlsWidget::HandleControlsChanged()
{
	RefreshList();
	ShowSelected();
	ShowFooter();
	OnListChanged.Broadcast();
}

const FControlsLine* USettingsControlsWidget::FindLine(FName Id) const
{
	return Lines.FindByPredicate([Id](const FControlsLine& Line) { return Line.Row.Id == Id; });
}

FText USettingsControlsWidget::KeysText(const FKey& Primary, const FKey& Alternate)
{
	TArray<FString> Parts;

	if (Primary.IsValid())
	{
		Parts.Add(ControlsRules::KeyLabel(Primary));
	}

	if (Alternate.IsValid())
	{
		Parts.Add(ControlsRules::KeyLabel(Alternate));
	}

	return Parts.IsEmpty() ? NSLOCTEXT("Controls", "NoKey", "No key") : FText::FromString(FString::Join(Parts, TEXT(" / ")));
}

// ---- the mouse

void USettingsControlsWidget::ShowMouse()
{
	const UControlsSubsystem* Controls = GetControls();

	if (!Controls)
	{
		return;
	}

	MouseSlider->SetValue(Controls->GetMouseSensitivity());
	MouseValueText->SetText(SettingsControlsMouseText(Controls->GetMouseSensitivity()));

	const bool bOn = Controls->IsLookInverted();
	InvertText->SetText(bOn ? NSLOCTEXT("Controls", "On", "On") : NSLOCTEXT("Controls", "Off", "Off"));
	InvertTrack->SetHorizontalAlignment(bOn ? HAlign_Right : HAlign_Left);

	if (Style)
	{
		InvertTrack->SetBrush(UUIStyle::MakeRounded(bOn ? Style->Accent : Style->SlotBorder, 12.f));
	}
}

void USettingsControlsWidget::HandleSliderChanged(float Value)
{
	if (UControlsSubsystem* Controls = GetControls())
	{
		// While the slider is dragged only the value moves; it is written once, when the pointer lets go.
		// The slider moves by hundredths. A smooth drag lands on 0.498 or 0.503, which reads 99% or 101%, and 100% in the middle could not be hit.
		const float Snapped = FMath::RoundToFloat(Value * 100.f) / 100.f;

		if (!FMath::IsNearlyEqual(Snapped, Value))
		{
			MouseSlider->SetValue(Snapped);
		}

		Controls->SetMouseSensitivity(Snapped, false);
		MouseValueText->SetText(SettingsControlsMouseText(Controls->GetMouseSensitivity()));
	}
}

void USettingsControlsWidget::HandleSliderReleased()
{
	if (const UControlsSubsystem* Controls = GetControls())
	{
		Controls->SaveMouse();
	}
}

void USettingsControlsWidget::HandleInvertClicked()
{
	if (UControlsSubsystem* Controls = GetControls())
	{
		Controls->SetLookInverted(!Controls->IsLookInverted());
		ShowMouse();
	}
}

// ---- the side panel and the footer

void USettingsControlsWidget::ShowSelected()
{
	const FControlsLine* Line = FindLine(SelectedId);

	SelectedNameText->SetText(Line ? Line->Label : NSLOCTEXT("Controls", "NoSelection", "Select an action"));
	DefaultText->SetText(Line ? (Line->Row.bFixed ? Line->FixedKeyText : KeysText(Line->DefaultPrimary, Line->DefaultAlternate)) : FText::GetEmpty());
	NowText->SetText(Line ? (Line->Row.bFixed ? Line->FixedKeyText : KeysText(Line->Row.Primary, Line->Row.Alternate)) : FText::GetEmpty());
	ResetRowButton->SetIsEnabled(Line && Line->bChanged);

	for (const TPair<FName, TObjectPtr<UControlRowWidget>>& Pair : Rows)
	{
		Pair.Value->SetSelected(Pair.Key == SelectedId);
	}
}

void USettingsControlsWidget::ShowFooter()
{
	const UControlsSubsystem* Controls = GetControls();
	const int32 NoKey = Controls ? Controls->CountWithoutKey() : 0;
	const int32 Changed = CountChanged();

	if (NoKey > 0)
	{
		FooterText->SetText(FText::Format(NSLOCTEXT("Controls", "NoKeyCount", "{0} {0}|plural(one=action has,other=actions have) no key"), NoKey));

		if (Style)
		{
			FooterText->SetColorAndOpacity(FSlateColor(Style->Danger));
		}
	}
	else
	{
		FooterText->SetText(Changed > 0 ? FText::Format(NSLOCTEXT("Controls", "ChangedCount", "{0} changed"), Changed) : FText::GetEmpty());

		if (Style)
		{
			FooterText->SetColorAndOpacity(FSlateColor(Style->TextMuted));
		}
	}
}

void USettingsControlsWidget::SetMessage(const FText& Text, bool bDanger)
{
	MessageText->SetText(Text);

	if (Style)
	{
		MessageText->SetColorAndOpacity(FSlateColor(bDanger ? Style->Danger : Style->TextMuted));
	}
}

// ---- clicks on the list

void USettingsControlsWidget::HandleRowSelected(FName Id)
{
	CancelOpenState();

	SelectedId = Id;
	ShowSelected();
}

void USettingsControlsWidget::HandleRowReset(FName Id)
{
	CancelOpenState();

	if (UControlsSubsystem* Controls = GetControls())
	{
		Controls->ResetRow(Id);
	}
}

void USettingsControlsWidget::HandleResetRowClicked()
{
	HandleRowReset(SelectedId);
}

void USettingsControlsWidget::HandleSlotClicked(FName Id, ControlsRules::ESlot KeySlot)
{
	BeginCapture(Id, KeySlot);
}

// ---- waiting for a key

void USettingsControlsWidget::BeginCapture(FName Id, ControlsRules::ESlot KeySlot)
{
	CancelOpenState();

	const FControlsLine* Line = FindLine(Id);
	TObjectPtr<UControlRowWidget>* Row = Rows.Find(Id);

	if (!Line || !Row || Line->Row.bFixed)
	{
		return;
	}

	bCapturing = true;
	CapturingId = Id;
	CapturingSlot = KeySlot;
	SelectedId = Id;

	ShowSelected();
	(*Row)->SetCapState(KeySlot, EKeyCapState::Capturing);

	// The wheel can be a key too: the list must not eat it while a cap is waiting.
	ListHost->SetConsumeMouseWheel(EConsumeMouseWheel::Never);

	SetMessage(FText::Format(NSLOCTEXT("Controls", "WaitingForKey", "Press the new key.\nIt becomes the {0} key of {1}."),
		KeySlot == ControlsRules::ESlot::Primary ? NSLOCTEXT("Controls", "Primary", "primary") : NSLOCTEXT("Controls", "Alternate", "alternate"), Line->Label), false);
}

void USettingsControlsWidget::EndCapture()
{
	if (!bCapturing)
	{
		return;
	}

	bCapturing = false;
	ListHost->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);

	if (TObjectPtr<UControlRowWidget>* Row = Rows.Find(CapturingId))
	{
		(*Row)->SetCapState(CapturingSlot, EKeyCapState::Normal);
	}
}

void USettingsControlsWidget::ClearCaptured()
{
	if (!bCapturing)
	{
		return;
	}

	const FName Id = CapturingId;
	const ControlsRules::ESlot KeySlot = CapturingSlot;

	EndCapture();
	SetMessage(FText::GetEmpty(), false);

	if (UControlsSubsystem* Controls = GetControls())
	{
		Controls->TryBind(Id, KeySlot, FKey());
	}
}

void USettingsControlsWidget::HandleCapturedKey(const FKey& Key)
{
	UControlsSubsystem* Controls = GetControls();

	// The mouse movement, the sticks and the buttons of a pad are not keys of this list.
	if (!bCapturing || !Controls || !Key.IsValid() || Key.IsGamepadKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D())
	{
		return;
	}

	const ControlsRules::FBindCheck Check = Controls->CheckBind(CapturingId, CapturingSlot, Key);

	switch (Check.Result)
	{
	case ControlsRules::EBindResult::Ok:
	{
		const FName Id = CapturingId;
		const ControlsRules::ESlot KeySlot = CapturingSlot;

		EndCapture();
		SetMessage(FText::GetEmpty(), false);
		Controls->TryBind(Id, KeySlot, Key);
		break;
	}

	case ControlsRules::EBindResult::Reserved:
		// The wait goes on: the player presses another key.
		SetMessage(FText::Format(NSLOCTEXT("Controls", "Reserved", "This key is reserved for {0}.\nPress another key. Esc cancels."), FText::FromString(Controls->ReservedFor(Key))), true);
		break;

	case ControlsRules::EBindResult::Conflict:
		OpenQuestion(Key, Check);
		break;

	default:
		// Unchanged, or a line that is gone: nothing to do but stop waiting.
		EndCapture();
		SetMessage(FText::GetEmpty(), false);
		break;
	}
}

// ---- the question: that key is used

void USettingsControlsWidget::OpenQuestion(const FKey& Key, const ControlsRules::FBindCheck& Check)
{
	const FControlsLine* Edited = FindLine(CapturingId);

	if (!Edited)
	{
		EndCapture();
		return;
	}

	QuestionId = CapturingId;
	QuestionSlot = CapturingSlot;
	QuestionKey = Key;

	const FText Label = Edited->Label;
	const FKey OldKey = Edited->Row.GetKey(QuestionSlot);

	EndCapture();
	bConflictOpen = true;

	if (TObjectPtr<UControlRowWidget>* Row = Rows.Find(QuestionId))
	{
		(*Row)->SetCapState(QuestionSlot, EKeyCapState::Conflict);
	}

	const FText KeyName = FText::FromString(ControlsRules::KeyLabel(Key));
	FText Head;
	FText Tail;

	if (Check.Conflicts.Num() == 1 && Check.Conflicts[0] == QuestionId)
	{
		// The other key of the same line: the two keys trade places.
		Head = FText::Format(NSLOCTEXT("Controls", "OwnOtherKey", "{0} is already the other key of {1}."), KeyName, Label);
		Tail = NSLOCTEXT("Controls", "SwapOwn", "Swap keys: the two keys trade places. Or cancel.");
	}
	else
	{
		TArray<FString> Names;

		for (const FName& Holder : Check.Conflicts)
		{
			if (const FControlsLine* HolderLine = FindLine(Holder))
			{
				Names.Add(HolderLine->Label.ToString());
			}
		}

		const FText Holders = FText::FromString(FString::Join(Names, TEXT(" and ")));
		Head = FText::Format(NSLOCTEXT("Controls", "KeyUsed", "{0} is already used by {1}."), KeyName, Holders);

		if (!Check.bCanSwap)
		{
			Tail = NSLOCTEXT("Controls", "FreeFirst", "Free that key first, or cancel.");
		}
		else if (OldKey.IsValid())
		{
			const FText Old = FText::FromString(ControlsRules::KeyLabel(OldKey));
			Tail = FText::Format(NSLOCTEXT("Controls", "SwapKeys", "Swap keys: that action takes {0}. Or cancel to keep {0} on {1}."), Old, Label);
		}
		else
		{
			Tail = NSLOCTEXT("Controls", "SwapKeysNoOld", "Swap keys: that action is left without a key. Or cancel.");
		}
	}

	SetMessage(FText::Format(INVTEXT("{0}\n{1}"), Head, Tail), true);

	QuestionButtons->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SwapButton->SetVisibility(Check.bCanSwap ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void USettingsControlsWidget::CloseQuestion()
{
	if (bConflictOpen)
	{
		bConflictOpen = false;

		if (TObjectPtr<UControlRowWidget>* Row = Rows.Find(QuestionId))
		{
			(*Row)->SetCapState(QuestionSlot, EKeyCapState::Normal);
		}

		SetMessage(FText::GetEmpty(), false);
	}

	QuestionButtons->SetVisibility(ESlateVisibility::Collapsed);
}

void USettingsControlsWidget::HandleCancelClicked()
{
	CloseQuestion();
}

void USettingsControlsWidget::HandleSwapClicked()
{
	if (!bConflictOpen)
	{
		return;
	}

	const FName Id = QuestionId;
	const ControlsRules::ESlot KeySlot = QuestionSlot;
	const FKey Key = QuestionKey;

	CloseQuestion();

	if (UControlsSubsystem* Controls = GetControls())
	{
		Controls->SwapKeys(Id, KeySlot, Key);
	}
}
