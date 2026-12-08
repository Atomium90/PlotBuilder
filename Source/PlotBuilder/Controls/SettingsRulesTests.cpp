#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Controls/SettingsRules.h"

/**
 *  The Video and Audio rules on hand-worked values. Run from the editor: Automation RunTests PlotBuilder.Settings.Rules
 */

// The field of view rounds to the degree and stays in 70 to 110. A volume is a whole percent from 0 to 100, and a percent converts back to a factor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesRangesTest, "PlotBuilder.Settings.Rules.Ranges", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesRangesTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;

	TestEqual(TEXT("fov 89.6 rounds to 90"), ClampFieldOfView(89.6f), 90);
	TestEqual(TEXT("fov 90.4 rounds to 90"), ClampFieldOfView(90.4f), 90);
	TestEqual(TEXT("fov below the range is 70"), ClampFieldOfView(69.f), 70);
	TestEqual(TEXT("fov negative is 70"), ClampFieldOfView(-5.f), 70);
	TestEqual(TEXT("fov above the range is 110"), ClampFieldOfView(200.f), 110);
	TestEqual(TEXT("the range ends are kept"), ClampFieldOfView(70.f) + ClampFieldOfView(110.f), 180);

	TestEqual(TEXT("0.5 is 50 percent"), VolumeToPercent(0.5f), 50);
	TestEqual(TEXT("0.333 is 33 percent"), VolumeToPercent(0.333f), 33);
	TestEqual(TEXT("0.004 is 0 percent"), VolumeToPercent(0.004f), 0);
	TestEqual(TEXT("0.996 is 100 percent"), VolumeToPercent(0.996f), 100);
	TestEqual(TEXT("1.5 is clamped to 100"), VolumeToPercent(1.5f), 100);
	TestEqual(TEXT("-1 is clamped to 0"), VolumeToPercent(-1.f), 0);

	TestEqual(TEXT("50 percent is 0.5"), PercentToVolume(50), 0.5f, 0.0001f);
	TestEqual(TEXT("150 percent is clamped to 1"), PercentToVolume(150), 1.f, 0.0001f);
	TestEqual(TEXT("-3 percent is clamped to 0"), PercentToVolume(-3), 0.f, 0.0001f);

	return true;
}

// A frame cap is one of 30, 60, 120, 144 or none; anything else shows as the closest capped option, and a tie goes to the lower one.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesFrameCapTest, "PlotBuilder.Settings.Rules.FrameCap", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesFrameCapTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;

	const TArray<int32>& Options = FrameCapOptions();
	TestEqual(TEXT("five options"), Options.Num(), 5);
	TestEqual(TEXT("the last option is no cap"), Options.Last(), 0);

	TestEqual(TEXT("30 stays"), NormalizeFrameCap(30), 30);
	TestEqual(TEXT("144 stays"), NormalizeFrameCap(144), 144);
	TestEqual(TEXT("0 is no cap"), NormalizeFrameCap(0), 0);
	TestEqual(TEXT("negative is no cap"), NormalizeFrameCap(-1), 0);
	TestEqual(TEXT("100 is closer to 120 (20) than to 60 (40)"), NormalizeFrameCap(100), 120);
	TestEqual(TEXT("90 is as far from 60 as from 120: the lower"), NormalizeFrameCap(90), 60);
	TestEqual(TEXT("10 goes up to 30"), NormalizeFrameCap(10), 30);
	TestEqual(TEXT("1000 goes down to 144"), NormalizeFrameCap(1000), 144);

	TestEqual(TEXT("index of 30"), FrameCapIndex(30), 0);
	TestEqual(TEXT("index of 60"), FrameCapIndex(60), 1);
	TestEqual(TEXT("index of 120"), FrameCapIndex(120), 2);
	TestEqual(TEXT("index of 144"), FrameCapIndex(144), 3);
	TestEqual(TEXT("index of no cap"), FrameCapIndex(0), 4);
	TestEqual(TEXT("index of 100 is the one of 120"), FrameCapIndex(100), 2);

	TestEqual(TEXT("label of 60"), FrameCapLabel(60), FString(TEXT("60")));
	TestEqual(TEXT("label of no cap"), FrameCapLabel(0), FString(TEXT("Unlimited")));
	TestEqual(TEXT("label of 100 is the one of 120"), FrameCapLabel(100), FString(TEXT("120")));

	return true;
}

