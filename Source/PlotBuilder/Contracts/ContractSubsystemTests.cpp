#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Contracts/ClientRow.h"
#include "Contracts/ContractPool.h"
#include "Contracts/ContractSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Progress/ReputationRules.h"

/**
 *  How a finished mission is paid and handed to the hub, on a contract subsystem made by hand (no game instance, no level).
 *  The subsystem only says how much is due; the caller adds it to the money. Run from the editor:
 *  Automation RunTests PlotBuilder.Contracts.Subsystem
 */
namespace PBSubsystemTests
{
	/** A subsystem with nothing in it. It can only live under a game instance (its ClassWithin), so one is made to hold it. */
	UContractSubsystem* MakeBareSubsystem()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>(GetTransientPackage());
		return NewObject<UContractSubsystem>(GameInstance);
	}

	/** A subsystem with a board of one kind of offer (a 5 x 5 total demolition), ready to accept offer 0. */
	UContractSubsystem* MakeSubsystemWithBoard()
	{
		UContractPool* Pool = NewObject<UContractPool>(GetTransientPackage());

		// A pool with no rules asset logs a warning once: the tests give it one, as the real pool has.
		Pool->ReputationRules = NewObject<UReputationRules>(GetTransientPackage());

		FContractTemplate& Template = Pool->Templates.AddDefaulted_GetRef();
		Template.Id = FName(TEXT("Test"));
		Template.Weight = 1.f;
		Template.MinFootprintCells = FIntPoint(5, 5);
		Template.MaxFootprintCells = FIntPoint(5, 5);
		Template.MinFloors = 1;
		Template.MaxFloors = 1;

		UContractSubsystem* Contracts = MakeBareSubsystem();
		Contracts->SetPool(Pool);
		Contracts->RefreshOffers(1);
		return Contracts;
	}

	/** A report worth Payout. The subsystem reads nothing else from it. */
	FDebriefResult MakeReport(int32 Payout)
	{
		FDebriefResult Report;
		Report.Payout = Payout;
		return Report;
	}
}

// A contract the player took is paid once: the first completion says 274 is due, the second says nothing is, because the contract is closed.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemPaidOnceTest, "PlotBuilder.Contracts.Subsystem.PaidOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemPaidOnceTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeSubsystemWithBoard();

	if (!TestTrue(TEXT("offer taken"), Contracts->AcceptOffer(0)))
	{
		return false;
	}

	TestTrue(TEXT("contract is active"), Contracts->HasActiveContract());

	const FDebriefResult Report = PBSubsystemTests::MakeReport(274);

	TestEqual(TEXT("first completion: the payout is due"), Contracts->CompleteActiveContract(Report), 274);
	TestEqual(TEXT("and remembered as paid, for the debrief"), Contracts->GetLastPaid(), 274);
	TestFalse(TEXT("contract is closed"), Contracts->HasActiveContract());
	TestEqual(TEXT("second completion: nothing is due"), Contracts->CompleteActiveContract(Report), 0);

	return true;
}

// No contract (a mission started from travel options): the report is kept for the debrief, but there is no client to pay.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemNoContractTest, "PlotBuilder.Contracts.Subsystem.NoContractNoPay", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemNoContractTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeSubsystemWithBoard();

	TestFalse(TEXT("no contract taken"), Contracts->HasActiveContract());
	TestEqual(TEXT("nothing is due"), Contracts->CompleteActiveContract(PBSubsystemTests::MakeReport(500)), 0);
	TestEqual(TEXT("nothing was paid"), Contracts->GetLastPaid(), 0);
	TestTrue(TEXT("the report is kept"), Contracts->HasLastResult());
	TestEqual(TEXT("the report is the one given"), Contracts->GetLastResult().Payout, 500);
	TestTrue(TEXT("and not shown yet"), Contracts->HasUnseenResult());

	return true;
}

// The hub shows the report once: the first read hands it out, the next ones say it was shown, a new mission makes a new one to show.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemShownOnceTest, "PlotBuilder.Contracts.Subsystem.ReportShownOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemShownOnceTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeSubsystemWithBoard();

	FDebriefResult Shown;
	TestFalse(TEXT("nothing to show before a mission ends"), Contracts->ConsumeUnseenResult(Shown));

	Contracts->AcceptOffer(0);
	Contracts->CompleteActiveContract(PBSubsystemTests::MakeReport(274));

	TestTrue(TEXT("first read hands the report out"), Contracts->ConsumeUnseenResult(Shown));
	TestEqual(TEXT("it is the right report"), Shown.Payout, 274);
	TestFalse(TEXT("second read: already shown"), Contracts->ConsumeUnseenResult(Shown));
	TestTrue(TEXT("the report is still there for the console"), Contracts->HasLastResult());
	TestEqual(TEXT("still the same"), Contracts->GetLastResult().Payout, 274);

	Contracts->RefreshOffers(2);
	Contracts->AcceptOffer(0);
	Contracts->CompleteActiveContract(PBSubsystemTests::MakeReport(90));

	TestTrue(TEXT("a new mission, a new report to show"), Contracts->ConsumeUnseenResult(Shown));
	TestEqual(TEXT("the new one"), Shown.Payout, 90);

	return true;
}

