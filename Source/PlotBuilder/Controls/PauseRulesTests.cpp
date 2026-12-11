#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Controls/PauseRules.h"

/**
 *  What the pause menu offers at each place. Run from the editor: Automation RunTests PlotBuilder.Controls.Pause
 */

// A mission level is a mission whatever else is true, the home is the home, and every other state is the hub.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBPausePlaceTest, "PlotBuilder.Controls.Pause.Place", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBPausePlaceTest::RunTest(const FString& Parameters)
{
	using namespace PauseRules;

	TestTrue(TEXT("on site is a mission"), PlaceFor(EGameFlowState::OnSite) == EPlace::Mission);
	TestTrue(TEXT("in the home is the home"), PlaceFor(EGameFlowState::InHome) == EPlace::Home);
	TestTrue(TEXT("in the hub is the hub"), PlaceFor(EGameFlowState::InHub) == EPlace::Hub);
	TestTrue(TEXT("a taken contract is still the hub"), PlaceFor(EGameFlowState::ContractSelected) == EPlace::Hub);
	TestTrue(TEXT("the debrief is the hub"), PlaceFor(EGameFlowState::Debrief) == EPlace::Hub);

	return true;
}

// The notebook is only in a mission, the way back to the warehouse works in the home, is greyed in a mission, and is not offered at the hub. Main menu is offered everywhere but in a mission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBPausePlanTest, "PlotBuilder.Controls.Pause.Plan", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBPausePlanTest::RunTest(const FString& Parameters)
{
	using namespace PauseRules;

	const FEntryPlan Hub = PlanFor(EPlace::Hub);
	TestTrue(TEXT("hub: no notebook"), Hub.Notebook == EEntryState::Hidden);
	TestTrue(TEXT("hub: no way back to the warehouse, the player is there"), Hub.Warehouse == EEntryState::Hidden);

	const FEntryPlan Home = PlanFor(EPlace::Home);
	TestTrue(TEXT("home: no notebook"), Home.Notebook == EEntryState::Hidden);
	TestTrue(TEXT("home: back to the warehouse works"), Home.Warehouse == EEntryState::Enabled);

	const FEntryPlan Mission = PlanFor(EPlace::Mission);
	TestTrue(TEXT("mission: the notebook entry works"), Mission.Notebook == EEntryState::Enabled);
	TestTrue(TEXT("mission: the warehouse is shown, greyed (the way out is the truck)"), Mission.Warehouse == EEntryState::Disabled);

	TestTrue(TEXT("hub: the main menu can be reached"), Hub.MainMenu == EEntryState::Enabled);
	TestTrue(TEXT("home: the main menu can be reached"), Home.MainMenu == EEntryState::Enabled);
	TestTrue(TEXT("mission: no main menu at all"), Mission.MainMenu == EEntryState::Hidden);

	return true;
}

// Quitting costs nothing at the hub, saves the house first in the home, and loses the demolition in a mission.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBPauseQuitTest, "PlotBuilder.Controls.Pause.Quit", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBPauseQuitTest::RunTest(const FString& Parameters)
{
	using namespace PauseRules;

	TestTrue(TEXT("hub: nothing lost"), QuitKindFor(EPlace::Hub) == EQuitKind::Plain);
	TestTrue(TEXT("home: the house is saved first"), QuitKindFor(EPlace::Home) == EQuitKind::SaveHouse);
	TestTrue(TEXT("mission: the demolition is lost"), QuitKindFor(EPlace::Mission) == EQuitKind::LoseMission);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
