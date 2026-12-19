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

	int32 SeedForVisit(const TArray<int32>& Seeds, int32 Visit)
	{
		return Seeds.IsEmpty() ? 1 : Seeds[FMath::Max(Visit, 0) % Seeds.Num()];
	}
}
