#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Controls/ControlsRules.h"

/**
 *  The remapping rules on hand-made rows. Run from the editor: Automation RunTests PlotBuilder.Controls.Rules
 */
namespace PBControlsRulesTests
{
	using namespace ControlsRules;

	FRow MakeRow(const TCHAR* Id, const FKey& Primary, const FKey& Alternate = FKey(), bool bFixed = false)
	{
		FRow Row;
		Row.Id = FName(Id);
		Row.Primary = Primary;
		Row.Alternate = Alternate;
		Row.bFixed = bFixed;
		return Row;
	}

	/** Q is Move left, Left arrow is Previous tool, E is both Interact and Rotate right (on purpose), B is the shop, and two fixed lines. */
	TArray<FRow> MakeRows()
	{
		TArray<FRow> Rows;
		Rows.Add(MakeRow(TEXT("MoveLeft"), EKeys::Q));
		Rows.Add(MakeRow(TEXT("PreviousTool"), EKeys::Left));
		Rows.Add(MakeRow(TEXT("Interact"), EKeys::E));
		Rows.Add(MakeRow(TEXT("RotateRight"), EKeys::E));
		Rows.Add(MakeRow(TEXT("Shop"), EKeys::B));
		Rows.Add(MakeRow(TEXT("Look"), EKeys::MouseX, FKey(), true));
		Rows.Add(MakeRow(TEXT("Pause"), EKeys::Escape, FKey(), true));
		return Rows;
	}

	TArray<FSharedPair> MakeShared()
	{
		TArray<FSharedPair> Shared;
		Shared.Add({ FName(TEXT("Interact")), FName(TEXT("RotateRight")) });
		return Shared;
	}

	const FRow& Get(const TArray<FRow>& Rows, const TCHAR* Id)
	{
		return *Rows.FindByPredicate([Id](const FRow& Row) { return Row.Id == FName(Id); });
	}
}

// A free key goes through, the same key is "unchanged", clearing is always allowed, and a line that does not exist is refused.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesBindTest, "PlotBuilder.Controls.Rules.Bind", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesBindTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();
	const FName MoveLeft(TEXT("MoveLeft"));

	TestTrue(TEXT("a free key is Ok"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, EKeys::G).Result == EBindResult::Ok);
	TestTrue(TEXT("the key it already has is Unchanged"), CheckBind(Rows, Shared, MoveLeft, ESlot::Primary, EKeys::Q).Result == EBindResult::Unchanged);
	TestTrue(TEXT("clearing a key is Ok"), CheckBind(Rows, Shared, MoveLeft, ESlot::Primary, FKey()).Result == EBindResult::Ok);
	TestTrue(TEXT("clearing an empty slot is Unchanged"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, FKey()).Result == EBindResult::Unchanged);
	TestTrue(TEXT("no such line"), CheckBind(Rows, Shared, FName(TEXT("Nothing")), ESlot::Primary, EKeys::G).Result == EBindResult::UnknownRow);

	return true;
}

// Another line has the key: a conflict that names it, and "Swap keys" is offered when exactly one ordinary line holds it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesConflictTest, "PlotBuilder.Controls.Rules.Conflict", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesConflictTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();

	// Left arrow is Previous tool: one holder, ordinary, so it can be swapped.
	const FBindCheck OneHolder = CheckBind(Rows, Shared, FName(TEXT("MoveLeft")), ESlot::Primary, EKeys::Left);
	TestTrue(TEXT("a conflict"), OneHolder.Result == EBindResult::Conflict);
	TestEqual(TEXT("one holder"), OneHolder.Conflicts.Num(), 1);
	TestEqual(TEXT("it is Previous tool"), OneHolder.Conflicts[0], FName(TEXT("PreviousTool")));
	TestTrue(TEXT("swappable"), OneHolder.bCanSwap);

	// E is held by Interact and Rotate right, which share it on purpose, but not by the shop: two holders, so no swap.
	const FBindCheck TwoHolders = CheckBind(Rows, Shared, FName(TEXT("Shop")), ESlot::Primary, EKeys::E);
	TestTrue(TEXT("a conflict"), TwoHolders.Result == EBindResult::Conflict);
	TestEqual(TEXT("two holders"), TwoHolders.Conflicts.Num(), 2);
	TestTrue(TEXT("two holders: no swap"), !TwoHolders.bCanSwap);

	// The mouse look is a fixed line: it can hold a key but never gives it away.
	const FBindCheck FixedHolder = CheckBind(Rows, Shared, FName(TEXT("Shop")), ESlot::Alternate, EKeys::MouseX);
	TestTrue(TEXT("a conflict with the look line"), FixedHolder.Result == EBindResult::Conflict);
	TestTrue(TEXT("a fixed holder: no swap"), !FixedHolder.bCanSwap);

	return true;
}

