#pragma once

#include "CoreMinimal.h"

/**
 *  What turning the wheel does on the hotbar while build mode is on. Build mode only visits the slots that hold something it can place
 *  (a piece or a prop), so with none, or with only the one already selected, the wheel moves nothing. This says which of the three
 *  cases it is, so the player is told why nothing moves instead of seeing a dead wheel. Outside build mode the wheel visits every slot
 *  and this is not asked. No component in here: it is tested on plain numbers.
 */
namespace HotbarCycleRules
{
	enum class EAnswer : uint8
	{
		/** The selection moves to another slot. */
		Moves,

		/** No slot holds anything build mode can place: the hotbar is empty of pieces and props. */
		NothingToPlace,

		/** One slot qualifies and it is the selected one: there is nowhere to go. */
		OnlyOne
	};

	/** Qualifying is how many hotbar slots build mode can place; bSelectedQualifies tells whether the selected slot is one of them. */
	EAnswer AnswerFor(int32 Qualifying, bool bSelectedQualifies);
}
