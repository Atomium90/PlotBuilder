#include "TitleScreenWidget.h"
#include "PauseMenuWidget.h"
#include "Components/Button.h"
#include "Components/Widget.h"
#include "Flow/GameFlowSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Progress/ProgressSubsystem.h"

void UTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SetIsFocusable(true);

	ContinueButton->OnClicked.AddUniqueDynamic(this, &UTitleScreenWidget::HandleContinue);
	NewGameButton->OnClicked.AddUniqueDynamic(this, &UTitleScreenWidget::HandleNewGame);
	SettingsButton->OnClicked.AddUniqueDynamic(this, &UTitleScreenWidget::HandleSettings);
	CreditsButton->OnClicked.AddUniqueDynamic(this, &UTitleScreenWidget::HandleCredits);
	QuitButton->OnClicked.AddUniqueDynamic(this, &UTitleScreenWidget::HandleQuit);

	MenuPages->OnCloseRequested.AddUniqueDynamic(this, &UTitleScreenWidget::HandlePagesClosed);
	MenuPages->SetVisibility(ESlateVisibility::Collapsed);
}

void UTitleScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const UProgressSubsystem* Progress = UProgressSubsystem::Get(this);
	Plan = TitleRules::PlanFor(Progress && Progress->HasSave());

	ContinueButton->SetVisibility(Plan.bContinue ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UTitleScreenWidget::FocusFirstEntry()
{
	UButton* First = Plan.bContinue ? ContinueButton.Get() : NewGameButton.Get();
	First->SetKeyboardFocus();
}

void UTitleScreenWidget::HandleContinue()
{
	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->OpenWarehouse();
	}
}

void UTitleScreenWidget::HandleNewGame()
{
	if (Plan.bNewGameAsks)
	{
		ShowPages();
		MenuPages->OpenFromTitle(UPauseMenuWidget::ETitlePage::NewGame);
		return;
	}

	// Nothing saved, nothing to ask about.
	if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this))
	{
		Flow->StartNewGame();
	}
}

void UTitleScreenWidget::HandleSettings()
{
	ShowPages();
	MenuPages->OpenFromTitle(UPauseMenuWidget::ETitlePage::Settings);
}

void UTitleScreenWidget::HandleCredits()
{
	ShowPages();
	MenuPages->OpenFromTitle(UPauseMenuWidget::ETitlePage::Credits);
}

void UTitleScreenWidget::HandleQuit()
{
	// No card: nothing is in progress on the title, there is nothing to lose.
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UTitleScreenWidget::ShowPages()
{
	MenuColumn->SetVisibility(ESlateVisibility::Hidden);
	MenuPages->SetVisibility(ESlateVisibility::Visible);
}

void UTitleScreenWidget::HandlePagesClosed()
{
	MenuPages->OnScreenClosed();
	MenuPages->SetVisibility(ESlateVisibility::Collapsed);
	MenuColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	FocusFirstEntry();
}