// Swapping: the edited slot takes the key, the holder takes the old one, or nothing when the edited slot was empty. Same line: the slots trade places.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesSwapTest, "PlotBuilder.Controls.Rules.Swap", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesSwapTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();

	// Move left (Q) takes Left arrow: Previous tool takes Q.
	TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	TestTrue(TEXT("swapped"), Swap(Rows, Shared, FName(TEXT("MoveLeft")), ESlot::Primary, EKeys::Left));
	TestTrue(TEXT("Move left has Left arrow"), PBControlsRulesTests::Get(Rows, TEXT("MoveLeft")).Primary == EKeys::Left);
	TestTrue(TEXT("Previous tool has Q"), PBControlsRulesTests::Get(Rows, TEXT("PreviousTool")).Primary == EKeys::Q);

	// The shop's empty alternate slot takes Q: Move left is left without a key (the footer would say 1 action has no key).
	Rows = PBControlsRulesTests::MakeRows();
	TestEqual(TEXT("nothing is missing a key at first"), CountWithoutKey(Rows), 0);
	TestTrue(TEXT("swapped into an empty slot"), Swap(Rows, Shared, FName(TEXT("Shop")), ESlot::Alternate, EKeys::Q));
	TestTrue(TEXT("the shop has Q on its alternate slot"), PBControlsRulesTests::Get(Rows, TEXT("Shop")).Alternate == EKeys::Q);
	TestTrue(TEXT("Move left lost its key"), !PBControlsRulesTests::Get(Rows, TEXT("MoveLeft")).Primary.IsValid());
	TestEqual(TEXT("one action without a key"), CountWithoutKey(Rows), 1);

	// The shop already has B as its primary key: B on the alternate slot moves it there and clears the primary.
	Rows = PBControlsRulesTests::MakeRows();
	TestTrue(TEXT("swapped inside one line"), Swap(Rows, Shared, FName(TEXT("Shop")), ESlot::Alternate, EKeys::B));
	TestTrue(TEXT("the primary slot is empty"), !PBControlsRulesTests::Get(Rows, TEXT("Shop")).Primary.IsValid());
	TestTrue(TEXT("the alternate slot has B"), PBControlsRulesTests::Get(Rows, TEXT("Shop")).Alternate == EKeys::B);

	// A swap that is not allowed changes nothing.
	Rows = PBControlsRulesTests::MakeRows();
	TestTrue(TEXT("two holders: refused"), !Swap(Rows, Shared, FName(TEXT("Shop")), ESlot::Primary, EKeys::E));
	TestTrue(TEXT("the shop still has B"), PBControlsRulesTests::Get(Rows, TEXT("Shop")).Primary == EKeys::B);

	return true;
}

