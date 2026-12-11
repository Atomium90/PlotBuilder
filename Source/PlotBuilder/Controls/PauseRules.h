#pragma once

#include "CoreMinimal.h"
#include "Flow/GameFlow.h"

/**
 *  What the pause menu offers at each place: which entries exist, which are greyed, and what quitting costs. There is no widget in
 *  here, so the answers are tested on their own; the screen only draws them.
 */
namespace PauseRules
{
	/** The three kinds of map a player can pause in. The developer test map counts as the hub. */
	enum class EPlace : uint8
	{
		Hub,
		Home,
		Mission
	};

	/** An entry that is not there, one that does what it says, or one that is shown greyed with its reason. */
	enum class EEntryState : uint8
	{
		Hidden,
		Enabled,
		Disabled
	};

	/** The entries whose state depends on the place. Resume, Settings and Quit are always there. */
	struct FEntryPlan
	{
		/** The mission notebook: only in a mission, where the entry opens it (it has its own key too, N). */
		EEntryState Notebook = EEntryState::Hidden;

		/** Back to the warehouse: only where it can work. In a mission the way out is the truck, so it is shown greyed with that reason. */
		EEntryState Warehouse = EEntryState::Hidden;

		/** Main menu, the title screen: from the hub and the home. Never in a mission (GDD §14), where the entry is absent. */
		EEntryState MainMenu = EEntryState::Hidden;
	};

	/** What quitting the game does at a place, which is what the confirmation card says. */
	enum class EQuitKind : uint8
	{
		/** The progress is already saved: nothing is lost. */
		Plain,

		/** The house is saved first, then the game closes. */
		SaveHouse,

		/** The demolition in progress is lost and the contract is not paid. */
		LoseMission
	};

	/** The place a game flow state stands for: a mission level, the home, or anything at the hub (a taken contract, the debrief). */
	EPlace PlaceFor(EGameFlowState State);

	FEntryPlan PlanFor(EPlace Place);

	EQuitKind QuitKindFor(EPlace Place);
}
