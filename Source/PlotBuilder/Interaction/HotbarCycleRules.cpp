#include "Interaction/HotbarCycleRules.h"

namespace HotbarCycleRules
{
	EAnswer AnswerFor(int32 Qualifying, bool bSelectedQualifies)
	{
		if (Qualifying <= 0)
		{
			return EAnswer::NothingToPlace;
		}

		// With a single qualifying slot that is not the selected one, the wheel still moves: it goes to that slot.
		if (Qualifying == 1 && bSelectedQualifies)
		{
			return EAnswer::OnlyOne;
		}

		return EAnswer::Moves;
	}
}
