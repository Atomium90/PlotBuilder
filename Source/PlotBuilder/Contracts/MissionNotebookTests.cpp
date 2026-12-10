#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Contracts/MissionNotebook.h"

/**
 *  The notebook data on small hand-made snapshots (the notebook, the progress ring and the leave-the-site card all read it,
 *  so what they say is checked here, without a level). Run them from the editor: Automation RunTests PlotBuilder.Contracts.Notebook
 */
namespace PBNotebookTests
{
	FMissionSnapshot MakeFinishedHouse()
	{
		FMissionSnapshot Snapshot;
		Snapshot.TargetWeight = 1000;
		Snapshot.TargetDestroyedWeight = 1000;
		Snapshot.MustStayWeight = 400;
		return Snapshot;
	}

	FSalvageResult MakeItem(const TCHAR* Name, bool bDelivered, bool bDestroyed, bool bCarried, bool bOnSite, float HPRatio = 1.f)
	{
		FSalvageResult Item;
		Item.Name = Name;
		Item.Value = 100;
		Item.bDelivered = bDelivered;
		Item.bDestroyed = bDestroyed;
		Item.bCarried = bCarried;
		Item.bOnSite = bOnSite;
		Item.HPRatio = HPRatio;
		return Item;
	}

	FZoneResult MakeZone(const TCHAR* Label, float ToolDamage)
	{
		FZoneResult Zone;
		Zone.Name = TEXT("Zone");
		Zone.Label = Label;
		Zone.ToolDamageRatio = ToolDamage;
		return Zone;
	}
}

// Five pieces in five states. The list puts the ones that need the player first: in hands, then the two still in the house
// (one on the plot, one outside it), then delivered, then destroyed. 1 of 5 delivered; 3 could still be delivered.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookFurnitureTest, "PlotBuilder.Contracts.Notebook.Furniture", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookFurnitureTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Snapshot = PBNotebookTests::MakeFinishedHouse();
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("Sofa"), true, false, false, false, 0.9f));
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("TV"), false, false, true, true));
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("Lamp"), false, false, false, true));
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("Fridge"), false, true, false, false));
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("Desk"), false, false, false, false));

	const FNotebookData Data = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());
	const FNotebookSection* Section = Data.FindSection(ENotebookSection::Furniture);

	if (!TestNotNull(TEXT("furniture section"), Section) || !TestEqual(TEXT("five lines"), Section->Lines.Num(), 5))
	{
		return false;
	}

	TestEqual(TEXT("first: in hands"), Section->Lines[0].Name, FString(TEXT("TV")));
	TestEqual(TEXT("first state"), Section->Lines[0].State, FString(TEXT("In your hands")));
	TestTrue(TEXT("first status"), Section->Lines[0].Status == ENotebookState::Carried);
	TestEqual(TEXT("second: to do, on the plot"), Section->Lines[1].State, FString(TEXT("Still on the plot")));
	TestEqual(TEXT("third: to do, outside"), Section->Lines[2].State, FString(TEXT("Left outside the plot")));
	TestEqual(TEXT("fourth: delivered"), Section->Lines[3].State, FString(TEXT("Delivered, 90 %")));

	// A piece worth 100 at 90 % health is worth 75 to the client (the default curve: 0.5 at 0.8, 1.0 at 1.0). The four others are worth nothing.
	TestEqual(TEXT("figure of the delivered piece"), Section->Lines[3].Figure, FString(TEXT("75 / 100")));
	TestEqual(TEXT("figure of a carried piece"), Section->Lines[0].Figure, FString(TEXT("0 / 100")));
	TestEqual(TEXT("figure of the section"), Section->Figure, FString(TEXT("75 kept of 500")));
	TestTrue(TEXT("last: lost"), Section->Lines[4].Status == ENotebookState::Lost);
	TestEqual(TEXT("count"), Section->Count, FString(TEXT("1 / 5")));
	TestEqual(TEXT("summary"), Section->Summary, FString(TEXT("1 of 5 delivered, 3 still to deliver, 1 destroyed")));
	TestTrue(TEXT("section status"), Section->Status == ENotebookState::Warning);
	TestEqual(TEXT("pending"), Data.PendingFurniture, 3);
	TestFalse(TEXT("job not complete"), Data.bJobComplete);

	return true;
}