// The dropdown list: no duplicates, no empty entry, largest first, and the current resolution is there even when the engine does not list it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesResolutionsTest, "PlotBuilder.Settings.Rules.Resolutions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesResolutionsTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;

	const TArray<FIntPoint> FromEngine = {
		FIntPoint(1920, 1080), FIntPoint(1280, 720), FIntPoint(1920, 1080), FIntPoint(0, 0), FIntPoint(-1, 720), FIntPoint(2560, 1440)
	};

	// Listed current: the duplicate and the two invalid entries go, the rest is sorted.
	const TArray<FIntPoint> Listed = BuildResolutionList(FromEngine, FIntPoint(1920, 1080));
	const TArray<FIntPoint> ExpectedListed = { FIntPoint(2560, 1440), FIntPoint(1920, 1080), FIntPoint(1280, 720) };
	TestTrue(TEXT("deduplicated, cleaned and sorted"), Listed == ExpectedListed);

	// Unknown current: added at its place.
	const TArray<FIntPoint> WithOdd = BuildResolutionList(FromEngine, FIntPoint(1600, 900));
	const TArray<FIntPoint> ExpectedOdd = { FIntPoint(2560, 1440), FIntPoint(1920, 1080), FIntPoint(1600, 900), FIntPoint(1280, 720) };
	TestTrue(TEXT("an unlisted current resolution is kept"), WithOdd == ExpectedOdd);
	TestEqual(TEXT("its index"), ResolutionIndex(WithOdd, FIntPoint(1600, 900)), 2);
	TestEqual(TEXT("a resolution that is not in the list"), ResolutionIndex(WithOdd, FIntPoint(800, 600)), static_cast<int32>(INDEX_NONE));

	// Same width: the taller one first.
	const TArray<FIntPoint> SameWidth = BuildResolutionList({ FIntPoint(1920, 1080), FIntPoint(1920, 1200) }, FIntPoint(1920, 1080));
	const TArray<FIntPoint> ExpectedSameWidth = { FIntPoint(1920, 1200), FIntPoint(1920, 1080) };
	TestTrue(TEXT("same width sorts by height"), SameWidth == ExpectedSameWidth);

	// The device does not answer: the list is the current resolution alone, and an invalid current adds nothing.
	const TArray<FIntPoint> Alone = BuildResolutionList({}, FIntPoint(1366, 768));
	TestEqual(TEXT("empty engine list"), Alone.Num(), 1);
	TestTrue(TEXT("holds the current one"), Alone[0] == FIntPoint(1366, 768));
	TestEqual(TEXT("nothing at all"), BuildResolutionList({}, FIntPoint(0, 0)).Num(), 0);

	TestEqual(TEXT("label"), ResolutionLabel(FIntPoint(1920, 1080)), FString(TEXT("1920 x 1080")));

	return true;
}

