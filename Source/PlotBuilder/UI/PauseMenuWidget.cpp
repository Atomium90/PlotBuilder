#include "PauseMenuWidget.h"
#include "SettingsControlsWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Components/WidgetSwitcher.h"
#include "Containers/Ticker.h"
#include "Controls/ControlsRules.h"
#include "Engine/GameInstance.h"
#include "Flow/GameFlowSubsystem.h"
#include "GameMapsSettings.h"
#include "GameFramework/PlayerController.h"
#include "Home/HomeDirector.h"
#include "Input/Events.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Progress/ProgressSubsystem.h"

UPauseMenuWidget::UPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Escape is answered here, one step at a time (see AnswerEscape), and the game stands still while this screen is open.
	bCloseOnEscape = false;
	bPausesGame = true;
}

void UPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ResumeButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleResume);
	SettingsButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleSettings);
	BackButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleBack);
	WarehouseButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleWarehouse);
	QuitButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleQuit);
	ResetSectionButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleResetSection);
	ConfirmYesButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleConfirmYes);
	ConfirmNoButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleConfirmNo);

	ControlsPage->OnListChanged.AddUObject(this, &UPauseMenuWidget::HandleListChanged);
}

void UPauseMenuWidget::OnScreenOpened()
{
	Super::OnScreenOpened();

	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->Refresh();
		Place = PauseRules::PlaceFor(Flow->GetState());
	}
	else
	{
		Place = PauseRules::EPlace::Hub;
	}

	ApplyPlace();
	HideConfirm();
	ShowMenuPage();
}

void UPauseMenuWidget::OnScreenClosed()
{
	ControlsPage->OnPageHidden();
	HideConfirm();

	Super::OnScreenClosed();
}

// ---- the entries

void UPauseMenuWidget::ApplyPlace()
{
	const PauseRules::FEntryPlan Plan = PauseRules::PlanFor(Place);

	switch (Place)
	{
	case PauseRules::EPlace::Home:
		PlaceText->SetText(NSLOCTEXT("Pause", "PlaceHome", "Your home"));
		StatusText->SetText(NSLOCTEXT("Pause", "StatusHome", "Your house is saved when you leave"));
		break;

	case PauseRules::EPlace::Mission:
		PlaceText->SetText(NSLOCTEXT("Pause", "PlaceMission", "Mission site"));
		StatusText->SetText(NSLOCTEXT("Pause", "StatusMission", "Mission in progress: not saved"));
		break;

	default:
		PlaceText->SetText(NSLOCTEXT("Pause", "PlaceHub", "Warehouse"));
		StatusText->SetText(NSLOCTEXT("Pause", "StatusHub", "Progress saved"));
		break;
	}

	NotebookTile->SetVisibility(Plan.Notebook == PauseRules::EEntryState::Hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	WarehouseTile->SetVisibility(Plan.Warehouse == PauseRules::EEntryState::Hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	const bool bWarehouseOn = Plan.Warehouse == PauseRules::EEntryState::Enabled;
	WarehouseButton->SetIsEnabled(bWarehouseOn);
	WarehouseReasonText->SetVisibility(bWarehouseOn ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	WarehouseReasonText->SetText(NSLOCTEXT("Pause", "WarehouseReason", "Leave with the truck"));

	if (Style)
	{
		WarehouseTitleText->SetColorAndOpacity(FSlateColor(bWarehouseOn ? Style->TextPrimary : Style->TextMuted));
	}
}

// ---- the pages

bool UPauseMenuWidget::IsSettingsOpen() const
{
	return PageSwitcher->GetActiveWidgetIndex() == SettingsPageIndex;
}

void UPauseMenuWidget::ShowMenuPage()
{
	ControlsPage->OnPageHidden();
	PageSwitcher->SetActiveWidgetIndex(MenuPageIndex);
	FocusSoon();
}

void UPauseMenuWidget::ShowSettingsPage()
{
	PageSwitcher->SetActiveWidgetIndex(SettingsPageIndex);
	ControlsPage->OnPageShown();

	// The button that was clicked is gone from the screen: the keyboard focus goes to the screen itself, which reads Escape.
	SetKeyboardFocus();
}

void UPauseMenuWidget::HandleListChanged()
{
	if (!ControlsBadgeText)
	{
		return;
	}

	const int32 Changed = ControlsPage->CountChanged();
	ControlsBadgeText->SetText(Changed > 0 ? FText::AsNumber(Changed) : FText::GetEmpty());
}

void UPauseMenuWidget::FocusSoon()
{
	// The HUD gives the keyboard focus to this screen right after OnScreenOpened, so asking now would be undone. The game is paused: its
	// timers do not run, the core ticker does.
	TWeakObjectPtr<UPauseMenuWidget> Weak(this);

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float)
	{
		if (UPauseMenuWidget* Self = Weak.Get())
		{
			Self->FocusEntry();
		}

		return false;
	}));
}

