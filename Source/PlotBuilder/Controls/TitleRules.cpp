#include "Controls/TitleRules.h"

namespace TitleRules
{
	FEntryPlan PlanFor(bool bHasSave)
	{
		FEntryPlan Plan;
		Plan.bContinue = bHasSave;
		Plan.bNewGameAsks = bHasSave;

		return Plan;
	}
}
