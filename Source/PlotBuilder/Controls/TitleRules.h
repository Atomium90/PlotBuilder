#pragma once

#include "CoreMinimal.h"

/**
 *  What the title screen offers, which depends on one thing: whether there is a saved game, and which house it shows. There is no
 *  widget and no level in here, so the answers are tested on their own; the screen and its director only use them.
 */
namespace TitleRules
{
	struct FEntryPlan
	{
		/** Continue: only with a saved game. Absent without one, not greyed. */
		bool bContinue = false;

		/** New game asks the two questions of "Start a new game" first: only when there is something to erase. */
		bool bNewGameAsks = false;
	};

	FEntryPlan PlanFor(bool bHasSave);

	/** The seed of the house of one visit of the title: the seeds in turn, from the first again after the last. 1 with an empty list. */
	int32 SeedForVisit(const TArray<int32>& Seeds, int32 Visit);
}