// "N changed" (values against the defaults) and "N changes not applied" (edited against applied) are the same count of differing fields.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesCountsTest, "PlotBuilder.Settings.Rules.Counts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesCountsTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;

	// Video.
	const FVideoValues Defaults;
	TestEqual(TEXT("same values, no change"), CountDifferences(Defaults, Defaults), 0);
	TestTrue(TEXT("equal values compare equal"), Defaults == FVideoValues());

	FVideoValues Edited = Defaults;
	Edited.Resolution = FIntPoint(1280, 720);
	Edited.FieldOfView = 100;
	TestEqual(TEXT("resolution and field of view"), CountDifferences(Edited, Defaults), 2);
	TestTrue(TEXT("the counts are symmetric"), CountDifferences(Defaults, Edited) == 2);

	FVideoValues Everything = Defaults;
	Everything.Resolution = FIntPoint(800, 600);
	Everything.Window = EWindowChoice::Windowed;
	Everything.bVSync = !Defaults.bVSync;
	Everything.FrameCap = 60;
	Everything.FieldOfView = 75;
	TestEqual(TEXT("all five fields"), CountDifferences(Everything, Defaults), 5);

	// A field put back to its default stops counting.
	Edited.FieldOfView = Defaults.FieldOfView;
	TestEqual(TEXT("one change left"), CountDifferences(Edited, Defaults), 1);

	// Audio.
	const FAudioValues AudioDefaults;
	TestEqual(TEXT("audio, no change"), CountDifferences(AudioDefaults, AudioDefaults), 0);

	FAudioValues Quiet = AudioDefaults;
	Quiet.Master = 50;
	TestEqual(TEXT("only the master volume"), CountDifferences(Quiet, AudioDefaults), 1);

	Quiet.Effects = 0;
	Quiet.bMuteInBackground = !AudioDefaults.bMuteInBackground;
	TestEqual(TEXT("all three audio fields"), CountDifferences(Quiet, AudioDefaults), 3);

	// The labels.
	TestEqual(TEXT("no changes"), ChangeCountLabel(0), FString(TEXT("No changes")));
	TestEqual(TEXT("one change"), ChangeCountLabel(1), FString(TEXT("1 change")));
	TestEqual(TEXT("three changes"), ChangeCountLabel(3), FString(TEXT("3 changes")));

	// Out-of-range values are made valid, so a bad saved file shows a sane page.
	FVideoValues Bad = Defaults;
	Bad.FieldOfView = 200;
	Bad.FrameCap = 100;
	const FVideoValues Fixed = Sanitized(Bad);
	TestEqual(TEXT("field of view clamped"), Fixed.FieldOfView, 110);
	TestEqual(TEXT("frame cap normalised"), Fixed.FrameCap, 120);

	FAudioValues Loud = AudioDefaults;
	Loud.Master = 150;
	Loud.Effects = -5;
	const FAudioValues Clamped = Sanitized(Loud);
	TestEqual(TEXT("master clamped"), Clamped.Master, 100);
	TestEqual(TEXT("effects clamped"), Clamped.Effects, 0);

	return true;
}

// "Start a new game" takes two yes in a row: the first card leads to the second, only the second one erases, and a cancel anywhere erases nothing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesNewGameTest, "PlotBuilder.Settings.Rules.NewGame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesNewGameTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;
	using EStep = FNewGameFlow::EStep;

	FNewGameFlow Flow;
	TestTrue(TEXT("no card at the start"), Flow.Step == EStep::Closed && !Flow.IsOpen());
	TestFalse(TEXT("a yes with no card erases nothing"), Flow.Advance());
	TestTrue(TEXT("and stays closed"), Flow.Step == EStep::Closed);

	Flow.Open();
	TestTrue(TEXT("the first card"), Flow.Step == EStep::First && Flow.IsOpen());
	TestFalse(TEXT("the first yes does not erase"), Flow.Advance());
	TestTrue(TEXT("it leads to the second card"), Flow.Step == EStep::Second);
	TestTrue(TEXT("the second yes erases"), Flow.Advance());
	TestTrue(TEXT("and the flow is closed"), Flow.Step == EStep::Closed);
	TestFalse(TEXT("a third yes erases nothing more"), Flow.Advance());

	Flow.Open();
	Flow.Cancel();
	TestTrue(TEXT("cancel on the first card closes"), Flow.Step == EStep::Closed);

	Flow.Open();
	Flow.Advance();
	Flow.Cancel();
	TestTrue(TEXT("cancel on the second card closes"), Flow.Step == EStep::Closed);
	TestFalse(TEXT("and nothing is erased after it"), Flow.Advance());

	Flow.Open();
	Flow.Advance();
	Flow.Open();
	TestTrue(TEXT("opened again, the flow starts from the first card"), Flow.Step == EStep::First);

	TestEqual(TEXT("what the first card lists"), NewGameErases(), FString(TEXT("money, tools, parcel and house")));

	// The Game page counts its one setting against its default (the controls card at start is on).
	const FGameValues Defaults;
	FGameValues Off;
	Off.bControlsReminder = false;
	TestEqual(TEXT("game: no change"), CountDifferences(Defaults, Defaults), 0);
	TestEqual(TEXT("game: the reminder off is one change"), CountDifferences(Off, Defaults), 1);

	return true;
}