// A piece that is destroyed cannot be recovered: asking about it on the way out would be noise. All the house is down, one piece
// delivered and one destroyed: the job is complete, but the section still reads as a warning (a loss).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookLostPieceTest, "PlotBuilder.Contracts.Notebook.LostPieceDoesNotBlock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookLostPieceTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Snapshot = PBNotebookTests::MakeFinishedHouse();
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("Sofa"), true, false, false, false));
	Snapshot.Salvage.Add(PBNotebookTests::MakeItem(TEXT("TV"), false, true, false, false));

	const FNotebookData Data = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());
	const FNotebookSection* Section = Data.FindSection(ENotebookSection::Furniture);

	TestTrue(TEXT("job complete"), Data.bJobComplete);
	TestEqual(TEXT("nothing pending"), Data.PendingFurniture, 0);

	if (TestNotNull(TEXT("furniture section"), Section))
	{
		TestTrue(TEXT("a loss is still a warning"), Section->Status == ENotebookState::Warning);
		TestEqual(TEXT("summary"), Section->Summary, FString(TEXT("1 of 2 delivered, 1 destroyed")));
	}

	return true;
}

// 800 of 1000 down: the ring says 80 %, the job is not complete, and a contract with no condition has no section.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookCompletionTest, "PlotBuilder.Contracts.Notebook.Completion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookCompletionTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Snapshot = PBNotebookTests::MakeFinishedHouse();
	Snapshot.TargetDestroyedWeight = 800;

	const FNotebookData Data = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());

	TestNearlyEqual(TEXT("completion"), Data.Completion, 0.8f, 0.001f);
	TestFalse(TEXT("job not complete"), Data.bJobComplete);
	TestEqual(TEXT("no section"), Data.Sections.Num(), 0);

	// Nothing to destroy at all (an empty target set) counts as done, like the report.
	const FNotebookData Empty = MissionNotebook::Build(FContractDefinition(), FMissionSnapshot(), FScoringParams());
	TestNearlyEqual(TEXT("empty completion"), Empty.Completion, 1.f, 0.001f);
	TestTrue(TEXT("empty job complete"), Empty.bJobComplete);

	return true;
}

// Two zones, one untouched, one that lost 10 % to a tool: the second shows its damage and a bar, the section says 1 of 2 damaged.
// A single zone is summed up by its own name.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookZonesTest, "PlotBuilder.Contracts.Notebook.Zones", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookZonesTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Snapshot = PBNotebookTests::MakeFinishedHouse();
	Snapshot.Zones.Add(PBNotebookTests::MakeZone(TEXT("Garage"), 0.f));
	Snapshot.Zones.Add(PBNotebookTests::MakeZone(TEXT("Neighbour's shed"), 0.1f));

	const FNotebookData Data = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());
	const FNotebookSection* Section = Data.FindSection(ENotebookSection::Zones);

	if (!TestNotNull(TEXT("zones section"), Section) || !TestEqual(TEXT("two lines"), Section->Lines.Num(), 2))
	{
		return false;
	}

	TestEqual(TEXT("title"), Section->Title, FString(TEXT("Protected zones")));
	TestEqual(TEXT("count"), Section->Count, FString(TEXT("2 active")));
	TestEqual(TEXT("untouched"), Section->Lines[0].State, FString(TEXT("Untouched")));
	TestNearlyEqual(TEXT("no bar when untouched"), Section->Lines[0].Damage, -1.f, 0.001f);
	TestEqual(TEXT("damaged"), Section->Lines[1].State, FString(TEXT("Damaged, 10 %")));
	TestNearlyEqual(TEXT("bar"), Section->Lines[1].Damage, 0.1f, 0.001f);
	TestEqual(TEXT("summary"), Section->Summary, FString(TEXT("1 of 2 damaged")));
	TestTrue(TEXT("status"), Section->Status == ENotebookState::Warning);

	Snapshot.Zones.RemoveAt(0);
	const FNotebookData Single = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());
	const FNotebookSection* SingleSection = Single.FindSection(ENotebookSection::Zones);

	if (TestNotNull(TEXT("single zone section"), SingleSection))
	{
		TestEqual(TEXT("title"), SingleSection->Title, FString(TEXT("Protected zone")));
		TestEqual(TEXT("name"), SingleSection->SummaryName, FString(TEXT("Neighbour's shed")));
		TestEqual(TEXT("summary"), SingleSection->Summary, FString(TEXT("Damaged, 10 %")));
	}

	// A zone with no label still reads as something.
	FMissionSnapshot NoLabel = PBNotebookTests::MakeFinishedHouse();
	NoLabel.Zones.Add(PBNotebookTests::MakeZone(TEXT(""), 0.f));
	const FNotebookData Unnamed = MissionNotebook::Build(FContractDefinition(), NoLabel, FScoringParams());

	if (const FNotebookSection* UnnamedSection = Unnamed.FindSection(ENotebookSection::Zones))
	{
		TestEqual(TEXT("fallback name"), UnnamedSection->Lines[0].Name, FString(TEXT("Protected zone")));
	}

	return true;
}

