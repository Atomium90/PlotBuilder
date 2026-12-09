#include "Progress/ReputationRules.h"

float UReputationRules::QualityToDelta(float Quality) const
{
	Quality = FMath::Clamp(Quality, 0.f, 1.f);

	// The editor clamps the neutral point away from 0 and 1: this keeps a hand-built asset from dividing by zero.
	const float Neutral = FMath::Clamp(NeutralQuality, KINDA_SMALL_NUMBER, 1.f - KINDA_SMALL_NUMBER);

	if (Quality >= Neutral)
	{
		return GainAtPerfect * (Quality - Neutral) / (1.f - Neutral);
	}

	const float Loss = LossAtZero * (Neutral - Quality) / Neutral;
	return -FMath::Min(Loss, MaxLossPerMission);
}

int32 UReputationRules::TierOf(float Reputation) const
{
	int32 Tier = 0;

	for (const float Threshold : TierThresholds)
	{
		Tier += Reputation >= Threshold ? 1 : 0;
	}

	return Tier;
}

float UReputationRules::FloorOf(float Reputation) const
{
	float Floor = 0.f;

	for (const float Threshold : TierThresholds)
	{
		if (Reputation >= Threshold)
		{
			Floor = FMath::Max(Floor, Threshold);
		}
	}

	return Floor;
}

bool UReputationRules::GetNextThreshold(float Reputation, float& OutThreshold) const
{
	bool bFound = false;

	for (const float Threshold : TierThresholds)
	{
		if (Threshold > Reputation && (!bFound || Threshold < OutThreshold))
		{
			OutThreshold = Threshold;
			bFound = true;
		}
	}

	return bFound;
}

float UReputationRules::Apply(float Current, float Quality) const
{
	Current = FMath::Max(Current, 0.f);

	return FMath::Max(FloorOf(Current), Current + QualityToDelta(Quality));
}
