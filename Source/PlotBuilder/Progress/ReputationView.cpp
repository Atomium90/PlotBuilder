#include "Progress/ReputationView.h"
#include "Progress/ReputationRules.h"

FString FReputationView::ToString() const
{
	return FString::Printf(TEXT("Reputation %.1f | %s | change %s (before %.1f, tier %d)%s"),
		Reputation, *ChipText, *DeltaText, ReputationBefore, TierBefore, bTierUp ? TEXT(" | tier up") : TEXT(""));
}

FReputationView ReputationView::Build(const UReputationRules& Rules, float ReputationNow, float DeltaJustApplied)
{
	FReputationView View;
	View.Reputation = FMath::Max(ReputationNow, 0.f);
	View.Tier = Rules.TierOf(View.Reputation);

	View.Delta = DeltaJustApplied;
	View.ReputationBefore = FMath::Max(View.Reputation - DeltaJustApplied, 0.f);
	View.TierBefore = Rules.TierOf(View.ReputationBefore);
	View.bTierUp = View.Tier > View.TierBefore;

	// The bar runs from the threshold of the tier the player stands in (0 below the first) to the next one.
	const float TierFloor = Rules.FloorOf(View.Reputation);
	View.bHasNextTier = Rules.GetNextThreshold(View.Reputation, View.NextThreshold);

	if (View.bHasNextTier)
	{
		View.PointsToNext = FMath::CeilToInt(View.NextThreshold - View.Reputation);
		View.TierProgress = FMath::Clamp((View.Reputation - TierFloor) / FMath::Max(View.NextThreshold - TierFloor, KINDA_SMALL_NUMBER), 0.f, 1.f);
		View.ChipText = FString::Printf(TEXT("Tier %d · %d to tier %d"), View.Tier, View.PointsToNext, View.Tier + 1);
	}
	else
	{
		View.TierProgress = 1.f;
		View.ChipText = FString::Printf(TEXT("Tier %d · top tier"), View.Tier);
	}

	// A half point rounds away from zero on both sides, so +2.5 and -2.5 read +3 and -3.
	const int32 Whole = FMath::RoundToInt(FMath::Abs(DeltaJustApplied));
	View.DeltaText = Whole == 0 ? FString(TEXT("0")) : FString::Printf(TEXT("%s%d"), DeltaJustApplied < 0.f ? TEXT("-") : TEXT("+"), Whole);

	return View;
}
