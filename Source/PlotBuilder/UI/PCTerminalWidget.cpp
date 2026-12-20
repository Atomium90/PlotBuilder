#include "PCTerminalWidget.h"
#include "InfoTooltipWidget.h"
#include "MilestonesTabWidget.h"
#include "MissionBoardWidget.h"
#include "ParcelTabWidget.h"
#include "ToolsTabWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Contracts/ContractSubsystem.h"
#include "GameFramework/Pawn.h"
#include "Interaction/HotbarComponent.h"
#include "Progress/ReputationRules.h"
#include "Progress/ReputationView.h"

void UPCTerminalWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ContractsTab->OnClicked.AddUniqueDynamic(this, &UPCTerminalWidget::HandleContractsTab);
	ToolsTab->OnClicked.AddUniqueDynamic(this, &UPCTerminalWidget::HandleToolsTab);
	ParcelTab->OnClicked.AddUniqueDynamic(this, &UPCTerminalWidget::HandleParcelTab);

	if (MilestonesTab && MilestonesPage)
	{
		MilestonesTab->OnClicked.AddUniqueDynamic(this, &UPCTerminalWidget::HandleMilestonesTab);
	}
	else if (MilestonesTab)
	{
		// A tab with no page behind it does nothing: it is hidden rather than left to be clicked.
		MilestonesTab->SetVisibility(ESlateVisibility::Collapsed);
	}

	// A purchase changes the money: the balance in the tab bar follows.
	if (ToolsPage)
	{
		ToolsPage->OnPurchased.AddUObject(this, &UPCTerminalWidget::RefreshBalance);
	}

	if (ParcelPage)
	{
		ParcelPage->OnPurchased.AddUObject(this, &UPCTerminalWidget::RefreshBalance);
	}
}

void UPCTerminalWidget::OnScreenOpened()
{
	Super::OnScreenOpened();

	// Tools, Parcel and Career are locked until the initiation contract is done (GDD §6.6): greyed out, and hovering says why. Set each
	// time the window opens, which is the only moment it can have changed.
	const UContractSubsystem* Contracts = UContractSubsystem::Get(this);
	const bool bLocked = Contracts && !Contracts->ArePurchasesOpen();
	SetTabLocked(*ToolsTab, bLocked);
	SetTabLocked(*ParcelTab, bLocked);

	// The Career tab is locked the same way: its page is not for the first contract. The milestones themselves are kept by the
	// progress subsystem at their events, whatever the screen shows, so the first contract still counts.
	if (MilestonesTab && MilestonesPage)
	{
		SetTabLocked(*MilestonesTab, bLocked);
	}

	// The same chip as the debrief, with no mission to talk about.
	if (ReputationText && Contracts)
	{
		ReputationText->SetText(FText::FromString(ReputationView::Build(*Contracts->GetReputationRules(), Contracts->GetReputation()).ChipText));
	}

	// Always the Contracts tab, with the board as it is now.
	SelectTab(0);
	MissionBoard->Refresh();
	RefreshBalance();
}

void UPCTerminalWidget::SetTabLocked(UButton& Tab, const bool bLocked)
{
	Tab.SetIsEnabled(!bLocked);
	Tab.SetRenderOpacity(bLocked ? LockedTabOpacity : 1.f);

	UInfoTooltipWidget* Tooltip = bLocked && TooltipClass ? CreateWidget<UInfoTooltipWidget>(this, TooltipClass) : nullptr;

	if (Tooltip)
	{
		Tooltip->SetContent(NSLOCTEXT("PC", "LockedTitle", "Locked"), NSLOCTEXT("PC", "LockedBody", "Finish the initiation contract first."));
	}

	Tab.SetToolTip(Tooltip);
}

void UPCTerminalWidget::SelectTab(const int32 Index)
{
	TabSwitcher->SetActiveWidgetIndex(Index);

	const auto Mark = [Index](UWidget* Widget, const int32 Own)
	{
		if (Widget)
		{
			Widget->SetVisibility(Index == Own ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	};

	Mark(ContractsMark, 0);
	Mark(ToolsMark, 1);
	Mark(ParcelMark, 2);
	Mark(MilestonesMark, 3);

	// A tab shows the state of the game as it is when it is picked.
	if (Index == 1 && ToolsPage)
	{
		ToolsPage->Refresh();
	}
	else if (Index == 2 && ParcelPage)
	{
		ParcelPage->Refresh();
	}
	else if (Index == 3 && MilestonesPage)
	{
		MilestonesPage->Refresh();
	}
}

void UPCTerminalWidget::RefreshBalance()
{
	const APawn* Pawn = GetOwningPlayerPawn();
	const UHotbarComponent* Hotbar = Pawn ? Pawn->FindComponentByClass<UHotbarComponent>() : nullptr;

	if (Hotbar)
	{
		BalanceText->SetText(Hotbar->IsInfiniteMoney() ? FText::FromString(FString(TEXT("∞"))) : FText::AsNumber(Hotbar->GetMoney()));
	}
}

void UPCTerminalWidget::HandleContractsTab()
{
	SelectTab(0);
}

void UPCTerminalWidget::HandleToolsTab()
{
	SelectTab(1);
}

void UPCTerminalWidget::HandleParcelTab()
{
	SelectTab(2);
}

void UPCTerminalWidget::HandleMilestonesTab()
{
	SelectTab(3);
}