// The room to keep reads the must-stay set (100 of 400 down = 25 %), the forbidden tool reads the flag of the snapshot.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookConditionsTest, "PlotBuilder.Contracts.Notebook.KeepAndForbidden", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookConditionsTest::RunTest(const FString& Parameters)
{
	FContractDefinition Contract;

	FContractCondition& Keep = Contract.Conditions.AddDefaulted_GetRef();
	Keep.Type = EConditionType::KeepStanding;
	Keep.Param = FName(TEXT("LivingRoom"));

	FContractCondition& Forbidden = Contract.Conditions.AddDefaulted_GetRef();
	Forbidden.Type = EConditionType::ForbiddenTool;
	Forbidden.Param = FName(TEXT("Jackhammer"));

	FMissionSnapshot Snapshot = PBNotebookTests::MakeFinishedHouse();

	const FNotebookData Clean = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
	const FNotebookSection* CleanKeep = Clean.FindSection(ENotebookSection::KeepStanding);
	const FNotebookSection* CleanTool = Clean.FindSection(ENotebookSection::ForbiddenTool);

	if (!TestNotNull(TEXT("keep section"), CleanKeep) || !TestNotNull(TEXT("tool section"), CleanTool))
	{
		return false;
	}

	TestEqual(TEXT("room name"), CleanKeep->Lines[0].Name, FString(TEXT("Living room")));
	TestEqual(TEXT("still standing"), CleanKeep->Lines[0].State, FString(TEXT("Still standing")));
	TestTrue(TEXT("room ok"), CleanKeep->Status == ENotebookState::Ok);
	TestEqual(TEXT("tool name"), CleanTool->Lines[0].Name, FString(TEXT("Jackhammer")));
	TestEqual(TEXT("not used"), CleanTool->Lines[0].State, FString(TEXT("Not used")));

	Snapshot.MustStayDestroyedWeight = 100;
	Snapshot.ForbiddenToolName = FName(TEXT("Jackhammer"));
	Snapshot.bForbiddenToolUsed = true;

	const FNotebookData Hurt = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
	const FNotebookSection* HurtKeep = Hurt.FindSection(ENotebookSection::KeepStanding);
	const FNotebookSection* HurtTool = Hurt.FindSection(ENotebookSection::ForbiddenTool);

	if (TestNotNull(TEXT("keep section"), HurtKeep) && TestNotNull(TEXT("tool section"), HurtTool))
	{
		TestEqual(TEXT("room hurt"), HurtKeep->Lines[0].State, FString(TEXT("25 % of what had to stay is down")));
		TestNearlyEqual(TEXT("room bar"), HurtKeep->Lines[0].Damage, 0.25f, 0.001f);
		TestTrue(TEXT("room warning"), HurtKeep->Status == ENotebookState::Warning);
		TestTrue(TEXT("tool warning"), HurtTool->Status == ENotebookState::Warning);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookRoomNameTest, "PlotBuilder.Contracts.Notebook.RoomName", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookRoomNameTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("one word"), MissionNotebook::RoomName(FName(TEXT("Bedroom"))), FString(TEXT("Bedroom")));
	TestEqual(TEXT("two words"), MissionNotebook::RoomName(FName(TEXT("LivingRoom"))), FString(TEXT("Living room")));

	return true;
}

namespace PBNotebookTests
{
	FContractDefinition MakeInitiation()
	{
		FContractDefinition Contract;
		Contract.bInitiation = true;
		return Contract;
	}

	/** The section of the steps of the initiation, or nullptr. */
	const FNotebookSection* StepsOf(const FNotebookData& Data)
	{
		return Data.FindSection(ENotebookSection::Initiation);
	}

	/** How many lines of the steps are ticked. */
	int32 DoneSteps(const FNotebookSection& Section)
	{
		int32 Done = 0;

		for (const FNotebookLine& Line : Section.Lines)
		{
			Done += Line.Status == ENotebookState::Done ? 1 : 0;
		}

		return Done;
	}

