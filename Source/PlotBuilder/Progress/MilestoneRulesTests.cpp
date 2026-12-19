#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Progress/MilestoneRules.h"

/**
 *  The career milestones (GDD §11.5) on cases worked out by hand. Run them from the editor: Automation RunTests PlotBuilder.Milestones
 */
using MilestoneRules::EMilestone;

// Nothing kept and tier 0: eight rows, none reached, the first one is next.
// Two ids kept (FirstContract, FirstTool): the third is next, 2 of 8 reached.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBMilestoneNextTest, "PlotBuilder.Milestones.Next", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBMilestoneNextTest::RunTest(const FString& Parameters)
{
	const MilestoneRules::FView Empty = MilestoneRules::Build(TSet<FName>(), 0);
	TestEqual(TEXT("eight milestones"), Empty.Rows.Num(), 8);
	TestEqual(TEXT("none reached"), Empty.ReachedCount, 0);
	TestEqual(TEXT("the first is next"), Empty.NextIndex, 0);
	TestFalse(TEXT("not complete"), Empty.IsComplete());

	TSet<FName> Kept;
	Kept.Add(MilestoneRules::IdOf(EMilestone::FirstContract));
	Kept.Add(MilestoneRules::IdOf(EMilestone::FirstTool));

	const MilestoneRules::FView Two = MilestoneRules::Build(Kept, 0);
	TestEqual(TEXT("two reached"), Two.ReachedCount, 2);
	TestEqual(TEXT("the perfect mission is next"), Two.NextIndex, static_cast<int32>(EMilestone::PerfectMission));

	return true;
}

// The tier milestones follow the tier whatever the save kept: tier 1 reaches Tier1 only, tier 2 reaches both, and a kept id for a tier milestone does not count on its own.
// Tier 2 with nothing kept: 2 reached. Tier 1 with Tier2 kept by a mistake: 1 reached.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBMilestoneTierTest, "PlotBuilder.Milestones.Tier", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBMilestoneTierTest::RunTest(const FString& Parameters)
{
	const MilestoneRules::FView One = MilestoneRules::Build(TSet<FName>(), 1);
	TestTrue(TEXT("tier 1 reached at tier 1"), One.Rows[static_cast<int32>(EMilestone::Tier1)].bReached);
	TestFalse(TEXT("tier 2 not reached at tier 1"), One.Rows[static_cast<int32>(EMilestone::Tier2)].bReached);
	TestEqual(TEXT("one reached"), One.ReachedCount, 1);
	TestEqual(TEXT("next stays the first, in list order"), One.NextIndex, 0);

	const MilestoneRules::FView Two = MilestoneRules::Build(TSet<FName>(), 2);
	TestEqual(TEXT("both tiers at tier 2"), Two.ReachedCount, 2);

	TSet<FName> Wrong;
	Wrong.Add(MilestoneRules::IdOf(EMilestone::Tier2));

	TestEqual(TEXT("a kept tier id does not count"), MilestoneRules::Build(Wrong, 1).ReachedCount, 1);

	return true;
}

// Every milestone reached: 8 of 8 and no next. The ids written to disk read back to the same milestone, and an unknown id reads as none.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBMilestoneIdsTest, "PlotBuilder.Milestones.Ids", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBMilestoneIdsTest::RunTest(const FString& Parameters)
{
	TSet<FName> All;

	for (uint8 Index = 0; Index < static_cast<uint8>(EMilestone::Count); ++Index)
	{
		const EMilestone Milestone = static_cast<EMilestone>(Index);

		TestEqual(*FString::Printf(TEXT("id %d reads back"), Index), static_cast<int32>(MilestoneRules::FromId(MilestoneRules::IdOf(Milestone))), static_cast<int32>(Milestone));
		TestFalse(*FString::Printf(TEXT("title %d is filled"), Index), MilestoneRules::TitleOf(Milestone).IsEmpty());

		All.Add(MilestoneRules::IdOf(Milestone));
	}

	TestEqual(TEXT("eight different ids"), All.Num(), 8);

	const MilestoneRules::FView Done = MilestoneRules::Build(All, 0);
	TestEqual(TEXT("six kept ids and no tier: 6 reached"), Done.ReachedCount, 6);

	const MilestoneRules::FView Full = MilestoneRules::Build(All, 2);
	TestEqual(TEXT("all reached"), Full.ReachedCount, 8);
	TestTrue(TEXT("complete"), Full.IsComplete());

	TestEqual(TEXT("an unknown id"), static_cast<int32>(MilestoneRules::FromId(FName("FromTheFuture"))), static_cast<int32>(EMilestone::Count));

	return true;
}

// Quality is a product of floats: 1.0 and 0.9995 count as perfect, 0.99 does not (completion at 99% or a 1% penalty is not perfect).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBMilestonePerfectTest, "PlotBuilder.Milestones.Perfect", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBMilestonePerfectTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("1.0"), MilestoneRules::IsPerfect(1.f));
	TestTrue(TEXT("0.9995"), MilestoneRules::IsPerfect(0.9995f));
	TestFalse(TEXT("0.99"), MilestoneRules::IsPerfect(0.99f));
	TestFalse(TEXT("0.4"), MilestoneRules::IsPerfect(0.4f));

	return true;
}

// With FirstContract and FirstTool kept: 2 / 8, the next is the perfect mission, and the list marks two [x], one [>] and five [ ] on eight lines.
// With all eight reached the text says so and no line is marked [>].
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBMilestoneTextTest, "PlotBuilder.Milestones.Text", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBMilestoneTextTest::RunTest(const FString& Parameters)
{
	TSet<FName> Kept;
	Kept.Add(MilestoneRules::IdOf(EMilestone::FirstContract));
	Kept.Add(MilestoneRules::IdOf(EMilestone::FirstTool));

	const MilestoneRules::FView View = MilestoneRules::Build(Kept, 0);

	TestEqual(TEXT("count"), MilestoneRules::CountText(View), FString(TEXT("2 / 8")));
	TestEqual(TEXT("next"), MilestoneRules::NextText(View), FString(TEXT("Next: Finish a contract with a perfect report")));

	TArray<FString> Lines;
	MilestoneRules::ListText(View).ParseIntoArray(Lines, TEXT("\n"), false);

	TestEqual(TEXT("eight lines"), Lines.Num(), 8);

	int32 Done = 0, Next = 0, Later = 0;

	for (const FString& Line : Lines)
	{
		Done += Line.StartsWith(TEXT("[x] ")) ? 1 : 0;
		Next += Line.StartsWith(TEXT("[>] ")) ? 1 : 0;
		Later += Line.StartsWith(TEXT("[ ] ")) ? 1 : 0;
	}

	TestEqual(TEXT("two reached"), Done, 2);
	TestEqual(TEXT("one next"), Next, 1);
	TestEqual(TEXT("five later"), Later, 5);

	TSet<FName> All;

	for (uint8 Index = 0; Index < static_cast<uint8>(EMilestone::Count); ++Index)
	{
		All.Add(MilestoneRules::IdOf(static_cast<EMilestone>(Index)));
	}

	const MilestoneRules::FView Full = MilestoneRules::Build(All, 2);

	TestEqual(TEXT("complete: the text says so"), MilestoneRules::NextText(Full), FString(TEXT("Every milestone is reached")));
	TestFalse(TEXT("complete: no line is marked next"), MilestoneRules::ListText(Full).Contains(TEXT("[>]")));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
