#include "PauseMenuWidget.h"
#include "SettingsAudioWidget.h"
#include "SettingsControlsWidget.h"
#include "SettingsGameWidget.h"
#include "SettingsVideoWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Components/WidgetSwitcher.h"
#include "Containers/Ticker.h"
#include "Controls/ControlsRules.h"
#include "Controls/SettingsRules.h"
#include "Controls/SettingsSubsystem.h"
#include "Engine/GameInstance.h"
#include "Flow/GameFlowSubsystem.h"
#include "GameHUDWidget.h"
#include "GameFramework/PlayerController.h"
#include "Home/HomeDirector.h"
#include "Input/Events.h"
#include "Kismet/KismetSystemLibrary.h"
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

	// The sections beyond Controls are there when the layout has them.
	if (VideoPage)
	{
		VideoPage->OnListChanged.AddUObject(this, &UPauseMenuWidget::HandleListChanged);
	}

	if (AudioPage)
	{
		AudioPage->OnListChanged.AddUObject(this, &UPauseMenuWidget::HandleListChanged);
	}

	if (GamePage)
	{
		GamePage->OnListChanged.AddUObject(this, &UPauseMenuWidget::HandleListChanged);
		GamePage->OnNewGameRequested.AddUObject(this, &UPauseMenuWidget::HandleNewGameRequested);
	}

	if (GameRailButton)
	{
		GameRailButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleGameRail);
	}

	if (NotebookButton)
	{
		NotebookButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleNotebook);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleMainMenu);
	}

	if (CreditsBackButton)
	{
		CreditsBackButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleCreditsBack);
	}

	if (ControlsRailButton)
	{
		ControlsRailButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleControlsRail);
	}

	if (VideoRailButton)
	{
		VideoRailButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleVideoRail);
	}

	if (AudioRailButton)
	{
		AudioRailButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleAudioRail);
	}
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

	ListenToDisplayCard();
	ApplyPlace();
	HideConfirm();
	ShowMenuPage();
}

void UPauseMenuWidget::OpenFromTitle(ETitlePage Page)
{
	bFromTitle = true;
	ListenToDisplayCard();

	if (GamePage)
	{
		GamePage->SetNewGameOffered(false);
	}

	HideConfirm();

	// The new game questions stand alone over the title, with no page behind them.
	PageSwitcher->SetVisibility(Page == ETitlePage::NewGame ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);

	switch (Page)
	{
	case ETitlePage::Settings:
		ShowSettingsPage();
		break;

	case ETitlePage::Credits:
		ShowCreditsPage();
		break;

	case ETitlePage::NewGame:
		HandleNewGameRequested();
		break;
	}
}

void UPauseMenuWidget::ListenToDisplayCard()
{
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		if (!KeepHandle.IsValid())
		{
			KeepHandle = Settings->OnKeepChanged.AddUObject(this, &UPauseMenuWidget::HandleKeepChanged);
		}
	}
}