	/** The index of the line that carries bNext, or INDEX_NONE; -2 when more than one does (it must be one at most). */
	int32 NextStep(const FNotebookSection& Section)
	{
		int32 Found = INDEX_NONE;

		for (int32 Index = 0; Index < Section.Lines.Num(); ++Index)
		{
			if (Section.Lines[Index].bNext)
			{
				if (Found != INDEX_NONE)
				{
					return -2;
				}

				Found = Index;
			}
		}

		return Found;
	}

	/** A finished house with one piece of furniture still to hand back: the initiation of the GDD, five steps. */
	FMissionSnapshot MakeInitiationSnapshot()
	{
		FMissionSnapshot Snapshot = MakeFinishedHouse();
		Snapshot.Salvage.Add(MakeItem(TEXT("Sofa"), false, false, false, true));
		return Snapshot;
	}
}

// A normal contract has no steps. The initiation has them, first on the page, with no summary of their own (the leave card and the debrief
// skip a section with none), and the other sections keep theirs. With one piece of furniture and one zone: steps, furniture, zone.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookInitiationSectionTest, "PlotBuilder.Contracts.Notebook.InitiationSection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookInitiationSectionTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Snapshot = PBNotebookTests::MakeInitiationSnapshot();
	Snapshot.Zones.Add(PBNotebookTests::MakeZone(TEXT("Garage"), 0.f));

	const FNotebookData Normal = MissionNotebook::Build(FContractDefinition(), Snapshot, FScoringParams());
	TestNull(TEXT("a normal contract has no steps"), PBNotebookTests::StepsOf(Normal));

	const FNotebookData Data = MissionNotebook::Build(PBNotebookTests::MakeInitiation(), Snapshot, FScoringParams());

	if (!TestEqual(TEXT("steps, furniture, zone"), Data.Sections.Num(), 3))
	{
		return false;
	}

	TestTrue(TEXT("the steps come first"), Data.Sections[0].Kind == ENotebookSection::Initiation);
	TestTrue(TEXT("then the furniture"), Data.Sections[1].Kind == ENotebookSection::Furniture);
	TestTrue(TEXT("then the zone"), Data.Sections[2].Kind == ENotebookSection::Zones);
	TestTrue(TEXT("the steps have no summary"), Data.Sections[0].SummaryName.IsEmpty());
	TestFalse(TEXT("the furniture keeps its summary"), Data.Sections[1].SummaryName.IsEmpty());
	TestFalse(TEXT("the zone keeps its summary"), Data.Sections[2].SummaryName.IsEmpty());

	// The order of the GDD: partition, focus card, furniture, load-bearing wall, truck.
	const FNotebookSection& Steps = Data.Sections[0];

	if (TestEqual(TEXT("five steps with one piece of furniture"), Steps.Lines.Num(), 5))
	{
		TestEqual(TEXT("1"), Steps.Lines[0].Name, FString(TEXT("Strike an interior wall")));
		TestEqual(TEXT("2"), Steps.Lines[1].Name, FString(TEXT("Read the focus card")));
		TestEqual(TEXT("3"), Steps.Lines[2].Name, FString(TEXT("Hand back the furniture")));
		TestEqual(TEXT("4"), Steps.Lines[3].Name, FString(TEXT("Bring down a load-bearing wall")));
		TestEqual(TEXT("5"), Steps.Lines[4].Name, FString(TEXT("Leave by the truck")));
	}

	return true;
}

// Each fact ticks its own line and nothing else, whatever the order. With no fact: 0 / 5. With one fact at a time: that line is Done, the
// four others are not, and the count reads 1 / 5. The furniture line is ticked by the piece being delivered.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookInitiationFactsTest, "PlotBuilder.Contracts.Notebook.InitiationFacts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookInitiationFactsTest::RunTest(const FString& Parameters)
{
	const FContractDefinition Contract = PBNotebookTests::MakeInitiation();

	const FNotebookData None = MissionNotebook::Build(Contract, PBNotebookTests::MakeInitiationSnapshot(), FScoringParams());
	const FNotebookSection* NoneSteps = PBNotebookTests::StepsOf(None);

	if (!TestNotNull(TEXT("steps with no fact"), NoneSteps))
	{
		return false;
	}

	TestEqual(TEXT("no fact: nothing ticked"), PBNotebookTests::DoneSteps(*NoneSteps), 0);
	TestEqual(TEXT("no fact: count"), NoneSteps->Count, FString(TEXT("0 / 5")));

	for (int32 Step = 0; Step < 5; ++Step)
	{
		FMissionSnapshot Snapshot = PBNotebookTests::MakeInitiationSnapshot();

		switch (Step)
		{
		case 0: Snapshot.bPartitionHit = true; break;
		case 1: Snapshot.bFocusCardSeen = true; break;
		case 2: Snapshot.Salvage[0].bDelivered = true; break;
		case 3: Snapshot.bBearingWallDown = true; break;
		default: Snapshot.bLeftByTruck = true; break;
		}

		const FNotebookData Data = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
		const FNotebookSection* Steps = PBNotebookTests::StepsOf(Data);

		if (!TestNotNull(TEXT("steps"), Steps) || !TestEqual(TEXT("five lines"), Steps->Lines.Num(), 5))
		{
			return false;
		}

		TestEqual(*FString::Printf(TEXT("fact %d: one line ticked"), Step), PBNotebookTests::DoneSteps(*Steps), 1);
		TestTrue(*FString::Printf(TEXT("fact %d: it is its own line"), Step), Steps->Lines[Step].Status == ENotebookState::Done);
		TestEqual(*FString::Printf(TEXT("fact %d: count"), Step), Steps->Count, FString(TEXT("1 / 5")));
	}

	return true;
}

