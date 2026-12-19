#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Flow/GameFlow.h"
#include "GameFlowSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnGameFlowChanged, EGameFlowState /*Old*/, EGameFlowState /*New*/);

/**
 *  The state of the loop for the whole session (see EGameFlowState). It lives on the game instance, like the contract and progress
 *  subsystems, so it follows the player from the hub to a mission and back.
 *
 *  Nothing is recorded as it happens. A few times a second the subsystem reads the facts the game already has (a mission director
 *  in the level, a home director, a contract taken, the debrief screen open) and works the state out of them with GameFlow::Resolve.
 *  A change is logged and announced on OnStateChanged. The state therefore cannot drift from the game, and no class has to remember
 *  to tell it anything.
 *
 *  It only says where the player is. It locks nothing: what a map allows is still the three independent switches of the player
 *  (the belt lock, building, destruction), which a map sets on its own.
 */
UCLASS(Config = Game)
class UGameFlowSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** On-screen message key of ShowOnScreen (7330, after the contract readouts 7310 to 7329). */
	static constexpr int32 MessageKey = 7330;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The subsystem of the game instance that owns WorldContext, or nullptr (no world, or a world without a game instance). */
	static UGameFlowSubsystem* Get(const UObject* WorldContext);

	/** The state as of the last look (at most PollSeconds old). Cheap, safe to ask every frame. */
	EGameFlowState GetState() const { return State; }

	/** The facts behind the state. */
	const FGameFlowFacts& GetFacts() const { return Facts; }

	/** Looks at the game now instead of waiting for the next poll. Does nothing while no world exists (a level change in progress): the last state stands. */
	void Refresh();

	/**
	 *  "Start a new game": erases the progress (the money, the tools, the parcel and the house, back to the first-game values of
	 *  UProgressSubsystem::Reset) and the contract in progress, then opens the warehouse, the map a new player starts in. The settings
	 *  and the keys are other slots and stay. The house is not saved on the way out: that notice is what writes it, and it is not sent.
	 */
	void StartNewGame();

	/** Opens the warehouse (WarehouseMap) and hands the input back to the game, whatever screen asked for the trip. */
	void OpenWarehouse();

	/** Opens the title screen (TitleMap). Whoever leaves a level that has something to keep sends UProgressSubsystem::OnBeforeLevelChange first. */
	void OpenTitle();

	/**
	 *  The number of this visit of the title screen, then counts it. It starts from a number picked at launch, so two launches need
	 *  not open on the same house, and goes up by one each time: the director of the title takes its house from it. Kept here because
	 *  the director dies with its level.
	 */
	int32 TakeTitleVisit() { return TitleVisit++; }

	/** One line: the state and the facts it was worked out from. */
	FString Describe() const;

	/** Prints Describe() on screen for Seconds (pb.State). */
	void ShowOnScreen(float Seconds) const;

	/** Fired when the state changes, with the old and the new one. */
	FOnGameFlowChanged OnStateChanged;

private:

	/** How often the facts are read. A quarter of a second is far below what a player can tell, and cheap enough to ask for the actors of a class. */
	static constexpr float PollSeconds = 0.25f;

	/**
	 *  The two maps the code travels to by name (every other trip is set on a travel point of a level). The project's default map cannot
	 *  say where the warehouse is: it is the map the game starts on, which is the title. Config, so a renamed map is a line of DefaultGame.ini.
	 */
	UPROPERTY(Config)
	FString WarehouseMap = TEXT("/Game/Maps/Lvl_Hub");

	UPROPERTY(Config)
	FString TitleMap = TEXT("/Game/Maps/Lvl_Title");

	bool HandlePoll(float DeltaTime);

	/** Reads the facts from the current world. False, OutFacts untouched, when there is no world. */
	bool GatherFacts(FGameFlowFacts& OutFacts) const;

	FTSTicker::FDelegateHandle PollHandle;
	EGameFlowState State = EGameFlowState::InHub;
	FGameFlowFacts Facts;
	int32 TitleVisit = 0;
};
