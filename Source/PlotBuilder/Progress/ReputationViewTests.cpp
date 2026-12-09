#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Progress/ReputationRules.h"
#include "Progress/ReputationView.h"

/**
 *  The reputation line and the chip on numbers worked out by hand, with the starting rules (tiers at 60 and 160). Run them from
 *  the editor: Automation RunTests PlotBuilder.Reputation.View
 */
namespace PBReputationViewTests
{
	UReputationRules* MakeRules()
	{
		return NewObject<UReputationRules>(GetTransientPackage());
	}
}

// 23 is under 60: tier 0, 60 - 23 = 37 to go, the bar is 23 / 60 of the way. 62.4: tier 1, 160 - 62.4 = 97.6 which rounds up to 98, the bar is
// (62.4 - 60) / (160 - 60) = 0.024 of the way through tier 1. 59.6 is 0.4 short: it reads 1 to go, not 0. 160 is the last tier: no next one.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationViewChipTest, "PlotBuilder.Reputation.View.Chip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationViewChipTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationViewTests::MakeRules();

	const FReputationView Low = ReputationView::Build(*Rules, 23.f);
	TestEqual(TEXT("23: tier"), Low.Tier, 0);
	TestTrue(TEXT("23: there is a next tier"), Low.bHasNextTier);
	TestNearlyEqual(TEXT("23: next threshold"), Low.NextThreshold, 60.f, 0.001f);
	TestEqual(TEXT("23: points to go"), Low.PointsToNext, 37);
	TestNearlyEqual(TEXT("23: bar"), Low.TierProgress, 23.f / 60.f, 0.001f);
	TestEqual(TEXT("23: chip"), Low.ChipText, FString(TEXT("Tier 0 · 37 to tier 1")));

	const FReputationView Mid = ReputationView::Build(*Rules, 62.4f);
	TestEqual(TEXT("62.4: tier"), Mid.Tier, 1);
	TestEqual(TEXT("62.4: points to go, rounded up"), Mid.PointsToNext, 98);
	TestNearlyEqual(TEXT("62.4: bar"), Mid.TierProgress, 0.024f, 0.001f);
	TestEqual(TEXT("62.4: chip"), Mid.ChipText, FString(TEXT("Tier 1 · 98 to tier 2")));

	const FReputationView Almost = ReputationView::Build(*Rules, 59.6f);
	TestEqual(TEXT("59.6: still tier 0"), Almost.Tier, 0);
	TestEqual(TEXT("59.6: reads 1 to go, never 0"), Almost.PointsToNext, 1);

	const FReputationView Top = ReputationView::Build(*Rules, 160.f);
	TestEqual(TEXT("160: tier"), Top.Tier, 2);
	TestFalse(TEXT("160: no next tier"), Top.bHasNextTier);
	TestNearlyEqual(TEXT("160: the bar is full"), Top.TierProgress, 1.f, 0.001f);
	TestEqual(TEXT("160: chip"), Top.ChipText, FString(TEXT("Tier 2 · top tier")));

	// No mission to talk about: the chip of the PC has no change and no tier up.
	TestEqual(TEXT("no change text"), Mid.DeltaText, FString(TEXT("0")));
	TestFalse(TEXT("no tier up"), Mid.bTierUp);

	return true;
}

// After a good mission: 73.3 now with +18.3 (a Quality of 0.95) means 55 before, so tier 0 became tier 1. After a loss held by the floor: 60 now with
// -1.0 means 61 before (tier 1 both times, no tier up). A loss of -2.5 from 20 leaves 17.5: before 20. Half a point rounds away from zero: +2.5 is +3.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationViewDeltaTest, "PlotBuilder.Reputation.View.Delta", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationViewDeltaTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationViewTests::MakeRules();

	const FReputationView Up = ReputationView::Build(*Rules, 73.3f, 18.3f);
	TestNearlyEqual(TEXT("up: before"), Up.ReputationBefore, 55.f, 0.001f);
	TestEqual(TEXT("up: tier before"), Up.TierBefore, 0);
	TestEqual(TEXT("up: tier now"), Up.Tier, 1);
	TestTrue(TEXT("up: tier up"), Up.bTierUp);
	TestEqual(TEXT("up: change"), Up.DeltaText, FString(TEXT("+18")));

	const FReputationView Floor = ReputationView::Build(*Rules, 60.f, -1.f);
	TestNearlyEqual(TEXT("floor: before"), Floor.ReputationBefore, 61.f, 0.001f);
	TestEqual(TEXT("floor: tier before"), Floor.TierBefore, 1);
	TestEqual(TEXT("floor: tier now"), Floor.Tier, 1);
	TestFalse(TEXT("floor: no tier up"), Floor.bTierUp);
	TestEqual(TEXT("floor: change"), Floor.DeltaText, FString(TEXT("-1")));

	const FReputationView Loss = ReputationView::Build(*Rules, 17.5f, -2.5f);
	TestNearlyEqual(TEXT("loss: before"), Loss.ReputationBefore, 20.f, 0.001f);
	TestEqual(TEXT("loss: change rounds away from zero"), Loss.DeltaText, FString(TEXT("-3")));

	const FReputationView Gain = ReputationView::Build(*Rules, 12.5f, 2.5f);
	TestEqual(TEXT("gain: change rounds away from zero"), Gain.DeltaText, FString(TEXT("+3")));

	// A change under half a point reads 0, whatever its sign.
	const FReputationView Tiny = ReputationView::Build(*Rules, 30.f, -0.3f);
	TestEqual(TEXT("tiny: change"), Tiny.DeltaText, FString(TEXT("0")));

	// A "before" under 0 cannot be: the save never goes under 0, so a change larger than the number is held at 0.
	const FReputationView Floor0 = ReputationView::Build(*Rules, 2.f, 5.f);
	TestNearlyEqual(TEXT("before is never under 0"), Floor0.ReputationBefore, 0.f, 0.001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