// Three facts out of order (the truck, the wall, the partition) read 3 / 5, and the step to point at is the first one still to do: the
// focus card (the second line). With the card read and the furniture handed back: 5 / 5, the section is Ok and nothing is pointed at.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookInitiationNextTest, "PlotBuilder.Contracts.Notebook.InitiationNext", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookInitiationNextTest::RunTest(const FString& Parameters)
{
	const FContractDefinition Contract = PBNotebookTests::MakeInitiation();

	FMissionSnapshot Snapshot = PBNotebookTests::MakeInitiationSnapshot();
	Snapshot.bLeftByTruck = true;
	Snapshot.bBearingWallDown = true;
	Snapshot.bPartitionHit = true;

	const FNotebookData Partial = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
	const FNotebookSection* PartialSteps = PBNotebookTests::StepsOf(Partial);

	if (!TestNotNull(TEXT("steps"), PartialSteps))
	{
		return false;
	}

	TestEqual(TEXT("count"), PartialSteps->Count, FString(TEXT("3 / 5")));
	TestEqual(TEXT("the focus card is the next step"), PBNotebookTests::NextStep(*PartialSteps), 1);
	TestTrue(TEXT("not finished: the section is still to do"), PartialSteps->Status == ENotebookState::Todo);

	Snapshot.bFocusCardSeen = true;
	const FNotebookData FocusRead = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
	TestEqual(TEXT("the furniture is the next step"), PBNotebookTests::NextStep(*PBNotebookTests::StepsOf(FocusRead)), 2);

	Snapshot.Salvage[0].bDelivered = true;
	const FNotebookData Done = MissionNotebook::Build(Contract, Snapshot, FScoringParams());
	const FNotebookSection* DoneSteps = PBNotebookTests::StepsOf(Done);

	TestEqual(TEXT("count when all done"), DoneSteps->Count, FString(TEXT("5 / 5")));
	TestEqual(TEXT("no step is pointed at"), PBNotebookTests::NextStep(*DoneSteps), INDEX_NONE);
	TestTrue(TEXT("the section is Ok"), DoneSteps->Status == ENotebookState::Ok);

	return true;
}