void UPauseMenuWidget::OnScreenClosed()
{
	HideSectionPages();
	NewGame.Cancel();

	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		Settings->OnKeepChanged.Remove(KeepHandle);

		// The menu closes with the card open (the HUD closed it): nobody kept the new display settings, so the old ones come back.
		Settings->RevertDisplay();
	}

	KeepHandle.Reset();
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

	if (NotebookButton)
	{
		NotebookButton->SetIsEnabled(Plan.Notebook == PauseRules::EEntryState::Enabled);
	}

	if (MainMenuTile)
	{
		MainMenuTile->SetVisibility(Plan.MainMenu == PauseRules::EEntryState::Hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}

	if (MainMenuButton)
	{
		MainMenuButton->SetIsEnabled(Plan.MainMenu == PauseRules::EEntryState::Enabled);
	}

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

void UPauseMenuWidget::HideSectionPages()
{
	ControlsPage->OnPageHidden();

	if (VideoPage)
	{
		VideoPage->OnPageHidden();
	}

	if (AudioPage)
	{
		AudioPage->OnPageHidden();
	}

	if (GamePage)
	{
		GamePage->OnPageHidden();
	}
}

void UPauseMenuWidget::ShowMenuPage()
{
	HideSectionPages();

	// Over the title there is no pause column to go back to: leaving a page gives the title back.
	if (bFromTitle)
	{
		OnCloseRequested.Broadcast();
		return;
	}

	PageSwitcher->SetActiveWidgetIndex(MenuPageIndex);
	FocusSoon();
}

void UPauseMenuWidget::ShowSettingsPage()
{
	PageSwitcher->SetActiveWidgetIndex(SettingsPageIndex);

	// Settings always opens on Controls.
	ShowSection(ESection::Controls);

	// The button that was clicked is gone from the screen: the keyboard focus goes to the screen itself, which reads Escape.
	SetKeyboardFocus();
}

void UPauseMenuWidget::ShowSection(ESection NewSection)
{
	// A section the layout does not have is not offered: the page stays on Controls.
	if ((NewSection == ESection::Video && !VideoPage) || (NewSection == ESection::Audio && !AudioPage) || (NewSection == ESection::Game && !GamePage))
	{
		NewSection = ESection::Controls;
	}

	HideSectionPages();

	Section = NewSection;

	if (SectionSwitcher)
	{
		SectionSwitcher->SetActiveWidgetIndex(static_cast<int32>(Section));
	}

	switch (Section)
	{
	case ESection::Video:
		VideoPage->OnPageShown();
		break;

	case ESection::Audio:
		AudioPage->OnPageShown();
		break;

	case ESection::Game:
		GamePage->OnPageShown();
		break;

	default:
		ControlsPage->OnPageShown();
		break;
	}

	ShowRail();
	SetKeyboardFocus();
}

void UPauseMenuWidget::ShowRail()
{
	const auto Look = [this](UBorder* Border, bool bShown)
	{
		if (Border && Style)
		{
			Border->SetBrush(UUIStyle::MakeRounded(bShown ? Style->RowActive : FLinearColor::Transparent, 10.f, bShown ? Style->Accent : FLinearColor::Transparent, bShown ? 1.f : 0.f));
		}
	};

	Look(ControlsRailLook, Section == ESection::Controls);
	Look(VideoRailLook, Section == ESection::Video);
	Look(AudioRailLook, Section == ESection::Audio);
	Look(GameRailLook, Section == ESection::Game);

	HandleListChanged();
}

void UPauseMenuWidget::HandleControlsRail()
{
	ShowSection(ESection::Controls);
}

void UPauseMenuWidget::HandleVideoRail()
{
	ShowSection(ESection::Video);
}

void UPauseMenuWidget::HandleAudioRail()
{
	ShowSection(ESection::Audio);
}

void UPauseMenuWidget::HandleGameRail()
{
	ShowSection(ESection::Game);
}

void UPauseMenuWidget::HandleNotebook()
{
	// The HUD closes the pause menu (and gives the game its clock back) before it opens the notebook.
	if (UGameHUDWidget* Hud = UGameHUDWidget::Find(this))
	{
		Hud->OpenMenu(UGameHUDWidget::NotebookMenuName);
	}
}

bool UPauseMenuWidget::IsCreditsOpen() const
{
	return PageSwitcher->GetChildrenCount() > CreditsPageIndex && PageSwitcher->GetActiveWidgetIndex() == CreditsPageIndex;
}

void UPauseMenuWidget::ShowCreditsPage()
{
	if (PageSwitcher->GetChildrenCount() > CreditsPageIndex)
	{
		PageSwitcher->SetActiveWidgetIndex(CreditsPageIndex);

		// The button that was clicked is gone from the screen: the keyboard focus goes to the screen itself, which reads Escape.
		SetKeyboardFocus();
	}
}

void UPauseMenuWidget::HandleCreditsBack()
{
	ShowMenuPage();
}

void UPauseMenuWidget::HandleNewGameRequested()
{
	NewGame.Open();
	ShowConfirm(EConfirm::NewGameFirst);
}

void UPauseMenuWidget::HandleListChanged()
{
	const auto Badge = [](UTextBlock* Text, int32 Changed)
	{
		if (Text)
		{
			Text->SetText(Changed > 0 ? FText::AsNumber(Changed) : FText::GetEmpty());
		}
	};

	Badge(ControlsBadgeText, ControlsPage->CountChanged());
	Badge(VideoBadgeText, VideoPage ? VideoPage->CountChanged() : 0);
	Badge(AudioBadgeText, AudioPage ? AudioPage->CountChanged() : 0);
	Badge(GameBadgeText, GamePage ? GamePage->CountChanged() : 0);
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
	// The pause column has an entry to start on. A page or a card, and the pages the title borrows, leave the focus on the screen, which reads Escape.
	if (!bFromTitle && !IsSettingsOpen() && Confirm == EConfirm::None)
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
	// Only at home reaches here (the button is disabled elsewhere).
	PrepareToLeaveLevel();

	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->OpenWarehouse();
	}
}

