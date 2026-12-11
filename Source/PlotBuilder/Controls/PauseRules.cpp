#include "Controls/PauseRules.h"

namespace PauseRules
{
	EPlace PlaceFor(EGameFlowState State)
	{
		switch (State)
		{
		case EGameFlowState::OnSite:
			return EPlace::Mission;

		case EGameFlowState::InHome:
			return EPlace::Home;

		default:
			return EPlace::Hub;
		}
	}

	FEntryPlan PlanFor(EPlace Place)
	{
		FEntryPlan Plan;

		switch (Place)
		{
		case EPlace::Mission:
			Plan.Notebook = EEntryState::Enabled;
			Plan.Warehouse = EEntryState::Disabled;
			break;

		case EPlace::Home:
			Plan.Warehouse = EEntryState::Enabled;
			Plan.MainMenu = EEntryState::Enabled;
			break;

		case EPlace::Hub:
			Plan.MainMenu = EEntryState::Enabled;
			break;
		}

		return Plan;
	}

	EQuitKind QuitKindFor(EPlace Place)
	{
		switch (Place)
		{
		case EPlace::Home:
			return EQuitKind::SaveHouse;

		case EPlace::Mission:
			return EQuitKind::LoseMission;

		default:
			return EQuitKind::Plain;
		}
	}
}