// The notebook as the mission ended goes with the report, for the debrief to list next to it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemNotebookKeptTest, "PlotBuilder.Contracts.Subsystem.NotebookKeptWithReport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemNotebookKeptTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeSubsystemWithBoard();
	Contracts->AcceptOffer(0);

	FNotebookData Notebook;
	Notebook.Completion = 0.8f;
	Notebook.Sections.AddDefaulted();

	Contracts->CompleteActiveContract(PBSubsystemTests::MakeReport(274), Notebook);

	TestNearlyEqual(TEXT("completion kept"), Contracts->GetLastNotebook().Completion, 0.8f, 0.001f);
	TestEqual(TEXT("sections kept"), Contracts->GetLastNotebook().Sections.Num(), 1);

	// Completing without a notebook (a debug trip) leaves an empty one, not the previous mission's.
	Contracts->CompleteActiveContract(PBSubsystemTests::MakeReport(10));
	TestEqual(TEXT("replaced by an empty one"), Contracts->GetLastNotebook().Sections.Num(), 0);

	return true;
}

// A client id finds its row in the pool's table; an unknown id, or a pool with no table, finds nothing and the screens fall back to the id.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemClientLookupTest, "PlotBuilder.Contracts.Subsystem.ClientLookup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemClientLookupTest::RunTest(const FString& Parameters)
{
	UContractPool* Pool = NewObject<UContractPool>(GetTransientPackage());
	TestNull(TEXT("no table, no row"), Pool->FindClient(FName(TEXT("Brandt"))));

	FClientRow Row;
	Row.DisplayName = FText::FromString(TEXT("Brandt & Sons"));
	Row.Role = FText::FromString(TEXT("Developer"));

	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
	Table->RowStruct = FClientRow::StaticStruct();
	Table->AddRow(FName(TEXT("Brandt")), Row);
	Pool->ClientTable = Table;

	const FClientRow* Found = Pool->FindClient(FName(TEXT("Brandt")));

	if (TestNotNull(TEXT("the row is found"), Found))
	{
		TestEqual(TEXT("name"), Found->DisplayName.ToString(), FString(TEXT("Brandt & Sons")));
		TestEqual(TEXT("role"), Found->Role.ToString(), FString(TEXT("Developer")));
		TestTrue(TEXT("no portrait by default"), Found->Portrait.IsNull());
	}

	TestNull(TEXT("unknown id"), Pool->FindClient(FName(TEXT("Nobody"))));

	UContractSubsystem* Contracts = PBSubsystemTests::MakeBareSubsystem();
	TestNull(TEXT("subsystem without a pool"), Contracts->FindClient(FName(TEXT("Brandt"))));

	Contracts->SetPool(Pool);
	TestNotNull(TEXT("subsystem with the pool"), Contracts->FindClient(FName(TEXT("Brandt"))));

	return true;
}

// The board's tier is the one of the reputation, unless pb.SetTier forces it. A subsystem built by hand has no progress under it, so its reputation
// is 0 and its tier 0. Forcing 2 wins, and -1 lifts it. The board redraws when the tier is no longer the one it was drawn for, and only then:
// the first Ensure finds it fresh, forcing 2 makes the next one draw, forcing 2 again changes nothing, lifting the forcing draws once more.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemTierTest, "PlotBuilder.Contracts.Subsystem.TierFollowsReputation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemTierTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeSubsystemWithBoard();

	int32 Draws = 0;
	Contracts->OnOffersChanged.AddLambda([&Draws]() { ++Draws; });

	TestNearlyEqual(TEXT("no progress, no reputation"), Contracts->GetReputation(), 0.f, 0.001f);
	TestEqual(TEXT("so tier 0"), Contracts->GetPlayerTier(), 0);
	TestFalse(TEXT("nothing is forced"), Contracts->HasTierOverride());

	Contracts->EnsureFreshOffers();
	TestEqual(TEXT("the board drawn by the helper is fresh"), Draws, 0);

	Contracts->SetPlayerTier(2);
	TestEqual(TEXT("forced to 2"), Contracts->GetPlayerTier(), 2);
	TestTrue(TEXT("and said so"), Contracts->HasTierOverride());

	Contracts->EnsureFreshOffers();
	TestEqual(TEXT("a new tier, a new draw"), Draws, 1);

	Contracts->SetPlayerTier(2);
	Contracts->EnsureFreshOffers();
	TestEqual(TEXT("the same tier again, no draw"), Draws, 1);

	Contracts->SetPlayerTier(-1);
	TestEqual(TEXT("lifted, back to the reputation"), Contracts->GetPlayerTier(), 0);
	TestFalse(TEXT("no longer forced"), Contracts->HasTierOverride());

	Contracts->EnsureFreshOffers();
	TestEqual(TEXT("back to tier 0, a draw"), Draws, 2);

	return true;
}

// The rules come from the pool, or fall back to the defaults written in the class when there is no pool or the pool has none: never null.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBSubsystemRulesTest, "PlotBuilder.Contracts.Subsystem.ReputationRulesFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBSubsystemRulesTest::RunTest(const FString& Parameters)
{
	UContractSubsystem* Contracts = PBSubsystemTests::MakeBareSubsystem();
	TestTrue(TEXT("no pool: the defaults"), Contracts->GetReputationRules() == GetDefault<UReputationRules>());

	UContractPool* Pool = NewObject<UContractPool>(GetTransientPackage());
	UReputationRules* Own = NewObject<UReputationRules>(GetTransientPackage());
	Pool->ReputationRules = Own;
	Contracts->SetPool(Pool);

	TestTrue(TEXT("the pool's own rules"), Contracts->GetReputationRules() == Own);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