void UPauseMenuWidget::HandleMainMenu()
{
	PrepareToLeaveLevel();

	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->OpenTitle();
	}
}

void UPauseMenuWidget::PrepareToLeaveLevel()
{
	// The HUD gives the game its input and its clock back first, then the trip goes on.
	OnCloseRequested.Broadcast();

	// The home keeps itself in the save when the level is about to change: the same notice every door sends.
	if (UProgressSubsystem* Progress = UProgressSubsystem::Get(this))
	{
		Progress->OnBeforeLevelChange.Broadcast();
	}
}

void UPauseMenuWidget::HandleQuit()
{
	ShowConfirm(EConfirm::Quit);
}

void UPauseMenuWidget::HandleResetSection()
{
	ShowConfirm(Section == ESection::Video ? EConfirm::ResetVideo : Section == ESection::Audio ? EConfirm::ResetAudio : Section == ESection::Game ? EConfirm::ResetGame : EConfirm::ResetControls);
}

// ---- the confirmation card

void UPauseMenuWidget::ShowConfirm(EConfirm Kind)
{
	// The display card is asked again every second to write the new time: only its first showing takes the focus.
	const bool bFirstShowing = Confirm != Kind;
	Confirm = Kind;

	FText Title;
	FText Warning;
	FText Body;
	FText Yes;
	FText No = NSLOCTEXT("Pause", "ConfirmNo", "Cancel");
	bool bDanger = false;

	if (Kind == EConfirm::ResetControls)
	{
		Title = NSLOCTEXT("Pause", "ResetTitle", "Reset controls?");
		Body = NSLOCTEXT("Pause", "ResetBody", "Every key goes back to its default. The mouse settings stay.");
		Yes = NSLOCTEXT("Pause", "ResetYes", "Reset");
	}
	else if (Kind == EConfirm::ResetVideo)
	{
		Title = NSLOCTEXT("Pause", "ResetVideoTitle", "Reset video?");
		Body = NSLOCTEXT("Pause", "ResetVideoBody", "Every video setting goes back to its default. Press Apply to use them.");
		Yes = NSLOCTEXT("Pause", "ResetVideoYes", "Reset");
	}
	else if (Kind == EConfirm::ResetAudio)
	{
		Title = NSLOCTEXT("Pause", "ResetAudioTitle", "Reset audio?");
		Body = NSLOCTEXT("Pause", "ResetAudioBody", "Every volume goes back to its default, and the sound in the background too.");
		Yes = NSLOCTEXT("Pause", "ResetAudioYes", "Reset");
	}
	else if (Kind == EConfirm::ResetGame)
	{
		Title = NSLOCTEXT("Pause", "ResetGameTitle", "Reset game settings?");
		Body = NSLOCTEXT("Pause", "ResetGameBody", "The controls card at start goes back to on. Your progress is not touched.");
		Yes = NSLOCTEXT("Pause", "ResetGameYes", "Reset");
	}
	else if (Kind == EConfirm::NewGameFirst)
	{
		Title = NSLOCTEXT("Pause", "NewGameTitle", "Start a new game?");
		Body = FText::Format(NSLOCTEXT("Pause", "NewGameBody", "This erases your {0}. Your settings and keys stay."), FText::FromString(SettingsRules::NewGameErases()));
		Yes = NSLOCTEXT("Pause", "NewGameYes", "Continue");
	}
	else if (Kind == EConfirm::NewGameSecond)
	{
		Title = NSLOCTEXT("Pause", "NewGameSureTitle", "Are you sure?");
		Warning = NSLOCTEXT("Pause", "NewGameSureWarning", "Everything is erased and cannot be recovered.");
		Yes = NSLOCTEXT("Pause", "NewGameSureYes", "Erase and start over");
		bDanger = true;
	}
	else if (Kind == EConfirm::KeepDisplay)
	{
		Title = NSLOCTEXT("Pause", "KeepTitle", "Keep these display settings?");
		Yes = NSLOCTEXT("Pause", "KeepYes", "Keep");
		No = NSLOCTEXT("Pause", "KeepNo", "Revert");

		// What it goes back to: the resolution if that is what changed, the window mode otherwise.
		if (const USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
		{
			const SettingsRules::FVideoValues& Before = Settings->GetPreviousVideo();
			const bool bResolution = Before.Resolution != Settings->GetEditedVideo().Resolution;

			const FText Name = bResolution ? FText::FromString(SettingsRules::ResolutionLabel(Before.Resolution))
				: Before.Window == SettingsRules::EWindowChoice::Fullscreen ? NSLOCTEXT("Pause", "KeepFullscreen", "fullscreen")
				: Before.Window == SettingsRules::EWindowChoice::Windowed ? NSLOCTEXT("Pause", "KeepWindowed", "windowed")
				: NSLOCTEXT("Pause", "KeepBorderless", "borderless");

			Body = FText::Format(NSLOCTEXT("Pause", "KeepBody", "Going back to {0} in {1} s"), Name, Settings->GetKeepCountdown().SecondsShown());
		}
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

	if (ConfirmNoLabel)
	{
		ConfirmNoLabel->SetText(No);
	}

	// A quit that loses work is outlined in the danger colour and the focus starts on Cancel; the others are the accent button and take the focus.
	if (Style)
	{
		ConfirmYesLook->SetBrush(bDanger ? UUIStyle::MakeRounded(FLinearColor::Transparent, 10.f, Style->Danger, 2.f) : UUIStyle::MakeRounded(Style->Accent, 10.f));
		ConfirmYesLabel->SetColorAndOpacity(FSlateColor(bDanger ? Style->Danger : Style->AccentText));
	}

	ConfirmLayer->SetVisibility(ESlateVisibility::Visible);

	if (!bFirstShowing)
	{
		return;
	}

	if (bDanger)
	{
		ConfirmNoButton->SetKeyboardFocus();
	}
	else
	{
		ConfirmYesButton->SetKeyboardFocus();
	}
}

void UPauseMenuWidget::HandleKeepChanged()
{
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);

	if (Settings && Settings->GetKeepCountdown().IsPending())
	{
		ShowConfirm(EConfirm::KeepDisplay);
	}
	else if (Confirm == EConfirm::KeepDisplay)
	{
		// Kept, reverted or timed out: the card goes, the page behind it is already drawn again.
		HideConfirm();
		SetKeyboardFocus();
	}
}

void UPauseMenuWidget::HideConfirm()
{
	Confirm = EConfirm::None;
	ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed);
}

