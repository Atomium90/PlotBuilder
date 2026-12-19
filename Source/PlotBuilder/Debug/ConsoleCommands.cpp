#include "HAL/IConsoleManager.h"
#include "Debug/DebugDisplay.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "PlotBuilder.h"
#include "Buildables/BuildablePiece.h"
#include "Contracts/ContractPool.h"
#include "Contracts/ContractSubsystem.h"
#include "Contracts/MissionDirector.h"
#include "Contracts/MissionResultSubsystem.h"
#include "Controls/ControlsSubsystem.h"
#include "Controls/SettingsSubsystem.h"
#include "Destruction/CrushDetectionComponent.h"
#include "Destruction/DamageLogSubsystem.h"
#include "Destruction/Damageable.h"
#include "Destruction/DemolitionTypes.h"
#include "Environment/DropZone.h"
#include "Environment/MissionGround.h"
#include "Environment/ProtectedZone.h"
#include "Flow/GameFlowSubsystem.h"
#include "Home/HomeDirector.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "Progress/ProgressSubsystem.h"
#include "Progress/ReputationRules.h"
#include "Progress/ReputationView.h"
#include "Props/PhysicsProp.h"
#include "Title/TitleDirector.h"
#include "UI/GameHUDWidget.h"
#include "Player/PlayerCharacter.h"
#include "Interaction/HotbarComponent.h"
#include "Interaction/ToolbeltComponent.h"
#include "Destruction/DemolitionTool.h"
#include "Generation/HouseGenerator.h"

// GDD §18.8's pb.* console commands - thin wrappers on debug code that already exists on
// APlayerCharacter (DebugShowStability, DebugDamageFocus), plus the two small additions below
// (ADemolitionTool::bShowHPDebug, UHotbarComponent::SetMoney). Exec UFUNCTIONs can't produce a
// dotted command name, so these register for real via IConsoleManager instead.
//
// Everything these commands show goes through the master switch (Debug/DebugDisplay.h): pb.Debug 0 hides it all, for a
// demo, and pb.Debug 1 brings it back. A command's own text answer is hidden too, the log still has it.
//
// Tools are bought at the PC and kept in the Progress save: pb.GiveAllTools and pb.Charges stand in for the purchase.

namespace
{
	APlayerCharacter* GetDebugPlayerCharacter(UWorld* World)
	{
		return World ? Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)) : nullptr;
	}

	bool ParseBoolArg(const TArray<FString>& Args)
	{
		return Args.Num() == 0 || Args[0] != TEXT("0");
	}
}

