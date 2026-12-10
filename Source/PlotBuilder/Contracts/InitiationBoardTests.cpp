#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Contracts/ContractPool.h"

/**
 *  The board of a new game: one offer, the initiation, until it has been settled. Built from a pool made by hand (no archetype asset, no
 *  editor data). Run from the editor: Automation RunTests PlotBuilder.Contracts.Initiation
 */
namespace PBInitiationTests
{
	/** A tier-Tier kind with explicit ranges and no archetype, as the pool tests make them. */
	FContractTemplate MakeKind(int32 Tier, float Weight)
	{
		FContractTemplate Template;
		Template.Id = FName(*FString::Printf(TEXT("Kind%d"), Tier));
		Template.Tier = Tier;
		Template.Weight = Weight;
		Template.MinFootprintCells = FIntPoint(5, 5);
		Template.MaxFootprintCells = FIntPoint(5, 5);
		Template.MinFloors = 1;
		Template.MaxFloors = 1;
		return Template;
	}

	/**
	 *  A pool with three kinds at tier 0 (weights 1, 2 and 3) and an initiation contract that is filled in, with two mistakes on purpose:
	 *  the data says it is not an initiation and asks for tier 2. The offer must come out right anyway.
	 */
	UContractPool* MakePool(bool bWithInitiation)
	{
		UContractPool* Pool = NewObject<UContractPool>(GetTransientPackage());
		Pool->Templates = {MakeKind(0, 1.f), MakeKind(0, 2.f), MakeKind(0, 3.f)};

		if (bWithInitiation)
		{
			Pool->InitiationContract.ClientId = FName(TEXT("Mentor"));
			Pool->InitiationContract.ArchetypeId = FName(TEXT("Bungalow"));
			Pool->InitiationContract.Seed = 4242;
			Pool->InitiationContract.FootprintCells = FIntPoint(4, 3);
			Pool->InitiationContract.Floors = 1;
			Pool->InitiationContract.BasePayout = 800;
			Pool->InitiationContract.bInitiation = false;
			Pool->InitiationContract.ReputationRequired = 2;
		}

		return Pool;
	}
}

// A new game with an initiation contract in the pool: the board is that one contract and nothing else, and the contract is the fixed one
// (same seed, same pay). The draw is not made, so the stream stays where it was: the first normal board after the initiation is the one the
// stream would have given anyway.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBInitiationOneOfferTest, "PlotBuilder.Contracts.Initiation.OneOffer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBInitiationOneOfferTest::RunTest(const FString& Parameters)
{
	const UContractPool* Pool = PBInitiationTests::MakePool(true);

	TestTrue(TEXT("the pool has an initiation contract"), Pool->HasInitiationContract());

	FRandomStream Stream(7);
	const TArray<FContractDefinition> Board = Pool->DrawBoard(false, 3, Stream);

	TestEqual(TEXT("one offer before the initiation is done"), Board.Num(), 1);

	if (Board.Num() == 1)
	{
		TestTrue(TEXT("it is the initiation"), Board[0].bInitiation);
		TestEqual(TEXT("fixed seed"), Board[0].Seed, 4242);
		TestEqual(TEXT("fixed pay"), Board[0].BasePayout, 800);
		TestEqual(TEXT("fixed archetype"), Board[0].ArchetypeId, FName(TEXT("Bungalow")));
		TestEqual(TEXT("fixed client"), Board[0].ClientId, FName(TEXT("Mentor")));
		TestTrue(TEXT("fixed footprint"), Board[0].FootprintCells == FIntPoint(4, 3));
	}

	// The tier of the board does not matter for it: a player at tier 0 sees it.
	FRandomStream LowStream(7);
	TestEqual(TEXT("still one offer at tier 0"), Pool->DrawBoard(false, 3, LowStream, 0).Num(), 1);

	// The stream was not used.
	TestEqual(TEXT("the stream is left alone"), Stream.GetCurrentSeed(), 7);

	return true;
}

