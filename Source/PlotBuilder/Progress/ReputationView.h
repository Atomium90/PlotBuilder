#pragma once

#include "CoreMinimal.h"
#include "ReputationView.generated.h"

class UReputationRules;

/**
 *  What the reputation line of the debrief and the chip at the top of the PC say (GDD §11.3): where the player stands, how far the next tier
 *  is, and, for the debrief, what the last mission did. Plain data built from a number and the rules (ReputationView::Build), so what the
 *  screens say is tested without a level and the two screens never disagree.
 */
USTRUCT(BlueprintType)
struct FReputationView
{
	GENERATED_BODY()

	/** The reputation now (after the mission, in the debrief). Rounded only when shown. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	float Reputation = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	int32 Tier = 0;

	/** False at the last tier: there is no next threshold, NextThreshold and PointsToNext mean nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	bool bHasNextTier = false;

	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	float NextThreshold = 0.f;

	/** Points still to earn for the next tier, rounded up: 0.4 away reads "1 to go", never "0 to go" while the tier is not reached. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	int32 PointsToNext = 0;

	/** How far through the current tier, 0 to 1, from its own threshold to the next (a bar under the chip). 1 at the last tier. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	float TierProgress = 0.f;

	/** What the mission changed, after the tier floor (FDebriefResult::ReputationDelta). 0 for the chip of the PC. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	float Delta = 0.f;

	/** The reputation and the tier before the mission: Reputation - Delta. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	float ReputationBefore = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	int32 TierBefore = 0;

	/** The mission took the player up a tier. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	bool bTierUp = false;

	/** The change as a signed whole number ("+13", "-2", "0"). Half a point rounds away from zero. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	FString DeltaText;

	/** The chip: "Tier 1 · 98 to tier 2", or "Tier 2 · top tier" when there is no next one. */
	UPROPERTY(BlueprintReadOnly, Category = "Reputation")
	FString ChipText;

	/** The view as text, for the log and the on-screen readout (pb.Reputation). */
	FString ToString() const;
};

namespace ReputationView
{
	/**
	 *  The view of a reputation of ReputationNow under Rules. DeltaJustApplied is the change the last mission really made, floor included
	 *  (FDebriefResult::ReputationDelta): the "before" is Now - Delta, so the report and the save cannot disagree. Leave it at 0 for the chip
	 *  of the PC, which has no mission to talk about.
	 */
	FReputationView Build(const UReputationRules& Rules, float ReputationNow, float DeltaJustApplied = 0.f);
}