static FAutoConsoleCommandWithWorldAndArgs PbShowStabilityCommand(
	TEXT("pb.ShowStability"),
	TEXT("pb.ShowStability 0|1 - toggles the plot's stability heat-map."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			Character->DebugShowStability(ParseBoolArg(Args));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowHPCommand(
	TEXT("pb.ShowHP"),
	TEXT("pb.ShowHP 0|1 - toggles the on-screen 'HP left' print every tool hit makes."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* /*World*/)
	{
		ADemolitionTool::bShowHPDebug = ParseBoolArg(Args);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbMoneyCommand(
	TEXT("pb.Money"),
	TEXT("pb.Money <n> - sets the local player's money directly, bypassing bInfiniteMoney."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() == 0)
		{
			return;
		}

		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			if (UHotbarComponent* Hotbar = Character->GetHotbarComponent())
			{
				Hotbar->SetMoney(FCString::Atoi(*Args[0]));
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowProgressCommand(
	TEXT("pb.ShowProgress"),
	TEXT("pb.ShowProgress - prints the saved progress (money, owned tools, parcel) on screen and in the log. It is kept across maps and across sessions in the Progress save slot."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (const UProgressSubsystem* Progress = UProgressSubsystem::Get(World))
		{
			Progress->ShowOnScreen(10.f);
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowProgress: no progress subsystem (no game instance)"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbResetProgressCommand(
	TEXT("pb.ResetProgress"),
	TEXT("pb.ResetProgress - back to a new game: 500 money, the hands and the sledgehammer, no charges, no parcel, no home. Writes the Progress slot and updates the player's hotbar. Run it before a demo."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ResetProgress: no progress subsystem (no game instance)"));
			return;
		}

		Progress->Reset();

		// The hotbar keeps its own copy of the money for the map: bring it back in line.
		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			if (UHotbarComponent* Hotbar = Character->GetHotbarComponent())
			{
				Hotbar->SetMoney(Progress->GetMoney());
			}
		}

		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbNewGameCommand(
	TEXT("pb.NewGame"),
	TEXT("pb.NewGame - what the Game page's \"Start a new game\" does after its two cards: erases the progress (money, tools, parcel, house) and the contract in progress, then opens the warehouse. The settings and the keys stay. Back up Saved/SaveGames first when a real save is at stake."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(World))
		{
			Flow->StartNewGame();
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.NewGame: no game flow subsystem (no game instance)"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbGiveAllToolsCommand(
	TEXT("pb.GiveAllTools"),
	TEXT("pb.GiveAllTools - adds the crowbar and the jackhammer to the owned tools (saved). For a demo or a test of a map where the tools are something to buy."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.GiveAllTools: no progress subsystem (no game instance)"));
			return;
		}

		for (const TCHAR* ToolId : { TEXT("Hands"), TEXT("Sledgehammer"), TEXT("Crowbar"), TEXT("Jackhammer") })
		{
			Progress->GrantTool(FName(ToolId));
		}

		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbResetToolsCommand(
	TEXT("pb.ResetTools"),
	TEXT("pb.ResetTools - takes the tools back to the hands and the sledgehammer and empties the charge stock (saved). Money, parcel and home stay, unlike pb.ResetProgress. To test the purchases again."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ResetTools: no progress subsystem (no game instance)"));
			return;
		}

		Progress->ResetTools();
		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbChargesCommand(
	TEXT("pb.Charges"),
	TEXT("pb.Charges <n> - sets the stock of explosive charges (saved). Where the tools are something to buy, each charge thrown or placed takes one."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress || Args.Num() == 0)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Charges: needs a number and a progress subsystem"));
			return;
		}

		Progress->AddCharges(FMath::Max(FCString::Atoi(*Args[0]), 0) - Progress->GetCharges());
		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSetParcelCommand(
	TEXT("pb.SetParcel"),
	TEXT("pb.SetParcel 0|1 - gives or takes away the parcel, which opens or closes the home's access point in the hub. Stands in for the purchase at the PC."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SetParcel: no progress subsystem (no game instance)"));
			return;
		}

		Progress->SetParcelOwned(ParseBoolArg(Args));
		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSaveHomeCommand(
	TEXT("pb.SaveHome"),
	TEXT("pb.SaveHome - writes the home (pieces, props, inventory) to the Progress slot now, as leaving through a travel point does. Needs an AHomeDirector in the level."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (AHomeDirector* Director = AHomeDirector::Find(World))
		{
			Director->SaveSnapshot();
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SaveHome: no AHomeDirector in this level, it only works in Lvl_Home"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbClearHomeCommand(
	TEXT("pb.ClearHome"),
	TEXT("pb.ClearHome - forgets the saved home: the next visit to Lvl_Home starts on an empty plot. The money, tools and parcel are kept."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UProgressSubsystem* Progress = UProgressSubsystem::Get(World);

		if (!Progress)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ClearHome: no progress subsystem (no game instance)"));
			return;
		}

		Progress->ClearHome();
		Progress->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowCrushCommand(
	TEXT("pb.ShowCrush"),
	TEXT("pb.ShowCrush 0|1 - toggles the on-screen crush gauge: the energy summed over the rolling window against the stun threshold (green, yellow, orange, red when stunned)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (const APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			if (UCrushDetectionComponent* Crush = Character->GetCrushDetectionComponent())
			{
				Crush->SetShowGauge(ParseBoolArg(Args));
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowDamageLogCommand(
	TEXT("pb.ShowDamageLog"),
	TEXT("pb.ShowDamageLog 0|1 - toggles the on-screen log of the last 10 damaging hits (tool, target, material, damage, HP left, state), with the hits of one frame merged per tool and material, and the totals. It records all the time, so turning it on shows what just happened."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UDamageLogSubsystem* DamageLog = World ? World->GetSubsystem<UDamageLogSubsystem>() : nullptr)
		{
			DamageLog->SetShowLog(ParseBoolArg(Args));
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowDamageLog: no damage log in this world"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowCollapseQueueCommand(
	TEXT("pb.ShowCollapseQueue"),
	TEXT("pb.ShowCollapseQueue 0|1 - toggles the on-screen collapse-queue readout."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			Character->DebugShowCollapseQueue(ParseBoolArg(Args));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbDamageAllCommand(
	TEXT("pb.DamageAll"),
	TEXT("pb.DamageAll <n> - applies n damage to the player's current interaction focus."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() == 0)
		{
			return;
		}

		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			Character->DebugDamageFocus(FCString::Atof(*Args[0]));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbCollapseTestCommand(
	TEXT("pb.CollapseTest"),
	TEXT("pb.CollapseTest - applies lethal damage to the player's current interaction focus."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (APlayerCharacter* Character = GetDebugPlayerCharacter(World))
		{
			Character->DebugDamageFocus(99999.f);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbGenerateHouseCommand(
	TEXT("pb.GenerateHouse"),
	TEXT("pb.GenerateHouse <seed> [forcedFailures] [keepUnstable] - clears, then rebuilds the level's AHouseGenerator house from the seed (default 1), re-rolling an invalid layout up to the fallback seed. Same seed, same house. forcedFailures (default 0) declares that many attempts failed, to test the re-roll: with 5 attempts, 2 = built on the 3rd try, 5 = fallback seed, 6 = nothing built. keepUnstable (default 0) = 1 leaves a rejected house in the world, without re-rolling, to inspect it."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}

		const int32 Seed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
		const int32 ForcedFailures = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0;
		const bool bKeepUnstable = Args.Num() > 2 && FCString::Atoi(*Args[2]) != 0;

		for (TActorIterator<AHouseGenerator> It(World); It; ++It)
		{
			// Always overwritten, so a forced-failure count or the keep flag never lingers into the next call.
			It->DebugForcedFailures = ForcedFailures;
			It->bKeepUnstableHouse = bKeepUnstable;
			It->GenerateValid(Seed);
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.GenerateHouse: no AHouseGenerator in the level"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSpawnHouseCommand(
	TEXT("pb.SpawnHouse"),
	TEXT("pb.SpawnHouse <archetype> [seed] [floors] - switches the level's AHouseGenerator to the first of its KnownArchetypes whose asset name contains <archetype> (any case), then builds a house from the seed (default 1) like pb.GenerateHouse. The archetype stays selected, so pb.TestHouses and pb.GenerateHouse then use it. floors (for an archetype with a floor range, the apartment block): a number forces the storey count, random lets the seed draw it, default (or nothing) uses the archetype's. It stays set for the next pb.GenerateHouse and pb.TestHouses."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}

		if (Args.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SpawnHouse: usage pb.SpawnHouse <archetype> [seed] [floors], e.g. pb.SpawnHouse bungalow 3 or pb.SpawnHouse apartment 3 8"));
			return;
		}

		const int32 Seed = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;

		for (TActorIterator<AHouseGenerator> It(World); It; ++It)
		{
			if (It->SelectArchetype(Args[0]))
			{
				// Same reset as pb.GenerateHouse: a debug setting left from an earlier call never leaks into this one.
				It->DebugForcedFailures = 0;
				It->bKeepUnstableHouse = false;

				// Floors are set on every call (no argument = the archetype's default), so an earlier call's value never leaks into this one.
				if (!It->SetFloorsFromText(Args.Num() > 2 ? Args[2] : TEXT("default")))
				{
					UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SpawnHouse: floors '%s' is not a number, 'random' or 'default', the archetype's default is used"), *Args[2]);
					It->SetFloorsFromText(TEXT("default"));
				}

				It->GenerateValid(Seed);
			}

			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SpawnHouse: no AHouseGenerator in the level"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbBindContractCommand(
	TEXT("pb.BindContract"),
	TEXT("pb.BindContract <total|partial|renovation> [fromLevel] [salvage] [keepRoom] - recomputes the target and must-stay sets of the current house for that contract type and prints them (counts and weights by piece class, props apart). fromLevel is the first storey a partial demolition removes (default: rolled from the seed). salvage is how many pieces of furniture the client wants back (default 0): they are drawn from the props and listed apart, in neither set. keepRoom (Bathroom, Kitchen, LivingRoom, Bedroom or Office) keeps one room of that type standing: its walls, floor and ceiling join the must-stay set, whatever the type. Needs the level's AMissionDirector. After pb.GenerateHouse or pb.SpawnHouse, run it again: the sets still describe the house that was cleared."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AMissionDirector* Director = World ? AMissionDirector::Find(World) : nullptr;

		if (!Director)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.BindContract: no AMissionDirector in the level"));
			return;
		}

		EContractType Type = EContractType::TotalDemolition;

		if (Args.IsEmpty() || !AMissionDirector::ParseType(Args[0], Type))
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.BindContract: usage pb.BindContract <total|partial|renovation> [fromLevel] [salvage] [keepRoom]"));
			return;
		}

		Director->Rebind(Type, Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0, Args.Num() > 2 ? FMath::Max(0, FCString::Atoi(*Args[2])) : 0, Args.Num() > 3 ? FName(*Args[3]) : NAME_None);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowTargetsCommand(
	TEXT("pb.ShowTargets"),
	TEXT("pb.ShowTargets 0|1 - draws a box on every piece and prop of the house: green = to destroy, blue = must stay, for the contract bound last. Needs the level's AMissionDirector."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AMissionDirector* Director = World ? AMissionDirector::Find(World) : nullptr)
		{
			Director->SetShowTargets(ParseBoolArg(Args));
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowTargets: no AMissionDirector in the level"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSetSeedCommand(
	TEXT("pb.SetSeed"),
	TEXT("pb.SetSeed <n> - the seed every mission started from now on builds its house from, whatever the travel options say (-1 clears it). If the level has a mission director, the house is rebuilt from it right away. Without an argument, prints the current one."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.SetSeed: current override %d (-1 = none)"), AMissionDirector::DebugSeed);
			return;
		}

		AMissionDirector::DebugSeed = FCString::Atoi(*Args[0]);
		UE_LOG(LogPlotBuilder, Log, TEXT("pb.SetSeed: override %d (-1 = none), used by every mission that starts from now on"), AMissionDirector::DebugSeed);

		if (AMissionDirector* Director = World ? AMissionDirector::Find(World) : nullptr)
		{
			Director->StartMission();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbRefreshOffersCommand(
	TEXT("pb.RefreshOffers"),
	TEXT("pb.RefreshOffers [seed] - throws the contract board away and draws three new offers from the pool, then prints them. With a seed (0 or more) the same seed gives the same three offers again, for tests. Needs a ContractPool on the hub or mission director of a level that ran in this session."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Contracts)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.RefreshOffers: no contract subsystem (no game instance)"));
			return;
		}

		Contracts->RefreshOffers(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : -1);
		Contracts->ShowOnScreen(30.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSetTierCommand(
	TEXT("pb.SetTier"),
	TEXT("pb.SetTier [n] - forces the tier (0 or more) the contract board is drawn for, whatever the reputation says: a kind of contract whose Tier is above it is not offered. -1 lifts the forcing and the board follows the reputation again (pb.Reputation). Draws a new board right away and prints it. Without an argument, prints the current tier. Not saved: the forcing is gone when the game restarts."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Contracts)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.SetTier: no contract subsystem (no game instance)"));
			return;
		}

		if (Args.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.SetTier: the board is drawn for tier %d (%s)"), Contracts->GetPlayerTier(), Contracts->HasTierOverride() ? TEXT("forced") : TEXT("from the reputation"));
			return;
		}

		Contracts->SetPlayerTier(FCString::Atoi(*Args[0]));
		Contracts->RefreshOffers();
		Contracts->ShowOnScreen(30.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbReputationCommand(
	TEXT("pb.Reputation"),
	TEXT("pb.Reputation [n] - prints the reputation and the chip the debrief and the PC show (tier, points to the next one). With n (0 or more) it sets the real number, saved, and the board is drawn again if its tier changed. It can fall under a tier threshold: the floor only holds for the changes a mission makes. pb.SetTier forces the board's tier without touching the reputation."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UProgressSubsystem* Progress = World ? UProgressSubsystem::Get(World) : nullptr;
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Progress || !Contracts)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Reputation: no progress or contract subsystem (no game instance)"));
			return;
		}

		if (!Args.IsEmpty())
		{
			Progress->SetReputation(FCString::Atof(*Args[0]));
			Contracts->EnsureFreshOffers();
		}

		// The same view the debrief line and the chip of the PC show: what is printed here is what the player will read.
		const FReputationView View = ReputationView::Build(*Contracts->GetReputationRules(), Progress->GetReputation());
		const FString ExactText = View.bHasNextTier ? FString::Printf(TEXT(" (%.1f to go)"), View.NextThreshold - View.Reputation) : FString();
		const FString ForcedText = Contracts->HasTierOverride() ? FString::Printf(TEXT(" | board forced to tier %d"), Contracts->GetPlayerTier()) : FString();

		const FString Text = FString::Printf(TEXT("Reputation %.1f | %s%s%s"), View.Reputation, *View.ChipText, *ExactText, *ForcedText);

		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);
		PBDebug::Message(UProgressSubsystem::ReputationMessageKey, 15.f, FColor::Cyan, Text);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbMilestonesCommand(
	TEXT("pb.Milestones"),
	TEXT("pb.Milestones [0|<id>] - prints the career milestones: how many are reached, the next one and the reached ids. With 0 the kept ones are forgotten (the tier ones follow the reputation: use pb.Reputation). With an id (FirstContract, FirstTool, PerfectMission, FirstJackhammerJob, ParcelBought, HomeVisited) that milestone is kept. Saved."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UProgressSubsystem* Progress = World ? UProgressSubsystem::Get(World) : nullptr;
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Progress || !Contracts)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Milestones: no progress or contract subsystem (no game instance)"));
			return;
		}

		if (!Args.IsEmpty())
		{
			if (Args[0] == TEXT("0"))
			{
				Progress->ClearMilestones();
			}
			else
			{
				const MilestoneRules::EMilestone Milestone = MilestoneRules::FromId(FName(*Args[0]));

				if (Milestone == MilestoneRules::EMilestone::Count || MilestoneRules::IsFromTier(Milestone))
				{
					UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Milestones: '%s' is not a milestone that can be kept (the tier ones follow the reputation)."), *Args[0]);
				}
				else
				{
					Progress->GrantMilestone(Milestone);
				}
			}
		}

		const FString Text = MilestoneRules::Describe(MilestoneRules::Build(Progress->GetMilestones(), Contracts->GetPlayerTier()));

		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);
		PBDebug::Message(UProgressSubsystem::MilestonesMessageKey, 15.f, FColor::Cyan, Text);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbInitiationCommand(
	TEXT("pb.Initiation"),
	TEXT("pb.Initiation [0|1] - prints whether the initiation contract is done. With 1 it is marked done and the board is the normal three offers; with 0 it is to do again and the board is the single initiation offer, if the pool has one. Saved. Draws the board again and prints it. A save written before the flag existed reads 0: use 1 to go on with the normal game. A pool with no initiation contract keeps its normal board, and says so."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UProgressSubsystem* Progress = World ? UProgressSubsystem::Get(World) : nullptr;
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Progress || !Contracts)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Initiation: no progress or contract subsystem (no game instance)"));
			return;
		}

		if (!Args.IsEmpty())
		{
			Progress->SetInitiationDone(FCString::Atoi(*Args[0]) != 0);
			Contracts->EnsureFreshOffers();
		}

		const bool bDone = Progress->IsInitiationDone();
		const UContractPool* Pool = Contracts->GetPool();
		const bool bNoDefinition = !bDone && Pool && !Pool->HasInitiationContract();

		FString PoolText = TEXT("no pool loaded yet");

		if (Pool)
		{
			PoolText = Pool->HasInitiationContract() ? TEXT("the pool has an initiation contract") : TEXT("the pool has NO initiation contract");
		}

		const FString Text = FString::Printf(TEXT("Initiation %s | %s | board: %d offer(s)%s"),
			bDone ? TEXT("done") : TEXT("to do"), *PoolText, Contracts->GetOffers().Num(), bNoDefinition ? TEXT(", the normal board") : TEXT(""));

		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);
		PBDebug::Message(UProgressSubsystem::InitiationMessageKey, 15.f, bNoDefinition ? FColor::Orange : FColor::Cyan, Text);

		if (bNoDefinition)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Initiation: the initiation is to do but the pool '%s' has no initiation contract (it needs an ArchetypeId and a BasePayout), so the board stays the normal one."), *Pool->GetName());
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowOffersCommand(
	TEXT("pb.ShowOffers"),
	TEXT("pb.ShowOffers - prints the contract board as it stands (the three offers and the active contract), on screen and in the log. Draws nothing new."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr)
		{
			Contracts->ShowOnScreen(30.f);
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowOffers: no contract subsystem (no game instance)"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbAcceptOfferCommand(
	TEXT("pb.AcceptOffer"),
	TEXT("pb.AcceptOffer <n> - takes offer n (1 to 3) of the board as the active contract. If the level has a mission director, the mission is rebuilt from the contract right away: its archetype, size, storeys, type and seed."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Contracts || Args.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.AcceptOffer: usage pb.AcceptOffer <n>, n being 1 to 3 (pb.ShowOffers lists them)"));
			return;
		}

		if (!Contracts->AcceptOffer(FCString::Atoi(*Args[0]) - 1))
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.AcceptOffer: there is no offer '%s' on the board (pb.RefreshOffers draws them)"), *Args[0]);
			return;
		}

		Contracts->ShowOnScreen(30.f);

		if (AMissionDirector* Director = AMissionDirector::Find(World))
		{
			Director->StartMission();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbEndMissionCommand(
	TEXT("pb.EndMission"),
	TEXT("pb.EndMission - ends the mission as it stands and prints the client's report: what was destroyed, what must have stayed, the furniture delivered to the client zone, what the protected zones took, the crush and explosion events, then each term of the formula with its effect on the money, down to the payout. The report is worked out against the active contract, or against one made from the house that stands. It changes nothing (no payment, no travel): run it again at any time. Needs the level's AMissionDirector."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		AMissionDirector* Director = World ? AMissionDirector::Find(World) : nullptr;
		UMissionResultSubsystem* Results = World ? UMissionResultSubsystem::Get(World) : nullptr;

		if (!Director || !Results)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.EndMission: needs the level's AMissionDirector"));
			return;
		}

		const FContractDefinition Contract = Director->GetMissionContract();

		FString Report;
		Results->Evaluate(Contract, Report);

		const FString Text = FString::Printf(TEXT("Mission report for: %s\n%s"), *UContractSubsystem::Describe(Contract), *Report);
		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);

		if (GEngine)
		{
			PBDebug::Message(UContractSubsystem::MessageKey + 10, 60.f, FColor::Cyan, Text);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowNotebookCommand(
	TEXT("pb.ShowNotebook"),
	TEXT("pb.ShowNotebook - prints the mission notebook as it stands: the house demolished, then the furniture to recover (in hands first), the protected zones, the room to keep and the forbidden tool, each with its state. It is the data the notebook, the progress ring and the leave-the-site card read. Needs the level's AMissionDirector."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UMissionResultSubsystem* Results = World ? UMissionResultSubsystem::Get(World) : nullptr;

		if (!Results || !AMissionDirector::Find(World))
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowNotebook: needs the level's AMissionDirector"));
			return;
		}

		const FString Text = Results->GetLiveNotebook(true).ToString();
		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);

		if (GEngine)
		{
			PBDebug::Message(UContractSubsystem::MessageKey + 11, 30.f, FColor::Cyan, Text);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSettleCommand(
	TEXT("pb.Settle"),
	TEXT("pb.Settle - ends the mission as the truck does, without travelling: works the report out, pays it into the player's money and moves the reputation by the report's Quality if a contract was taken (once: a second run does nothing until the mission starts again), closes the contract and keeps the report for the hub's debrief (pb.ShowDebrief). Needs the level's AMissionDirector."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UMissionResultSubsystem* Results = World ? UMissionResultSubsystem::Get(World) : nullptr;

		if (!Results)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Settle: needs the level's AMissionDirector"));
			return;
		}

		FDebriefResult Report;

		if (!Results->Settle(Report))
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Settle: this mission is already settled (or has no director), nothing was paid."));
			return;
		}

		const UProgressSubsystem* Progress = UProgressSubsystem::Get(World);
		UE_LOG(LogPlotBuilder, Log, TEXT("pb.Settle: payout %d, money now %d, quality %.2f, reputation %+.1f, now %.1f."),
			Report.Payout, Progress ? Progress->GetMoney() : 0, Report.Quality, Report.ReputationDelta, Progress ? Progress->GetReputation() : 0.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowDebriefCommand(
	TEXT("pb.ShowDebrief"),
	TEXT("pb.ShowDebrief - prints the report of the last mission that ended (pb.Settle, or the truck), and whether the hub has shown it yet; where the HUD has a debrief screen, opens it on that report (without marking it as shown)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		const UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr;

		if (!Contracts || !Contracts->HasLastResult())
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowDebrief: no mission has ended yet this session."));
			return;
		}

		const FString Text = FString::Printf(TEXT("Last report (%s)\n%s"), Contracts->HasUnseenResult() ? TEXT("not shown yet") : TEXT("already shown"), *Contracts->GetLastResult().ToString());
		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);

		if (GEngine)
		{
			PBDebug::Message(UContractSubsystem::MessageKey + 12, 30.f, FColor::Cyan, Text);
		}

		// The screen, when the HUD has one: the same report, drawn.
		if (UGameHUDWidget* Hud = UGameHUDWidget::Find(World))
		{
			Hud->ShowDebrief(false);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbStateCommand(
	TEXT("pb.State"),
	TEXT("pb.State - prints where the player is in the loop (InHub, ContractSelected, OnSite, Debrief, InHome) and the facts that state is worked out from: a mission level, a home, the debrief open, a contract taken. Nothing records the state: it is read from those facts a few times a second, and pb.State reads them right now."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		UGameFlowSubsystem* Flow = World ? UGameFlowSubsystem::Get(World) : nullptr;

		if (!Flow)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.State: no game flow subsystem (no game instance)"));
			return;
		}

		Flow->Refresh();
		Flow->ShowOnScreen(10.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbForbidToolCommand(
	TEXT("pb.ForbidTool"),
	TEXT("pb.ForbidTool <Sledgehammer|Crowbar|Jackhammer|Charge|none> - forbids a tool for the mission as if the contract had: the first damage dealt with it warns on screen and costs a share of what was earned in the report (pb.EndMission). 'none' lifts it. Starting a mission again (pb.SetSeed, pb.AcceptOffer) sets it from the contract. Without an argument, prints the current one."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMissionResultSubsystem* Results = World ? UMissionResultSubsystem::Get(World) : nullptr;

		if (!Results)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ForbidTool: no mission result subsystem in this world"));
			return;
		}

		if (Args.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.ForbidTool: forbidden tool '%s', %s"), *Results->GetForbiddenTool().ToString(), Results->WasForbiddenToolUsed() ? TEXT("used") : TEXT("not used"));
			return;
		}

		const bool bNone = Args[0].Equals(TEXT("none"), ESearchCase::IgnoreCase);
		Results->SetForbiddenTool(bNone ? NAME_None : FName(*Args[0]));
		UE_LOG(LogPlotBuilder, Log, TEXT("pb.ForbidTool: %s"), bNone ? TEXT("no tool is forbidden") : *FString::Printf(TEXT("the %s is forbidden"), *Args[0]));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbAddToolTimeCommand(
	TEXT("pb.AddToolTime"),
	TEXT("pb.AddToolTime <Sledgehammer|Crowbar|Jackhammer> <seconds> - counts that many seconds of work for the tool in this mission, as if it had been used that long, with the upkeep set on the tool's data asset (DA_Jackhammer). Then pb.EndMission or pb.Settle shows the Upkeep line of the report without a play session. Starting a mission again (pb.SetSeed, pb.AcceptOffer) restarts the count from zero. Without arguments, prints what has been counted."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMissionResultSubsystem* Results = World ? UMissionResultSubsystem::Get(World) : nullptr;

		if (!Results)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.AddToolTime: no mission result subsystem in this world"));
			return;
		}

		if (Args.Num() < 2)
		{
			FString Counted;

			for (const FToolUsage& Usage : Results->GetToolUsage())
			{
				Counted += FString::Printf(TEXT(" %s %.1f s (%s) = %d;"), *Usage.ToolId.ToString(), Usage.ActiveSeconds, *Usage.Upkeep.Describe(), Usage.Upkeep.Cost(Usage.ActiveSeconds));
			}

			UE_LOG(LogPlotBuilder, Log, TEXT("pb.AddToolTime: usage pb.AddToolTime <tool> <seconds>. Counted so far:%s"), Counted.IsEmpty() ? TEXT(" nothing") : *Counted);
			return;
		}

		const APlayerCharacter* Player = GetDebugPlayerCharacter(World);
		const UToolbeltComponent* Belt = Player ? Player->FindComponentByClass<UToolbeltComponent>() : nullptr;
		const FToolUpkeep Upkeep = Belt ? Belt->GetUpkeepForTool(FName(*Args[0])) : FToolUpkeep();

		if (Upkeep.IsFree())
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.AddToolTime: '%s' costs nothing to keep (or is not a tool of the belt): set Upkeep on its data asset, nothing was counted."), *Args[0]);
			return;
		}

		Results->RecordToolActivity(FName(*Args[0]), Upkeep, FCString::Atof(*Args[1]));
		UE_LOG(LogPlotBuilder, Log, TEXT("pb.AddToolTime: counted %s s for %s (%s)."), *Args[1], *Args[0], *Upkeep.Describe());
	}));

static FAutoConsoleCommandWithWorldAndArgs PbClearContractCommand(
	TEXT("pb.ClearContract"),
	TEXT("pb.ClearContract - forgets the active contract. The next mission goes back to its travel options and editor values."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (UContractSubsystem* Contracts = World ? UContractSubsystem::Get(World) : nullptr)
		{
			Contracts->ClearActiveContract();
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.ClearContract: no active contract"));
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ClearContract: no contract subsystem (no game instance)"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbTitleSeedCommand(
	TEXT("pb.TitleSeed"),
	TEXT("pb.TitleSeed <seed> - on the title screen's level, rebuilds the ground and the house from that seed, to pick the ones to keep on the director (HouseSeeds)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ATitleDirector* Title = World ? ATitleDirector::Find(World) : nullptr;

		if (!Title || Args.Num() == 0)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.TitleSeed: needs a seed, on a level with an ATitleDirector"));
			return;
		}

		Title->BuildScene(FCString::Atoi(*Args[0]));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbGenerateGroundCommand(
	TEXT("pb.GenerateGround"),
	TEXT("pb.GenerateGround [seed] - rebuilds the level's AMissionGround (relief, sand and dirt, trees, rocks, clutter) from the seed (default: the one pb.SetSeed holds, else 1) and prints what it built. The house is not touched. Same seed, same ground."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AMissionGround* Ground = World ? AMissionGround::Find(World) : nullptr;

		if (!Ground)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.GenerateGround: no AMissionGround in the level"));
			return;
		}

		const int32 Fallback = AMissionDirector::DebugSeed >= 0 ? AMissionDirector::DebugSeed : 1;
		Ground->Generate(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : Fallback);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbShowGroundCommand(
	TEXT("pb.ShowGround"),
	TEXT("pb.ShowGround 0|1 - draws the regions the ground keeps flat: white = flat (plot margin, zones, player start), orange = also kept clear of trees and clutter, blue = road, yellow = the plot itself. Needs the level's AMissionGround, built."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AMissionGround* Ground = World ? AMissionGround::Find(World) : nullptr)
		{
			Ground->SetShowDebug(ParseBoolArg(Args));
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.ShowGround: no AMissionGround in the level"));
	}));

namespace
{
	// pb.ShowZones: a readout redrawn every frame, so the zones can be checked without waiting for a debrief.
	// It lives in a core ticker rather than on the zones: no class carries debug state for it, and it stops
	// by itself when the world it was started in goes away.
	FTSTicker::FDelegateHandle ZonesReadoutHandle;
	TWeakObjectPtr<UWorld> ZonesReadoutWorld;

	bool TickZonesReadout(float /*DeltaTime*/)
	{
		UWorld* World = ZonesReadoutWorld.Get();

		if (!World || World->bIsTearingDown || !GEngine)
		{
			return false;
		}

		// One message per zone, on a fixed key so it replaces itself; the short duration clears a zone that is gone.
		// 7400 and up is free: 7100-7101 are the house generator's result and test summary, 7200 the plot's, 7300-7301 the director's and the ground's.
		int32 Key = 7400;

		for (TActorIterator<ADropZone> It(World); It; ++It)
		{
			const TArray<FDropItem> Items = It->GetItems();
			FString Text = FString::Printf(TEXT("Drop zone '%s': %d item(s), value %d"), *It->GetName(), Items.Num(), It->GetTotalValue());

			for (const FDropItem& Item : Items)
			{
				Text += FString::Printf(TEXT("\n  %s: value %d, %.0f%% HP"), Item.Prop.IsValid() ? *Item.Prop->GetName() : TEXT("?"), Item.Value, Item.HPRatio * 100.f);
			}

			PBDebug::Message(Key++, 0.2f, FColor::Green, Text);
		}

		for (TActorIterator<AProtectedZone> It(World); It; ++It)
		{
			PBDebug::Message(Key++, 0.2f, (It->GetTotalHPLost() > 0.f || It->GetExternalDamage() > 0.f) ? FColor::Red : FColor::Yellow, It->Describe());
		}

		return true;
	}
}

static FAutoConsoleCommandWithWorldAndArgs PbShowZonesCommand(
	TEXT("pb.ShowZones"),
	TEXT("pb.ShowZones 0|1 - on-screen readout of the level's zones: each drop zone's items (count, value, health left), each protected zone's losses (by thing and by tool). Stops when the level ends."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ZonesReadoutHandle);
		ZonesReadoutHandle.Reset();
		ZonesReadoutWorld = World;

		if (World && ParseBoolArg(Args))
		{
			ZonesReadoutHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickZonesReadout));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbTestZoneFallCommand(
	TEXT("pb.TestZoneFall"),
	TEXT("pb.TestZoneFall [n] - moves the nth partition of the level's house (default the 1st; a partition holds nothing up, so the house stays standing) above the centre of the first protected zone and releases it: it falls, breaks, and the zone counts its weight once, boxed in orange. Run it again with n = 2 to move a different one. Read the result in pb.ShowZones or the log. Needs a house with a bound mission (the weights come from the mission director) and a protected zone in the level."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AHouseGenerator* Generator = nullptr;
		AProtectedZone* Zone = nullptr;

		if (World)
		{
			for (TActorIterator<AHouseGenerator> It(World); It; ++It)
			{
				Generator = *It;
				break;
			}

			for (TActorIterator<AProtectedZone> It(World); It; ++It)
			{
				Zone = *It;
				break;
			}
		}

		if (!Generator || !Zone)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.TestZoneFall: needs an AHouseGenerator with a house and an AProtectedZone in the level"));
			return;
		}

		const int32 Wanted = Args.IsEmpty() ? 1 : FMath::Max(1, FCString::Atoi(*Args[0]));
		int32 Seen = 0;

		for (const TWeakObjectPtr<ABuildablePiece>& WeakPiece : Generator->GetPieces())
		{
			ABuildablePiece* Piece = WeakPiece.Get();

			if (!IsValid(Piece) || Piece->State != EBuildablePieceState::Placed || Piece->IsLoadBearing())
			{
				continue;
			}

			if (++Seen < Wanted)
			{
				continue;
			}

			// Teleport the physics body too: moved without it, a body that is about to start simulating keeps its old place and the piece snaps back.
			const FVector From = Piece->GetActorLocation();
			const bool bMoved = Piece->SetActorLocation(Zone->GetActorLocation() + FVector(0.f, 0.f, 150.f), false, nullptr, ETeleportType::TeleportPhysics);
			Piece->BeginCollapse();
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.TestZoneFall: released %s above '%s' (moved %s, from %s to %s); when it breaks the zone counts it (pb.ShowZones, or the log)"),
				*Piece->GetName(), *Zone->GetName(), bMoved ? TEXT("yes") : TEXT("NO"), *From.ToCompactString(), *Piece->GetActorLocation().ToCompactString());
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.TestZoneFall: the house has no partition number %d standing"), Wanted);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbCollapseAllCommand(
	TEXT("pb.CollapseAll"),
	TEXT("pb.CollapseAll [fall|break] - the whole house of the level's AHouseGenerator goes in this one frame, for the worst-case profile (T5). fall (default): every piece is released at once under physics, with none of the collapse queue's stagger. break: every piece and prop takes lethal damage and fractures in place. Leaves a bookmark in an Unreal Insights trace. A real cascade (a charge, pb.CollapseTest) is the one that exercises the graph; this one stresses physics and the fragment cap."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bBreak = !Args.IsEmpty() && Args[0].Equals(TEXT("break"), ESearchCase::IgnoreCase);

		if (!Args.IsEmpty() && !bBreak && !Args[0].Equals(TEXT("fall"), ESearchCase::IgnoreCase))
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.CollapseAll: usage pb.CollapseAll [fall|break]"));
			return;
		}

		AHouseGenerator* Generator = nullptr;

		if (World)
		{
			for (TActorIterator<AHouseGenerator> It(World); It; ++It)
			{
				Generator = *It;
				break;
			}
		}

		if (!Generator || Generator->GetPieceCount() == 0)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.CollapseAll: no house in the level (pb.SpawnHouse <archetype> [seed] builds one)"));
			return;
		}

		// Copies: destroying a piece must not be able to change the list being walked.
		const TArray<TWeakObjectPtr<ABuildablePiece>> Pieces = Generator->GetPieces();
		const TArray<TWeakObjectPtr<APhysicsProp>> Props = Generator->GetProps();

		TRACE_BOOKMARK(TEXT("pb.CollapseAll %s"), bBreak ? TEXT("break") : TEXT("fall"));
		TRACE_CPUPROFILER_EVENT_SCOPE_STR("pb.CollapseAll");

		const double StartSeconds = FPlatformTime::Seconds();
		int32 PieceCount = 0;
		int32 PropCount = 0;

		for (const TWeakObjectPtr<ABuildablePiece>& WeakPiece : Pieces)
		{
			ABuildablePiece* Piece = WeakPiece.Get();

			if (!IsValid(Piece))
			{
				continue;
			}

			++PieceCount;

			if (bBreak)
			{
				FDamageInfo Damage;
				Damage.Amount = 1000000.f;
				Damage.ToolId = FName("Debug");
				Damage.HitLocation = Piece->GetActorLocation();
				IDamageable::Execute_ApplyDamage(Piece, Damage);
			}
			else
			{
				Piece->BeginCollapse();
			}
		}

		// Furniture already simulates physics: only the break mode has anything to do with it.
		if (bBreak)
		{
			for (const TWeakObjectPtr<APhysicsProp>& WeakProp : Props)
			{
				APhysicsProp* Prop = WeakProp.Get();

				if (IsValid(Prop) && Prop->Implements<UDamageable>())
				{
					FDamageInfo Damage;
					Damage.Amount = 1000000.f;
					Damage.ToolId = FName("Debug");
					Damage.HitLocation = Prop->GetActorLocation();
					IDamageable::Execute_ApplyDamage(Prop, Damage);
					++PropCount;
				}
			}
		}

		const FString Message = FString::Printf(TEXT("pb.CollapseAll %s: %d pieces%s in one frame, the call took %.1f ms"), bBreak ? TEXT("break") : TEXT("fall"), PieceCount, bBreak ? *FString::Printf(TEXT(" and %d props"), PropCount) : TEXT(""), (FPlatformTime::Seconds() - StartSeconds) * 1000.0);
		UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Message);

		if (GEngine)
		{
			PBDebug::Message(7500, 10.f, FColor::Orange, Message);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs PbTestHousesCommand(
	TEXT("pb.TestHouses"),
	TEXT("pb.TestHouses [firstSeed] [lastSeed] [width depth] [floors] - builds every seed of the range (default 1 to 20, at most 100) twice with the level's AHouseGenerator and prints a summary: valid houses, re-rolls, same hash twice (T6), room types seen, props per house. Leaves the last house in the world. width and depth (room cells, 0 = the archetype's) and floors (0 = the archetype's) ask for the size and the storeys a contract can ask for, the same for every seed. The summary also gives the support posts per house by the slab they hold up."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}

		const int32 FirstSeed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
		const int32 LastSeed = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : FirstSeed + 19;

		const FIntPoint Footprint(Args.Num() > 2 ? FMath::Max(0, FCString::Atoi(*Args[2])) : 0, Args.Num() > 3 ? FMath::Max(0, FCString::Atoi(*Args[3])) : 0);
		const FGenerationOverrides Overrides = FGenerationOverrides::Exactly(Footprint, Args.Num() > 4 ? FMath::Max(0, FCString::Atoi(*Args[4])) : 0);

		for (TActorIterator<AHouseGenerator> It(World); It; ++It)
		{
			It->TestSeeds(FirstSeed, LastSeed, Overrides);
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.TestHouses: no AHouseGenerator in the level"));
	}));

static FAutoConsoleCommandWithWorldAndArgs PbControlsCommand(
	TEXT("pb.Controls"),
	TEXT("pb.Controls - prints the Controls list (each line with its two keys, the changed ones, a key used twice by mistake, the mouse settings). pb.Controls set <Id> <1|2> <Key|none> gives a slot a key by the rules (1 = Primary, 2 = Alternate; a key already used is refused and named), pb.Controls swap <Id> <1|2> <Key> does Swap keys, pb.Controls reset [Id] puts one line or all of them back to the default keys, pb.Controls mouse <0..1> [0|1] sets the sensitivity slider and the vertical inversion. Everything is saved at once, so a key set here is still there after a restart."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UControlsSubsystem* Controls = UControlsSubsystem::Get(World);

		if (!Controls)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Controls: no controls subsystem (no local player yet)"));
			return;
		}

		const FString Verb = Args.Num() > 0 ? Args[0].ToLower() : FString();
		FString Answer;

		if (Verb == TEXT("set") || Verb == TEXT("swap"))
		{
			if (Args.Num() < 4)
			{
				UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Controls %s <Id> <1|2> <Key>: three arguments are needed"), *Verb);
				return;
			}

			const FName Id(*Args[1]);
			const ControlsRules::ESlot Slot = Args[2] == TEXT("2") ? ControlsRules::ESlot::Alternate : ControlsRules::ESlot::Primary;
			const bool bNone = Args[3].Equals(TEXT("none"), ESearchCase::IgnoreCase);
			const FKey Key = bNone ? FKey() : FKey(FName(*Args[3]));

			if (!bNone && !Key.IsValid())
			{
				UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Controls: '%s' is not a key name (Q, LeftMouseButton, Add...)"), *Args[3]);
				return;
			}

			if (Verb == TEXT("swap"))
			{
				Answer = Controls->SwapKeys(Id, Slot, Key) ? TEXT("swapped") : TEXT("swap refused (no single ordinary line holds that key)");
			}
			else
			{
				const ControlsRules::FBindCheck Check = Controls->TryBind(Id, Slot, Key);

				switch (Check.Result)
				{
				case ControlsRules::EBindResult::Ok: Answer = TEXT("done"); break;
				case ControlsRules::EBindResult::Unchanged: Answer = TEXT("unchanged"); break;
				case ControlsRules::EBindResult::Fixed: Answer = TEXT("refused: a fixed line"); break;
				case ControlsRules::EBindResult::Reserved: Answer = FString::Printf(TEXT("refused: reserved for %s"), *Controls->ReservedFor(Key)); break;
				case ControlsRules::EBindResult::UnknownRow: Answer = TEXT("refused: no such line"); break;

				case ControlsRules::EBindResult::Conflict:
				{
					TArray<FString> Names;

					for (const FName& Holder : Check.Conflicts)
					{
						Names.Add(Holder.ToString());
					}

					Answer = FString::Printf(TEXT("refused: already used by %s%s"), *FString::Join(Names, TEXT(", ")), Check.bCanSwap ? TEXT(" (pb.Controls swap would work)") : TEXT(""));
					break;
				}
				}
			}
		}
		else if (Verb == TEXT("reset"))
		{
			if (Args.Num() > 1)
			{
				Controls->ResetRow(FName(*Args[1]));
				Answer = FString::Printf(TEXT("%s back to its default keys"), *Args[1]);
			}
			else
			{
				Controls->ResetAll();
				Answer = TEXT("every line back to its default keys");
			}
		}
		else if (Verb == TEXT("mouse"))
		{
			if (Args.Num() > 1)
			{
				Controls->SetMouseSensitivity(FCString::Atof(*Args[1]));
			}

			if (Args.Num() > 2)
			{
				Controls->SetLookInverted(Args[2] != TEXT("0"));
			}

			Answer = TEXT("mouse settings saved");
		}

		if (!Answer.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.Controls: %s"), *Answer);
			PBDebug::Message(UControlsSubsystem::MessageKey + 1, 8.f, FColor::Yellow, FString::Printf(TEXT("pb.Controls: %s"), *Answer));
		}

		Controls->ShowOnScreen(15.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbSettingsCommand(
	TEXT("pb.Settings"),
	TEXT("pb.Settings - prints the video and audio settings (applied and edited values, the countdown, what the engine reports). Video is edited then applied: pb.Settings res <W> <H>, window <fullscreen|borderless|windowed>, vsync <0|1>, cap <fps|0>, fov <70..110> change the edited values, pb.Settings apply applies them (a new resolution or window mode opens the 12 second card: pb.Settings keep or revert answers it), pb.Settings discard drops the edits, pb.Settings reset video|audio puts the defaults back. Audio applies at once and is saved: pb.Settings master <0..100>, effects <0..100>, mute <0|1> (sound off in the background). pb.Settings reminder <0|1> sets the controls card at the start of a map."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		USettingsSubsystem* Settings = USettingsSubsystem::Get(World);

		if (!Settings)
		{
			UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Settings: no settings subsystem (no game instance yet)"));
			return;
		}

		const FString Verb = Args.Num() > 0 ? Args[0].ToLower() : FString();
		const FString Value = Args.Num() > 1 ? Args[1].ToLower() : FString();
		FString Answer;

		SettingsRules::FVideoValues Video = Settings->GetEditedVideo();
		SettingsRules::FAudioValues Audio = Settings->GetAudio();

		if (Verb == TEXT("res"))
		{
			if (Args.Num() < 3)
			{
				UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Settings res <W> <H>: two numbers are needed"));
				return;
			}

			Video.Resolution = FIntPoint(FCString::Atoi(*Args[1]), FCString::Atoi(*Args[2]));
			Settings->SetEditedVideo(Video);
			Answer = FString::Printf(TEXT("edited resolution %s (pb.Settings apply to use it)"), *SettingsRules::ResolutionLabel(Settings->GetEditedVideo().Resolution));
		}
		else if (Verb == TEXT("window"))
		{
			Video.Window = Value == TEXT("fullscreen") ? SettingsRules::EWindowChoice::Fullscreen : Value == TEXT("windowed") ? SettingsRules::EWindowChoice::Windowed : SettingsRules::EWindowChoice::Borderless;
			Settings->SetEditedVideo(Video);
			Answer = TEXT("edited window mode (pb.Settings apply to use it)");
		}
		else if (Verb == TEXT("vsync"))
		{
			Video.bVSync = Value != TEXT("0");
			Settings->SetEditedVideo(Video);
			Answer = TEXT("edited V-Sync (pb.Settings apply to use it)");
		}
		else if (Verb == TEXT("cap"))
		{
			Video.FrameCap = FCString::Atoi(*Value);
			Settings->SetEditedVideo(Video);
			Answer = FString::Printf(TEXT("edited frame cap %s (pb.Settings apply to use it)"), *SettingsRules::FrameCapLabel(Settings->GetEditedVideo().FrameCap));
		}
		else if (Verb == TEXT("fov"))
		{
			Video.FieldOfView = FCString::Atoi(*Value);
			Settings->SetEditedVideo(Video);
			Answer = FString::Printf(TEXT("edited field of view %d (pb.Settings apply to use it)"), Settings->GetEditedVideo().FieldOfView);
		}
		else if (Verb == TEXT("apply"))
		{
			Settings->ApplyVideo();
			Answer = Settings->GetKeepCountdown().IsPending() ? TEXT("applied, the card is open: pb.Settings keep or pb.Settings revert") : TEXT("applied and saved");
		}
		else if (Verb == TEXT("keep"))
		{
			Answer = Settings->KeepDisplay() ? TEXT("display settings kept and saved") : TEXT("no card is open");
		}
		else if (Verb == TEXT("revert"))
		{
			Answer = Settings->RevertDisplay() ? TEXT("display settings reverted") : TEXT("no card is open");
		}
		else if (Verb == TEXT("discard"))
		{
			Settings->DiscardEditedVideo();
			Answer = TEXT("edits dropped");
		}
		else if (Verb == TEXT("reset"))
		{
			if (Value == TEXT("audio"))
			{
				Settings->ResetAudio();
				Answer = TEXT("audio back to the defaults (applied and saved)");
			}
			else
			{
				Settings->ResetEditedVideo();
				Answer = TEXT("video edits set to the defaults (pb.Settings apply to use them)");
			}
		}
		else if (Verb == TEXT("master") || Verb == TEXT("effects"))
		{
			(Verb == TEXT("master") ? Audio.Master : Audio.Effects) = FCString::Atoi(*Value);
			Settings->SetAudio(Audio);
			Answer = FString::Printf(TEXT("%s volume %d%%"), *Verb, Verb == TEXT("master") ? Settings->GetAudio().Master : Settings->GetAudio().Effects);
		}
		else if (Verb == TEXT("reminder"))
		{
			SettingsRules::FGameValues Game = Settings->GetGame();
			Game.bControlsReminder = Value != TEXT("0");
			Settings->SetGame(Game);
			Answer = Game.bControlsReminder ? TEXT("the controls card opens when a map starts") : TEXT("the controls card starts folded");
		}
		else if (Verb == TEXT("mute"))
		{
			Audio.bMuteInBackground = Value != TEXT("0");
			Settings->SetAudio(Audio);
			Answer = Audio.bMuteInBackground ? TEXT("sound off in the background") : TEXT("sound stays on in the background");
		}

		if (!Answer.IsEmpty())
		{
			UE_LOG(LogPlotBuilder, Log, TEXT("pb.Settings: %s"), *Answer);
			PBDebug::Message(USettingsSubsystem::MessageKey + 1, 8.f, FColor::Yellow, FString::Printf(TEXT("pb.Settings: %s"), *Answer));
		}

		Settings->ShowOnScreen(15.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs PbPauseCommand(
	TEXT("pb.Pause"),
	TEXT("pb.Pause - opens the pause menu, or closes it if it is open (what Escape does), for the maps and the moments where Escape is not at hand (the editor's play session stops on it)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& /*Args*/, UWorld* World)
	{
		if (UGameHUDWidget* Hud = UGameHUDWidget::Find(World))
		{
			Hud->ToggleMenu(UGameHUDWidget::PauseMenuName);
			return;
		}

		UE_LOG(LogPlotBuilder, Warning, TEXT("pb.Pause: no HUD in this world"));
	}));