// Interact and Rotate right share E on purpose: no conflict between them, and each one says who it shares with.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesSharedTest, "PlotBuilder.Controls.Rules.Shared", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesSharedTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();

	TestEqual(TEXT("Interact shares with Rotate right"), SharedWith(Rows, Shared, FName(TEXT("Interact")), ESlot::Primary), FName(TEXT("RotateRight")));
	TestEqual(TEXT("and the other way round"), SharedWith(Rows, Shared, FName(TEXT("RotateRight")), ESlot::Primary), FName(TEXT("Interact")));
	TestEqual(TEXT("the shop shares with nobody"), SharedWith(Rows, Shared, FName(TEXT("Shop")), ESlot::Primary), FName(NAME_None));
	TestEqual(TEXT("an empty slot shares with nobody"), SharedWith(Rows, Shared, FName(TEXT("Interact")), ESlot::Alternate), FName(NAME_None));

	// Rotate right moves off E and comes back: allowed, since Interact is its partner. Without the pair it would be a conflict.
	Rows[3].Primary = EKeys::G;
	TestTrue(TEXT("back onto E, shared on purpose"), CheckBind(Rows, Shared, FName(TEXT("RotateRight")), ESlot::Primary, EKeys::E).Result == EBindResult::Ok);
	TestTrue(TEXT("without the pair it is a conflict"), CheckBind(Rows, TArray<FSharedPair>(), FName(TEXT("RotateRight")), ESlot::Primary, EKeys::E).Result == EBindResult::Conflict);

	return true;
}

// Fixed lines cannot be changed, and the console and Escape cannot be given to an action (Escape is held by the fixed pause line: Reserved wins).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesFixedReservedTest, "PlotBuilder.Controls.Rules.FixedReserved", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesFixedReservedTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();

	TestTrue(TEXT("the look line is fixed"), CheckBind(Rows, Shared, FName(TEXT("Look")), ESlot::Primary, EKeys::G).Result == EBindResult::Fixed);
	TestTrue(TEXT("the console key is reserved"), CheckBind(Rows, Shared, FName(TEXT("Shop")), ESlot::Alternate, EKeys::Tilde).Result == EBindResult::Reserved);
	TestTrue(TEXT("Escape is reserved, not a conflict with the pause line"), CheckBind(Rows, Shared, FName(TEXT("Shop")), ESlot::Alternate, EKeys::Escape).Result == EBindResult::Reserved);
	TestEqual(TEXT("the console"), ReservedFor(EKeys::Tilde), FString(TEXT("the console")));
	TestEqual(TEXT("pause and cancel"), ReservedFor(EKeys::Escape), FString(TEXT("pause and cancel")));
	TestTrue(TEXT("a letter is not reserved"), ReservedFor(EKeys::G).IsEmpty() && !IsReserved(EKeys::G));

	return true;
}

// The footer counts only the lines the player can change, and only those with no key on either slot.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesUnsetTest, "PlotBuilder.Controls.Rules.Unset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesUnsetTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	TestEqual(TEXT("none at first"), CountWithoutKey(Rows), 0);

	Rows.Add(PBControlsRulesTests::MakeRow(TEXT("Jump"), FKey()));
	TestEqual(TEXT("Jump has no key"), CountWithoutKey(Rows), 1);

	Rows.Add(PBControlsRulesTests::MakeRow(TEXT("Grab"), FKey(), EKeys::G));
	TestEqual(TEXT("an alternate key is enough"), CountWithoutKey(Rows), 1);

	Rows.Add(PBControlsRulesTests::MakeRow(TEXT("Locked"), FKey(), FKey(), true));
	TestEqual(TEXT("a fixed line is not counted"), CountWithoutKey(Rows), 1);

	return true;
}

