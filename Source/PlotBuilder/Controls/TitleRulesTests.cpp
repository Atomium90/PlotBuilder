#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Controls/TitleRules.h"

/**
 *  What the title screen offers. Run from the editor: Automation RunTests PlotBuilder.Controls.Title
 */

// Without a saved game there is nothing to continue and nothing to erase; with one, Continue is there and New game asks first.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBTitlePlanTest, "PlotBuilder.Controls.Title.Plan", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBTitlePlanTest::RunTest(const FString& Parameters)
{
	using namespace TitleRules;

	const FEntryPlan Fresh = PlanFor(false);
	TestFalse(TEXT("no save: no Continue"), Fresh.bContinue);
	TestFalse(TEXT("no save: New game starts at once"), Fresh.bNewGameAsks);

	const FEntryPlan Saved = PlanFor(true);
	TestTrue(TEXT("a save: Continue is there"), Saved.bContinue);
	TestTrue(TEXT("a save: New game asks before erasing it"), Saved.bNewGameAsks);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