// The furniture step follows the piece: a destroyed piece cannot be handed back any more (the line reads lost and the pointer moves on to
// the next step), a piece in the hands is on its way (the line reads carried and is still the next step). With no furniture to hand back
// there is no such line: four steps, counted out of 4.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookInitiationFurnitureTest, "PlotBuilder.Contracts.Notebook.InitiationFurniture", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookInitiationFurnitureTest::RunTest(const FString& Parameters)
{
	const FContractDefinition Contract = PBNotebookTests::MakeInitiation();

	// The first two steps done, so the furniture is the first one left.
	FMissionSnapshot Base = PBNotebookTests::MakeInitiationSnapshot();
	Base.bPartitionHit = true;
	Base.bFocusCardSeen = true;

	FMissionSnapshot Carried = Base;
	Carried.Salvage[0].bCarried = true;
	const FNotebookData CarriedData = MissionNotebook::Build(Contract, Carried, FScoringParams());
	const FNotebookSection* CarriedSteps = PBNotebookTests::StepsOf(CarriedData);

	if (TestNotNull(TEXT("carried: steps"), CarriedSteps))
	{
		TestTrue(TEXT("carried: the line reads carried"), CarriedSteps->Lines[2].Status == ENotebookState::Carried);
		TestEqual(TEXT("carried: the state"), CarriedSteps->Lines[2].State, FString(TEXT("In your hands")));
		TestEqual(TEXT("carried: still the next step"), PBNotebookTests::NextStep(*CarriedSteps), 2);
	}

	FMissionSnapshot Lost = Base;
	Lost.Salvage[0].bDestroyed = true;
	const FNotebookData LostData = MissionNotebook::Build(Contract, Lost, FScoringParams());
	const FNotebookSection* LostSteps = PBNotebookTests::StepsOf(LostData);

	if (TestNotNull(TEXT("lost: steps"), LostSteps))
	{
		TestTrue(TEXT("lost: the line reads lost"), LostSteps->Lines[2].Status == ENotebookState::Lost);
		TestEqual(TEXT("lost: the pointer skips it and goes to the wall"), PBNotebookTests::NextStep(*LostSteps), 3);
		TestEqual(TEXT("lost: it does not count as done"), LostSteps->Count, FString(TEXT("2 / 5")));
	}

	// No furniture: the same steps without that line, out of 4.
	FMissionSnapshot Bare = PBNotebookTests::MakeFinishedHouse();
	const FNotebookData BareData = MissionNotebook::Build(Contract, Bare, FScoringParams());
	const FNotebookSection* BareSteps = PBNotebookTests::StepsOf(BareData);

	if (TestNotNull(TEXT("bare: steps"), BareSteps) && TestEqual(TEXT("bare: four steps"), BareSteps->Lines.Num(), 4))
	{
		TestEqual(TEXT("bare: count"), BareSteps->Count, FString(TEXT("0 / 4")));

		for (const FNotebookLine& Line : BareSteps->Lines)
		{
			TestFalse(TEXT("bare: no furniture line"), Line.Name.Contains(TEXT("furniture")));
		}

		Bare.bPartitionHit = true;
		Bare.bFocusCardSeen = true;
		Bare.bBearingWallDown = true;
		Bare.bLeftByTruck = true;
		const FNotebookData AllBare = MissionNotebook::Build(Contract, Bare, FScoringParams());
		TestEqual(TEXT("bare: all four done"), PBNotebookTests::StepsOf(AllBare)->Count, FString(TEXT("4 / 4")));
	}

	return true;
}

// The steps never decide whether the job is done: the same snapshot gives the same completion, the same pending furniture and the same
// bJobComplete with or without them, for a finished house and for one that is not.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBNotebookInitiationJobTest, "PlotBuilder.Contracts.Notebook.InitiationKeepsTheJob", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBNotebookInitiationJobTest::RunTest(const FString& Parameters)
{
	FMissionSnapshot Finished = PBNotebookTests::MakeInitiationSnapshot();
	FMissionSnapshot Unfinished = PBNotebookTests::MakeInitiationSnapshot();
	Unfinished.TargetDestroyedWeight = 800;

	// The finished house still has its piece to hand back: not complete. Hand it back and it is.
	for (const FMissionSnapshot* Snapshot : {&Finished, &Unfinished})
	{
		const FNotebookData Plain = MissionNotebook::Build(FContractDefinition(), *Snapshot, FScoringParams());
		const FNotebookData Steps = MissionNotebook::Build(PBNotebookTests::MakeInitiation(), *Snapshot, FScoringParams());

		TestEqual(TEXT("same job state"), Steps.bJobComplete, Plain.bJobComplete);
		TestEqual(TEXT("same pending furniture"), Steps.PendingFurniture, Plain.PendingFurniture);
		TestNearlyEqual(TEXT("same completion"), Steps.Completion, Plain.Completion, 0.0001f);
	}

	FMissionSnapshot Delivered = Finished;
	Delivered.Salvage[0].bDelivered = true;

	// All the steps ticked or none: the job state is the same.
	FMissionSnapshot AllSteps = Delivered;
	AllSteps.bPartitionHit = true;
	AllSteps.bFocusCardSeen = true;
	AllSteps.bBearingWallDown = true;
	AllSteps.bLeftByTruck = true;

	const FNotebookData NoSteps = MissionNotebook::Build(PBNotebookTests::MakeInitiation(), Delivered, FScoringParams());
	const FNotebookData WithSteps = MissionNotebook::Build(PBNotebookTests::MakeInitiation(), AllSteps, FScoringParams());

	TestTrue(TEXT("a delivered piece and a finished house: complete"), NoSteps.bJobComplete);
	TestEqual(TEXT("ticking every step changes nothing"), WithSteps.bJobComplete, NoSteps.bJobComplete);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