// The short names of the keys the list and the hint show. A key with no short name falls back to the engine's name.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesLabelTest, "PlotBuilder.Controls.Rules.KeyLabel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesLabelTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	TestEqual(TEXT("no key, no label"), KeyLabel(FKey()), FString());
	TestEqual(TEXT("left click"), KeyLabel(EKeys::LeftMouseButton), FString(TEXT("Left click")));
	TestEqual(TEXT("right click"), KeyLabel(EKeys::RightMouseButton), FString(TEXT("Right click")));
	TestEqual(TEXT("wheel down"), KeyLabel(EKeys::MouseScrollDown), FString(TEXT("Wheel down")));
	TestEqual(TEXT("wheel up"), KeyLabel(EKeys::MouseScrollUp), FString(TEXT("Wheel up")));
	TestEqual(TEXT("left arrow"), KeyLabel(EKeys::Left), FString(TEXT("Left arrow")));
	TestEqual(TEXT("space"), KeyLabel(EKeys::SpaceBar), FString(TEXT("Space")));
	TestEqual(TEXT("escape"), KeyLabel(EKeys::Escape), FString(TEXT("Esc")));
	TestEqual(TEXT("numpad plus"), KeyLabel(EKeys::Add), FString(TEXT("Num +")));
	TestEqual(TEXT("numpad minus"), KeyLabel(EKeys::Subtract), FString(TEXT("Num -")));
	TestEqual(TEXT("a letter falls back to its name"), KeyLabel(EKeys::Z), FString(TEXT("Z")));

	return true;
}

// The search box keeps a line when the text is in its name, its group or its keys, whatever the case, and an empty text keeps every line.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesSearchTest, "PlotBuilder.Controls.Rules.Search", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesSearchTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	TestTrue(TEXT("empty text keeps the line"), MatchesSearch(TEXT(""), TEXT("Move left"), TEXT("Move"), TEXT("Q")));
	TestTrue(TEXT("spaces only keep the line"), MatchesSearch(TEXT("   "), TEXT("Move left"), TEXT("Move"), TEXT("Q")));
	TestTrue(TEXT("part of the name"), MatchesSearch(TEXT("left"), TEXT("Move left"), TEXT("Move"), TEXT("Q")));
	TestTrue(TEXT("the case does not matter"), MatchesSearch(TEXT("LEFT"), TEXT("Move left"), TEXT("Tools"), TEXT("Q")));
	TestTrue(TEXT("the text is trimmed"), MatchesSearch(TEXT("  left  "), TEXT("Move left"), TEXT("Move"), TEXT("Q")));
	TestTrue(TEXT("the group"), MatchesSearch(TEXT("tools"), TEXT("Next"), TEXT("Tools"), TEXT("Right arrow")));
	TestTrue(TEXT("the keys"), MatchesSearch(TEXT("left click"), TEXT("Use tool"), TEXT("Tools"), TEXT("Left click / Z")));
	TestTrue(TEXT("a single letter finds its key"), MatchesSearch(TEXT("z"), TEXT("Use tool"), TEXT("Tools"), TEXT("Left click / Z")));
	TestFalse(TEXT("nothing matches"), MatchesSearch(TEXT("jump"), TEXT("Use tool"), TEXT("Tools"), TEXT("Left click / Z")));

	return true;
}

// Escape takes one step at a time, from the top of the stack: capture, confirmation card, Settings page, pause menu, another screen, then the pause opens.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesEscapeTest, "PlotBuilder.Controls.Rules.Escape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesEscapeTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	FEscapeState State;
	TestTrue(TEXT("nothing open: the pause opens"), ResolveEscape(State) == EEscapeAction::OpenPause);

	State.bOtherScreenOpen = true;
	TestTrue(TEXT("the shop is open: it handles Escape, the pause stays closed"), ResolveEscape(State) == EEscapeAction::LetScreenHandle);

	State = FEscapeState();
	State.bPauseOpen = true;
	TestTrue(TEXT("pause menu: resume"), ResolveEscape(State) == EEscapeAction::ResumeGame);

	State.bSettingsOpen = true;
	TestTrue(TEXT("Settings page: back to the pause menu"), ResolveEscape(State) == EEscapeAction::BackToPauseMenu);

	State.bConfirmOpen = true;
	TestTrue(TEXT("a card on top: cancel it first"), ResolveEscape(State) == EEscapeAction::CancelConfirm);

	State.bCapturingKey = true;
	TestTrue(TEXT("waiting for a key: cancel the capture first"), ResolveEscape(State) == EEscapeAction::CancelCapture);

	return true;
}