void UPauseMenuWidget::FocusEntry()
{
	if (!IsSettingsOpen() && Confirm == EConfirm::None)
	{
		ResumeButton->SetKeyboardFocus();
	}
	else
	{
		SetKeyboardFocus();
	}
}

// ---- the entries' clicks

void UPauseMenuWidget::HandleResume()
{
	OnCloseRequested.Broadcast();
}

void UPauseMenuWidget::HandleSettings()
{
	ShowSettingsPage();
}

void UPauseMenuWidget::HandleBack()
{
	ShowMenuPage();
}

void UPauseMenuWidget::HandleWarehouse()
{
	// Only at home reaches here (the button is disabled elsewhere). The HUD gives the game its input and its clock back first, then the trip goes on.
	OnCloseRequested.Broadcast();

	// The home keeps itself in the save when the level is about to change: the same notice every door sends.
	if (UProgressSubsystem* Progress = UProgressSubsystem::Get(this))
	{
		Progress->OnBeforeLevelChange.Broadcast();
	}

	// The warehouse is the project's default map.
	UGameplayStatics::OpenLevel(this, FName(*FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap())));
}

void UPauseMenuWidget::HandleQuit()
{
	ShowConfirm(EConfirm::Quit);
}

void UPauseMenuWidget::HandleResetSection()
{
	ShowConfirm(EConfirm::ResetControls);
}

// ---- the confirmation card

void UPauseMenuWidget::ShowConfirm(EConfirm Kind)
{
	Confirm = Kind;

	FText Title;
	FText Warning;
	FText Body;
	FText Yes;
	bool bDanger = false;

	if (Kind == EConfirm::ResetControls)
	{
		Title = NSLOCTEXT("Pause", "ResetTitle", "Reset controls?");
		Body = NSLOCTEXT("Pause", "ResetBody", "Every key goes back to its default. The mouse settings stay.");
		Yes = NSLOCTEXT("Pause", "ResetYes", "Reset");
	}
	else
	{
		Title = NSLOCTEXT("Pause", "QuitTitle", "Quit the game?");

		switch (PauseRules::QuitKindFor(Place))
		{
		case PauseRules::EQuitKind::SaveHouse:
			Body = NSLOCTEXT("Pause", "QuitHome", "Your house is saved first.\nYour money, tools and parcel are saved.");
			Yes = NSLOCTEXT("Pause", "QuitHomeYes", "Save and quit");
			break;

		case PauseRules::EQuitKind::LoseMission:
			Warning = NSLOCTEXT("Pause", "QuitMissionLoss", "The demolition in progress is lost and the contract is not paid.");
			Body = NSLOCTEXT("Pause", "QuitMission", "Your money and tools are kept.");
			Yes = NSLOCTEXT("Pause", "QuitYes", "Quit game");
			bDanger = true;
			break;

		default:
			Body = NSLOCTEXT("Pause", "QuitHub", "Your money, tools and parcel are saved.");
			Yes = NSLOCTEXT("Pause", "QuitYes", "Quit game");
			break;
		}
	}

	ConfirmTitleText->SetText(Title);
	ConfirmWarningText->SetText(Warning);
	ConfirmWarningText->SetVisibility(Warning.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ConfirmBodyText->SetText(Body);
	ConfirmYesLabel->SetText(Yes);

	// A quit that loses work is outlined in the danger colour and the focus starts on Cancel; the others are the accent button and take the focus.
	if (Style)
	{
		ConfirmYesLook->SetBrush(bDanger ? UUIStyle::MakeRounded(FLinearColor::Transparent, 10.f, Style->Danger, 2.f) : UUIStyle::MakeRounded(Style->Accent, 10.f));
		ConfirmYesLabel->SetColorAndOpacity(FSlateColor(bDanger ? Style->Danger : Style->AccentText));
	}

	ConfirmLayer->SetVisibility(ESlateVisibility::Visible);

	if (bDanger)
	{
		ConfirmNoButton->SetKeyboardFocus();
	}
	else
	{
		ConfirmYesButton->SetKeyboardFocus();
	}
}

void UPauseMenuWidget::HideConfirm()
{
	Confirm = EConfirm::None;
	ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed);
}

