#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ReputationRules.generated.h"

/**
 *  How reputation moves and what it opens (GDD §11.3, D42). Reputation is one saved number (UProgressSave::Reputation). The
 *  board's tier is the number of thresholds it has reached, so the tiers are the thresholds and nothing else.
 *
 *  Pure functions on plain numbers: nothing here reads the world or the save, so the rule is tested with values worked out by
 *  hand (ReputationRulesTests.cpp) and explained term by term. The numbers are starting values, to be tuned by playing.
 *
 *  Quality is the grade of a report, Completion x (1 - Penalty), taken before the upkeep of the tools: buying a costly tool is
 *  an economic choice, not a grade.
 *
 *  Delta, per mission:
 *    Quality at or above NeutralQuality:  GainAtPerfect x (Quality - NeutralQuality) / (1 - NeutralQuality)
 *    Quality below NeutralQuality:       -LossAtZero x (NeutralQuality - Quality) / NeutralQuality, never lower than -MaxLossPerMission
 *
 *  A tier reached is a floor: a loss never takes reputation below the threshold of the tier it already stood in, and nothing
 *  takes it below 0.
 */
UCLASS(BlueprintType)
class UReputationRules : public UDataAsset
{
	GENERATED_BODY()

public:

	/**
	 *  Reputation needed for tier 1, then tier 2, and so on. The first one opens the larger houses, the second the wide
	 *  apartment block. Read as a set: the order in the list does not matter, but the tier is the count of those reached.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tiers", meta = (ClampMin = "0"))
	TArray<float> TierThresholds = { 60.f, 160.f };

	/** The Quality where a mission neither gains nor loses reputation. Above it the mission gains, below it it loses. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delta", meta = (ClampMin = "0.05", ClampMax = "0.95"))
	float NeutralQuality = 0.4f;

	/** Reputation gained by a perfect mission (Quality 1). The gain goes down in a straight line to 0 at NeutralQuality. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delta", meta = (ClampMin = "0"))
	float GainAtPerfect = 20.f;

	/** Where the straight line of the loss would reach at Quality 0, before the cap below. Smaller than GainAtPerfect: gains are larger than losses. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delta", meta = (ClampMin = "0"))
	float LossAtZero = 10.f;

	/** The most one mission can take away, whatever the Quality (the cushion: one bad job does not undo the progress). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delta", meta = (ClampMin = "0"))
	float MaxLossPerMission = 5.f;

	/** The change one mission makes for that Quality (clamped to 0 to 1), before the tier floor. Positive above NeutralQuality, negative below, never under -MaxLossPerMission. */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	float QualityToDelta(float Quality) const;

	/** The tier of that reputation: the number of thresholds it has reached (a threshold is reached at exactly that value). */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	int32 TierOf(float Reputation) const;

	/** The lowest value that reputation can fall back to: the highest threshold it has reached, 0 below the first. */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	float FloorOf(float Reputation) const;

	/**
	 *  The next threshold above that reputation. False, OutThreshold untouched, when every tier is already reached.
	 *  The PC panel reads it for "points to the next tier".
	 */
	bool GetNextThreshold(float Reputation, float& OutThreshold) const;

	/**
	 *  The reputation after a mission of that Quality: Current + QualityToDelta, never under the floor of the tier Current is
	 *  in (read before the change, so a gain that crosses a threshold is not cut) and never under 0. The change that really
	 *  happened is the difference with Current: it is smaller than QualityToDelta when the floor held.
	 */
	UFUNCTION(BlueprintPure, Category = "Reputation")
	float Apply(float Current, float Quality) const;
};