// The countdown of the "Keep these display settings?" card: 12 seconds, expiry at exactly 0, and Keep or Revert only while it is pending.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSettingsRulesCountdownTest, "PlotBuilder.Settings.Rules.Countdown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSettingsRulesCountdownTest::RunTest(const FString& Parameters)
{
	using namespace SettingsRules;
	using EState = FKeepCountdown::EState;

	// No card: nothing happens, nothing is shown.
	FKeepCountdown Idle;
	Idle.Tick(5.f);
	TestTrue(TEXT("idle stays idle"), Idle.State == EState::Idle);
	TestFalse(TEXT("Keep with no card"), Idle.Confirm());
	TestFalse(TEXT("Revert with no card"), Idle.Cancel());
	TestEqual(TEXT("no seconds shown"), Idle.SecondsShown(), 0);

	// The full time at the start, and a partial second counts as a whole one.
	FKeepCountdown Card;
	Card.Start();
	TestTrue(TEXT("pending"), Card.IsPending());
	TestEqual(TEXT("12 seconds"), Card.Remaining, 12.f, 0.0001f);
	TestEqual(TEXT("shows 12"), Card.SecondsShown(), 12);
	Card.Tick(0.5f);
	TestEqual(TEXT("11.5 shows 12"), Card.SecondsShown(), 12);
	Card.Tick(0.5f);
	TestEqual(TEXT("11.0 shows 11"), Card.SecondsShown(), 11);
	Card.Tick(10.5f);
	TestTrue(TEXT("0.5 left is still pending"), Card.IsPending());
	TestEqual(TEXT("0.5 shows 1, never 0"), Card.SecondsShown(), 1);

	// Expiry at exactly 0 reverts, and Keep after that does nothing.
	Card.Tick(0.5f);
	TestTrue(TEXT("exactly 0 reverts"), Card.State == EState::Reverted);
	TestEqual(TEXT("remaining is 0"), Card.Remaining, 0.f, 0.0001f);
	TestFalse(TEXT("Keep after expiry"), Card.Confirm());
	TestTrue(TEXT("still reverted"), Card.State == EState::Reverted);
	TestEqual(TEXT("no seconds shown after expiry"), Card.SecondsShown(), 0);

	// A long frame cannot push the time below 0.
	FKeepCountdown Long;
	Long.Start();
	Long.Tick(100.f);
	TestTrue(TEXT("long step reverts"), Long.State == EState::Reverted);
	TestEqual(TEXT("remaining stays 0"), Long.Remaining, 0.f, 0.0001f);

	// 12 seconds in one step is exactly the expiry.
	FKeepCountdown Whole;
	Whole.Start();
	Whole.Tick(12.f);
	TestTrue(TEXT("12 seconds in one step reverts"), Whole.State == EState::Reverted);

	// A negative or null step changes nothing.
	FKeepCountdown Steady;
	Steady.Start();
	Steady.Tick(-3.f);
	Steady.Tick(0.f);
	TestEqual(TEXT("steps of 0 or less are ignored"), Steady.Remaining, 12.f, 0.0001f);

	// Keep while pending: confirmed, and the clock no longer matters.
	FKeepCountdown Keep;
	Keep.Start();
	Keep.Tick(3.f);
	TestTrue(TEXT("Keep while pending"), Keep.Confirm());
	TestTrue(TEXT("confirmed"), Keep.State == EState::Confirmed);
	Keep.Tick(100.f);
	TestTrue(TEXT("time no longer changes a confirmed card"), Keep.State == EState::Confirmed);
	TestFalse(TEXT("Revert after Keep"), Keep.Cancel());
	TestTrue(TEXT("still confirmed"), Keep.State == EState::Confirmed);

	// Revert while pending: reverted at once, and Keep after that does nothing.
	FKeepCountdown Revert;
	Revert.Start();
	TestTrue(TEXT("Revert while pending"), Revert.Cancel());
	TestTrue(TEXT("reverted"), Revert.State == EState::Reverted);
	TestFalse(TEXT("Keep after Revert"), Revert.Confirm());

	// A new change opens a new card, from any state.
	Revert.Start();
	TestTrue(TEXT("restart is pending again"), Revert.IsPending());
	TestEqual(TEXT("with the full time"), Revert.Remaining, 12.f, 0.0001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
