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

// Each visit of the title takes the next house of the list, and starts over after the last one.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBTitleSeedTest, "PlotBuilder.Controls.Title.Seeds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBTitleSeedTest::RunTest(const FString& Parameters)
{
	using namespace TitleRules;

	const TArray<int32> Seeds = { 1, 6, 8 };
	TestEqual(TEXT("first visit: the first house"), SeedForVisit(Seeds, 0), 1);
	TestEqual(TEXT("second visit: the second house"), SeedForVisit(Seeds, 1), 6);
	TestEqual(TEXT("third visit: the third house"), SeedForVisit(Seeds, 2), 8);
	TestEqual(TEXT("fourth visit: back to the first"), SeedForVisit(Seeds, 3), 1);
	TestEqual(TEXT("no list: seed 1"), SeedForVisit(TArray<int32>(), 4), 1);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