void UPauseMenuWidget::HandleConfirmNo()
{
	// Cancel or Escape on a card of "Start a new game" ends the flow: nothing is erased.
	const bool bNewGameCard = Confirm == EConfirm::NewGameFirst || Confirm == EConfirm::NewGameSecond;

	if (bNewGameCard)
	{
		NewGame.Cancel();
	}

	// Revert (and Escape) on the display card: the old settings come back.
	if (Confirm == EConfirm::KeepDisplay)
	{
		if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
		{
			Settings->RevertDisplay();
		}
	}

	HideConfirm();

	// Over the title these cards have no page behind them: closing one gives the title back.
	if (bFromTitle && bNewGameCard)
	{
		OnCloseRequested.Broadcast();
		return;
	}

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
	else if (Asked == EConfirm::ResetVideo)
	{
		VideoPage->ResetSection();
		SetKeyboardFocus();
	}
	else if (Asked == EConfirm::ResetAudio)
	{
		AudioPage->ResetSection();
		SetKeyboardFocus();
	}
	else if (Asked == EConfirm::ResetGame)
	{
		GamePage->ResetSection();
		SetKeyboardFocus();
	}
	else if (Asked == EConfirm::NewGameFirst)
	{
		NewGame.Advance();
		ShowConfirm(EConfirm::NewGameSecond);
	}
	else if (Asked == EConfirm::NewGameSecond)
	{
		if (NewGame.Advance())
		{
			DoNewGame();
		}
	}
	else if (Asked == EConfirm::KeepDisplay)
	{
		if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
		{
			Settings->KeepDisplay();
		}

		SetKeyboardFocus();
	}
	else if (Asked == EConfirm::Quit)
	{
		DoQuit();
	}
}

void UPauseMenuWidget::DoNewGame()
{
	// The HUD gives the game its input and its clock back first, then the progress is erased and the warehouse opens.
	OnCloseRequested.Broadcast();

	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->StartNewGame();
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
	return IsSettingsOpen() && Section == ESection::Controls && ControlsPage->IsCapturing();
}

void UPauseMenuWidget::AnswerEscape()
{
	ControlsRules::FEscapeState State;
	State.bCapturingKey = IsSettingsOpen() && Section == ESection::Controls && (ControlsPage->IsCapturing() || ControlsPage->IsAnswering());
	State.bConfirmOpen = Confirm != EConfirm::None;
	State.bSettingsOpen = IsSettingsOpen() || IsCreditsOpen();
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
