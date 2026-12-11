#pragma once

#include "CoreMinimal.h"

/**
 *  What the title screen offers, which depends on one thing: whether there is a saved game. There is no widget in here, so the
 *  answers are tested on their own; the screen only draws them.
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
}
