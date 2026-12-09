#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Progress/ReputationRules.h"

/**
 *  The reputation rule on numbers worked out by hand (GDD §11.3): each case states its arithmetic. The rules are the
 *  starting values: tiers at 60 and 160, neutral Quality 0.4, +20 at Quality 1, -10 at Quality 0 held at -5 per mission.
 *  Run them from the editor: Automation RunTests PlotBuilder.Reputation
 */
namespace PBReputationTests
{
	/** A rules object with the starting values (the in-class defaults), nothing read from an asset. */
	UReputationRules* MakeRules()
	{
		return NewObject<UReputationRules>(GetTransientPackage());
	}
}

// Above 0.4 the gain is 20 x (Q - 0.4) / 0.6: Q 1.0 gives 20, Q 0.7 gives 20 x 0.3 / 0.6 = 10, Q 0.95 gives 20 x 0.55 / 0.6 = 18.33, Q 0.4 gives 0.
// Below 0.4 the loss is 10 x (0.4 - Q) / 0.4: Q 0.3 gives -10 x 0.1 / 0.4 = -2.5, Q 0.2 gives -5, Q 0 would give -10 and is held at -5.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationDeltaTest, "PlotBuilder.Reputation.Delta", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationDeltaTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationTests::MakeRules();

	TestNearlyEqual(TEXT("a perfect mission"), Rules->QualityToDelta(1.f), 20.f, 0.001f);
	TestNearlyEqual(TEXT("0.95"), Rules->QualityToDelta(0.95f), 18.333f, 0.001f);
	TestNearlyEqual(TEXT("0.7"), Rules->QualityToDelta(0.7f), 10.f, 0.001f);
	TestNearlyEqual(TEXT("the neutral point"), Rules->QualityToDelta(0.4f), 0.f, 0.001f);
	TestNearlyEqual(TEXT("0.3"), Rules->QualityToDelta(0.3f), -2.5f, 0.001f);
	TestNearlyEqual(TEXT("0.2"), Rules->QualityToDelta(0.2f), -5.f, 0.001f);
	TestNearlyEqual(TEXT("0 is held at the cap"), Rules->QualityToDelta(0.f), -5.f, 0.001f);

	// A Quality outside 0 to 1 is read as the nearest end, not extrapolated.
	TestNearlyEqual(TEXT("above 1"), Rules->QualityToDelta(1.5f), 20.f, 0.001f);
	TestNearlyEqual(TEXT("below 0"), Rules->QualityToDelta(-1.f), -5.f, 0.001f);

	return true;
}

// 59.9 is still tier 0, 60 is tier 1 (a threshold is reached at exactly its value), 159.9 is tier 1, 160 is tier 2, and there is no tier 3.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationTierTest, "PlotBuilder.Reputation.Tier", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationTierTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationTests::MakeRules();

	TestEqual(TEXT("0"), Rules->TierOf(0.f), 0);
	TestEqual(TEXT("59.9"), Rules->TierOf(59.9f), 0);
	TestEqual(TEXT("60"), Rules->TierOf(60.f), 1);
	TestEqual(TEXT("159.9"), Rules->TierOf(159.9f), 1);
	TestEqual(TEXT("160"), Rules->TierOf(160.f), 2);
	TestEqual(TEXT("1000"), Rules->TierOf(1000.f), 2);

	float Next = 0.f;

	TestTrue(TEXT("tier 0 has a next threshold"), Rules->GetNextThreshold(10.f, Next));
	TestNearlyEqual(TEXT("which is 60"), Next, 60.f, 0.001f);
	TestTrue(TEXT("tier 1 has a next threshold"), Rules->GetNextThreshold(60.f, Next));
	TestNearlyEqual(TEXT("which is 160, because 60 is reached"), Next, 160.f, 0.001f);
	TestFalse(TEXT("the last tier has none"), Rules->GetNextThreshold(160.f, Next));

	return true;
}