void UPauseMenuWidget::HandleConfirmNo()
{
	HideConfirm();
	FocusEntry();
}

void UPauseMenuWidget::HandleConfirmYes()
{
	const EConfirm Asked = Confirm;
	HideConfirm();

	if (Asked == EConfirm::ResetControls)
	{
		ControlsPage->ResetAll();
		SetKeyboardFocus();
	}
	else if (Asked == EConfirm::Quit)
	{
		DoQuit();
	}
}

void UPauseMenuWidget::DoQuit()
{
	// At home the house goes into the save first: it is only written when the level changes, and quitting is not a level change.
	if (PauseRules::QuitKindFor(Place) == PauseRules::EQuitKind::SaveHouse)
	{
		if (AHomeDirector* Home = AHomeDirector::Find(this))
		{
			Home->SaveSnapshot();
		}
	}

	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

// ---- keys

bool UPauseMenuWidget::IsCapturingKey() const
{
	return IsSettingsOpen() && ControlsPage->IsCapturing();
}

void UPauseMenuWidget::AnswerEscape()
{
	ControlsRules::FEscapeState State;
	State.bCapturingKey = IsSettingsOpen() && (ControlsPage->IsCapturing() || ControlsPage->IsAnswering());
	State.bConfirmOpen = Confirm != EConfirm::None;
	State.bSettingsOpen = IsSettingsOpen();
	State.bPauseOpen = true;

	switch (ControlsRules::ResolveEscape(State))
	{
	case ControlsRules::EEscapeAction::CancelCapture:
		ControlsPage->CancelOpenState();
		break;

	case ControlsRules::EEscapeAction::CancelConfirm:
		HandleConfirmNo();
		break;

	case ControlsRules::EEscapeAction::BackToPauseMenu:
		ShowMenuPage();
		break;

	case ControlsRules::EEscapeAction::ResumeGame:
		OnCloseRequested.Broadcast();
		break;

	default:
		break;
	}
}

FReply UPauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	// The key that opened the menu may still be held: its auto-repeat must not answer anything.
	if (Key == EKeys::Escape)
	{
		if (!InKeyEvent.IsRepeat())
		{
			AnswerEscape();
		}

		return FReply::Handled();
	}

	if (IsCapturingKey())
	{
		if (!InKeyEvent.IsRepeat())
		{
			if (Key == EKeys::Delete)
			{
				ControlsPage->ClearCaptured();
			}
			else
			{
				ControlsPage->HandleCapturedKey(Key);
			}
		}

		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UPauseMenuWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsCapturingKey())
	{
		ControlsPage->HandleCapturedKey(InMouseEvent.GetEffectingButton());
		return FReply::Handled();
	}

	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UPauseMenuWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsCapturingKey())
	{
		ControlsPage->HandleCapturedKey(InMouseEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown);
		return FReply::Handled();
	}

	return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}