// The console keys of the machine (the engine adds the one of the keyboard layout) are kept like the tilde, and only when the list says so.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesConsoleKeyTest, "PlotBuilder.Controls.Rules.ConsoleKey", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesConsoleKeyTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const TArray<FRow> Rows = PBControlsRulesTests::MakeRows();
	const TArray<FSharedPair> Shared = PBControlsRulesTests::MakeShared();
	const FName MoveLeft(TEXT("MoveLeft"));
	const TArray<FKey> ConsoleKeys = { EKeys::Tilde, EKeys::Apostrophe };

	TestTrue(TEXT("without the list, the apostrophe is a free key"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, EKeys::Apostrophe).Result == EBindResult::Ok);
	TestTrue(TEXT("with the list, it is reserved"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, EKeys::Apostrophe, ConsoleKeys).Result == EBindResult::Reserved);
	TestEqual(TEXT("and it is reserved for the console"), ReservedFor(EKeys::Apostrophe, ConsoleKeys), FString(TEXT("the console")));
	TestTrue(TEXT("the tilde is reserved even with no list"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, EKeys::Tilde).Result == EBindResult::Reserved);
	TestTrue(TEXT("a key that is not in the list stays free"), CheckBind(Rows, Shared, MoveLeft, ESlot::Alternate, EKeys::G, ConsoleKeys).Result == EBindResult::Ok);

	return true;
}

// A screen that closes on the key of its action follows the line: the keys it has now, the default key when the line is unknown, nothing when the line has no key.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesCloseKeyTest, "PlotBuilder.Controls.Rules.CloseKey", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesCloseKeyTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	const FRow Remapped = PBControlsRulesTests::MakeRow(TEXT("Shop"), EKeys::K);
	TestTrue(TEXT("the new key closes"), IsKeyOfLine(EKeys::K, &Remapped, EKeys::B));
	TestFalse(TEXT("the old default no longer does"), IsKeyOfLine(EKeys::B, &Remapped, EKeys::B));

	const FRow TwoKeys = PBControlsRulesTests::MakeRow(TEXT("Shop"), EKeys::B, EKeys::Enter);
	TestTrue(TEXT("the alternate key closes too"), IsKeyOfLine(EKeys::Enter, &TwoKeys, EKeys::B));
	TestTrue(TEXT("and so does the primary"), IsKeyOfLine(EKeys::B, &TwoKeys, EKeys::B));

	const FRow NoKey = PBControlsRulesTests::MakeRow(TEXT("Shop"), FKey());
	TestFalse(TEXT("a line with no key never matches, even the default"), IsKeyOfLine(EKeys::B, &NoKey, EKeys::B));
	TestFalse(TEXT("and an invalid key matches nothing"), IsKeyOfLine(FKey(), &NoKey, FKey()));

	TestTrue(TEXT("an unknown line is the default key"), IsKeyOfLine(EKeys::B, nullptr, EKeys::B));
	TestFalse(TEXT("and not another key"), IsKeyOfLine(EKeys::K, nullptr, EKeys::B));

	return true;
}

// The look factor is 4 to the power of (2 * slider - 1): 0.25 at 0, 0.5 at a quarter, 1 in the middle, 2 at three quarters, 4 at 1.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBControlsRulesLookScaleTest, "PlotBuilder.Controls.Rules.LookScale", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBControlsRulesLookScaleTest::RunTest(const FString& Parameters)
{
	using namespace ControlsRules;

	TestEqual(TEXT("left end"), LookScale(0.f), 0.25f, 0.0001f);
	TestEqual(TEXT("a quarter"), LookScale(0.25f), 0.5f, 0.0001f);
	TestEqual(TEXT("middle is the old feel"), LookScale(0.5f), 1.f, 0.0001f);
	TestEqual(TEXT("three quarters"), LookScale(0.75f), 2.f, 0.0001f);
	TestEqual(TEXT("right end"), LookScale(1.f), 4.f, 0.0001f);
	TestEqual(TEXT("below the slider is clamped"), LookScale(-3.f), 0.25f, 0.0001f);
	TestEqual(TEXT("above the slider is clamped"), LookScale(7.f), 4.f, 0.0001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
