#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Interaction/HotbarCycleRules.h"

/**
 *  What the wheel does in build mode, on plain counts. Run from the editor: Automation RunTests PlotBuilder.Hotbar.CycleAnswer
 */

// No slot to place: nothing to place, whether or not the selection is on one (it cannot be). One placeable slot that is the selected one: only one.
// One placeable slot that is not selected: the wheel goes to it. Two or more: it moves.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBHotbarCycleAnswerTest, "PlotBuilder.Hotbar.CycleAnswer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBHotbarCycleAnswerTest::RunTest(const FString& Parameters)
{
	using namespace HotbarCycleRules;

	TestTrue(TEXT("none, selection not on one"), AnswerFor(0, false) == EAnswer::NothingToPlace);
	TestTrue(TEXT("none, whatever the selection says"), AnswerFor(0, true) == EAnswer::NothingToPlace);
	TestTrue(TEXT("a negative count counts as none"), AnswerFor(-1, false) == EAnswer::NothingToPlace);
	TestTrue(TEXT("one, and it is the selected one"), AnswerFor(1, true) == EAnswer::OnlyOne);
	TestTrue(TEXT("one, and the selection is elsewhere: the wheel goes to it"), AnswerFor(1, false) == EAnswer::Moves);
	TestTrue(TEXT("two, selection on one"), AnswerFor(2, true) == EAnswer::Moves);
	TestTrue(TEXT("two, selection elsewhere"), AnswerFor(2, false) == EAnswer::Moves);
	TestTrue(TEXT("a full hotbar of nine"), AnswerFor(9, true) == EAnswer::Moves);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
