#include "MilestonesTabWidget.h"
#include "Components/TextBlock.h"
#include "Contracts/ContractSubsystem.h"
#include "Progress/MilestoneRules.h"

void UMilestonesTabWidget::Refresh()
{
	const UContractSubsystem* Contracts = UContractSubsystem::Get(this);

	if (!Contracts)
	{
		return;
	}

	const MilestoneRules::FView View = Contracts->GetMilestoneView();

	if (NextText)
	{
		NextText->SetText(FText::FromString(MilestoneRules::NextText(View)));
	}

	if (CountText)
	{
		CountText->SetText(FText::FromString(MilestoneRules::CountText(View)));
	}

	if (ListText)
	{
		ListText->SetText(FText::FromString(MilestoneRules::ListText(View)));
	}
}