// Once the initiation is done the board is the normal one: three offers, none of them the initiation, the same as DrawOffers on the same stream.
// The tier filter still applies to them.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBInitiationAfterTest, "PlotBuilder.Contracts.Initiation.AfterwardsNormalBoard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBInitiationAfterTest::RunTest(const FString& Parameters)
{
	const UContractPool* Pool = PBInitiationTests::MakePool(true);

	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		FRandomStream BoardStream(Seed);
		FRandomStream PlainStream(Seed);
		const TArray<FContractDefinition> Board = Pool->DrawBoard(true, 3, BoardStream);
		const TArray<FContractDefinition> Plain = Pool->DrawOffers(3, PlainStream);

		TestEqual(TEXT("three offers once done"), Board.Num(), 3);
		TestEqual(TEXT("same number as DrawOffers"), Board.Num(), Plain.Num());

		for (int32 Index = 0; Index < FMath::Min(Board.Num(), Plain.Num()); ++Index)
		{
			TestFalse(TEXT("none of them is the initiation"), Board[Index].bInitiation);
			TestEqual(TEXT("same house seed as DrawOffers"), Board[Index].Seed, Plain[Index].Seed);
		}

		TestEqual(TEXT("same stream position as DrawOffers"), BoardStream.GetCurrentSeed(), PlainStream.GetCurrentSeed());
	}

	// A kind above the tier is still left out after the initiation: kinds at tier 0 and 1, a board at tier 0.
	UContractPool* Tiered = NewObject<UContractPool>(GetTransientPackage());
	Tiered->Templates = {PBInitiationTests::MakeKind(0, 1.f), PBInitiationTests::MakeKind(1, 1.f)};
	Tiered->InitiationContract = Pool->InitiationContract;

	FRandomStream TierStream(5);

	for (const FContractDefinition& Offer : Tiered->DrawBoard(true, 3, TierStream, 0))
	{
		TestTrue(TEXT("no kind above the tier after the initiation"), Offer.ReputationRequired <= 0);
	}

	return true;
}

// A pool with no initiation contract keeps its normal board, done or not: absent beats a contract that cannot be played. Two ways to be
// absent: nothing written, or written without a pay. An archetype with no pay, or a pay with no archetype, is not playable either.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBInitiationAbsentTest, "PlotBuilder.Contracts.Initiation.NoDefinition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBInitiationAbsentTest::RunTest(const FString& Parameters)
{
	const UContractPool* Empty = PBInitiationTests::MakePool(false);

	TestFalse(TEXT("nothing written: no initiation"), Empty->HasInitiationContract());

	FRandomStream BoardStream(3);
	FRandomStream PlainStream(3);
	const TArray<FContractDefinition> Board = Empty->DrawBoard(false, 3, BoardStream);
	const TArray<FContractDefinition> Plain = Empty->DrawOffers(3, PlainStream);

	TestEqual(TEXT("not done, no definition: three offers"), Board.Num(), 3);

	for (int32 Index = 0; Index < FMath::Min(Board.Num(), Plain.Num()); ++Index)
	{
		TestFalse(TEXT("a normal offer"), Board[Index].bInitiation);
		TestEqual(TEXT("the same as DrawOffers"), Board[Index].Seed, Plain[Index].Seed);
	}

	UContractPool* NoPay = PBInitiationTests::MakePool(true);
	NoPay->InitiationContract.BasePayout = 0;
	TestFalse(TEXT("an archetype and no pay: no initiation"), NoPay->HasInitiationContract());

	UContractPool* NoArchetype = PBInitiationTests::MakePool(true);
	NoArchetype->InitiationContract.ArchetypeId = NAME_None;
	TestFalse(TEXT("a pay and no archetype: no initiation"), NoArchetype->HasInitiationContract());

	FRandomStream NoPayStream(3);
	TestEqual(TEXT("an unplayable definition keeps the normal board"), NoPay->DrawBoard(false, 3, NoPayStream).Num(), 3);

	return true;
}

// The offer is the data with two fields forced: bInitiation true and tier 0, whatever the data says (the test pool says false and 2).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPBInitiationForcedTest, "PlotBuilder.Contracts.Initiation.ForcedFields", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPBInitiationForcedTest::RunTest(const FString& Parameters)
{
	const UContractPool* Pool = PBInitiationTests::MakePool(true);

	TestFalse(TEXT("the data says it is not an initiation"), Pool->InitiationContract.bInitiation);
	TestEqual(TEXT("the data asks for tier 2"), Pool->InitiationContract.ReputationRequired, 2);

	const FContractDefinition Offer = Pool->MakeInitiationOffer();

	TestTrue(TEXT("the offer is the initiation"), Offer.bInitiation);
	TestEqual(TEXT("the offer is open to tier 0"), Offer.ReputationRequired, 0);
	TestEqual(TEXT("the seed is the data's"), Offer.Seed, 4242);
	TestEqual(TEXT("the pay is the data's"), Offer.BasePayout, 800);

	// Making the offer does not change the asset.
	TestFalse(TEXT("the data is untouched"), Pool->InitiationContract.bInitiation);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