// The floor is the threshold of the tier already reached. At 62 (tier 1) a loss of 5 would give 57, held at 60. At exactly 60 it stays 60.
// At 61 a loss of 2.5 (Q 0.3) would give 58.5, held at 60. At 20 (tier 0) the same loss gives 17.5: below the first threshold there is no floor but 0.
// At 3 a loss of 5 would give -2, held at 0 (the change that really happened is -3). At 165 (tier 2) a loss of 5 would give 160 and stays there.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationFloorTest, "PlotBuilder.Reputation.Floor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationFloorTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationTests::MakeRules();

	TestNearlyEqual(TEXT("62 loses 5, held at 60"), Rules->Apply(62.f, 0.f), 60.f, 0.001f);
	TestNearlyEqual(TEXT("60 loses 5, stays 60"), Rules->Apply(60.f, 0.f), 60.f, 0.001f);
	TestNearlyEqual(TEXT("61 loses 2.5, held at 60"), Rules->Apply(61.f, 0.3f), 60.f, 0.001f);
	TestNearlyEqual(TEXT("20 loses 2.5, no floor"), Rules->Apply(20.f, 0.3f), 17.5f, 0.001f);
	TestNearlyEqual(TEXT("3 loses 5, held at 0"), Rules->Apply(3.f, 0.f), 0.f, 0.001f);
	TestNearlyEqual(TEXT("165 loses 5, held at 160"), Rules->Apply(165.f, 0.f), 160.f, 0.001f);
	TestNearlyEqual(TEXT("a negative start is read as 0"), Rules->Apply(-4.f, 0.f), 0.f, 0.001f);

	TestNearlyEqual(TEXT("floor below the first threshold"), Rules->FloorOf(59.f), 0.f, 0.001f);
	TestNearlyEqual(TEXT("floor of tier 1"), Rules->FloorOf(100.f), 60.f, 0.001f);
	TestNearlyEqual(TEXT("floor of tier 2"), Rules->FloorOf(160.f), 160.f, 0.001f);

	return true;
}

// A gain is never held: 55 plus the 18.33 of a Q 0.95 mission is 73.33, which crosses 60 and lands in tier 1.
// The player that does 0.8 every time (+13.33 a mission): 4 missions make 53.3 (tier 0), 5 make 66.7 (tier 1), 11 make 146.7 (tier 1),
// 12 make 160, which the GDD calls tier 2 (checked with a tolerance: it is the exact threshold, and floats add up with a rounding error), 13 make 173.3 (tier 2).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationGainTest, "PlotBuilder.Reputation.Gain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationGainTest::RunTest(const FString& Parameters)
{
	const UReputationRules* Rules = PBReputationTests::MakeRules();

	const float Crossed = Rules->Apply(55.f, 0.95f);
	TestNearlyEqual(TEXT("55 + 18.33"), Crossed, 73.333f, 0.001f);
	TestEqual(TEXT("which is tier 1"), Rules->TierOf(Crossed), 1);

	float Reputation = 0.f;

	for (int32 Mission = 1; Mission <= 13; ++Mission)
	{
		Reputation = Rules->Apply(Reputation, 0.8f);

		switch (Mission)
		{
		case 4:
			TestEqual(TEXT("four good missions are still tier 0"), Rules->TierOf(Reputation), 0);
			break;
		case 5:
			TestEqual(TEXT("the fifth reaches tier 1"), Rules->TierOf(Reputation), 1);
			break;
		case 11:
			TestEqual(TEXT("eleven are still tier 1"), Rules->TierOf(Reputation), 1);
			break;
		case 12:
			TestNearlyEqual(TEXT("twelve make 160"), Reputation, 160.f, 0.01f);
			break;
		case 13:
			TestEqual(TEXT("thirteen are tier 2"), Rules->TierOf(Reputation), 2);
			break;
		default:
			break;
		}
	}

	return true;
}

// The rule reads its data: other thresholds and other slopes give other results, with no change to the code.
// Thresholds 10 and 20, neutral 0.5, +30 at Q 1, -8 at Q 0 held at -2: Q 1 gives 30, Q 0.75 gives 15, Q 0.25 gives -8 x 0.25 / 0.5 = -4 held at -2.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBReputationDataTest, "PlotBuilder.Reputation.ReadsItsData", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBReputationDataTest::RunTest(const FString& Parameters)
{
	UReputationRules* Rules = PBReputationTests::MakeRules();
	Rules->TierThresholds = { 20.f, 10.f };
	Rules->NeutralQuality = 0.5f;
	Rules->GainAtPerfect = 30.f;
	Rules->LossAtZero = 8.f;
	Rules->MaxLossPerMission = 2.f;

	TestNearlyEqual(TEXT("Q 1"), Rules->QualityToDelta(1.f), 30.f, 0.001f);
	TestNearlyEqual(TEXT("Q 0.75"), Rules->QualityToDelta(0.75f), 15.f, 0.001f);
	TestNearlyEqual(TEXT("Q 0.25 is held at the cap"), Rules->QualityToDelta(0.25f), -2.f, 0.001f);

	// The order of the list does not matter: 20 then 10 still gives tier 1 at 10 and tier 2 at 20.
	TestEqual(TEXT("9.9"), Rules->TierOf(9.9f), 0);
	TestEqual(TEXT("10"), Rules->TierOf(10.f), 1);
	TestEqual(TEXT("20"), Rules->TierOf(20.f), 2);
	TestNearlyEqual(TEXT("floor at 15"), Rules->FloorOf(15.f), 10.f, 0.001f);

	float Next = 0.f;
	TestTrue(TEXT("next above 5"), Rules->GetNextThreshold(5.f, Next));
	TestNearlyEqual(TEXT("is the lowest of the two"), Next, 10.f, 0.001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
