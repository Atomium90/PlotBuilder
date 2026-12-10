#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Progress/ProgressSave.h"

/**
 *  What a new game and a tool reset do to the initiation flag. Run them from the editor: Automation RunTests PlotBuilder.Progress.Save
 */

// A save object that was never written has the flag false (so does a file written before the flag existed: it has no such field and keeps this
// default). A new game puts it back to false, a tool reset leaves it where it is (the tools are not the career).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBProgressSaveInitiationFlagTest, "PlotBuilder.Progress.Save.InitiationFlag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBProgressSaveInitiationFlagTest::RunTest(const FString& Parameters)
{
	UProgressSave* Save = NewObject<UProgressSave>(GetTransientPackage());

	TestFalse(TEXT("a fresh save has not done the initiation"), Save->bInitiationDone);

	Save->bInitiationDone = true;
	Save->ResetTools();
	TestTrue(TEXT("a tool reset keeps the flag"), Save->bInitiationDone);

	Save->ResetToDefaults();
	TestFalse(TEXT("a new game puts the flag back to false"), Save->bInitiationDone);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
