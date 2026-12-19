#pragma once

#include "CoreMinimal.h"

/**
 *  The career milestones (GDD §11.5): eight markers the PC shows, one of them as "next". A milestone pays nothing and unlocks nothing.
 *  The rules are plain functions of two things, the ids the save has kept and the board's tier, so what the PC says is tested without
 *  a level. The two tier milestones are not kept: they are read from the tier, which the reputation already decides and which cannot go
 *  back under a threshold once reached (the floor of each tier). The six others are facts nothing else keeps, so the save holds them.
 */
namespace MilestoneRules
{
	/** In the order the PC lists them, which is also the order of "next". */
	enum class EMilestone : uint8
	{
		FirstContract,
		FirstTool,
		PerfectMission,
		Tier1,
		FirstJackhammerJob,
		Tier2,
		ParcelBought,
		HomeVisited,
		Count
	};

	/** Whether this milestone is read from the tier (true) or kept in the save (false). */
	bool IsFromTier(EMilestone Milestone);

	/** The tier a tier milestone stands for (1 or 2), 0 for the others. */
	int32 TierOf(EMilestone Milestone);

	/** The id the save keeps, such as "FirstContract". Stable: it is written to disk. */
	FName IdOf(EMilestone Milestone);

	/** The milestone with that id, or Count when there is none (an id from a later version of the game). */
	EMilestone FromId(FName Id);

	/** The line the PC shows: what to do, in a few words. */
	FText TitleOf(EMilestone Milestone);

	/** A mission is perfect when its Quality is 1: Completion at 100% and no penalty. Compared with a small tolerance, not with equality, because Quality is a product of floats. */
	bool IsPerfect(float Quality);

	/** One line of the PC's list. */
	struct FRow
	{
		EMilestone Milestone = EMilestone::Count;
		bool bReached = false;
	};

	/** What the PC draws: every milestone in order, which is reached, and the first one that is not. */
	struct FView
	{
		TArray<FRow> Rows;

		/** Index in Rows of the next milestone, or INDEX_NONE when all are reached. */
		int32 NextIndex = INDEX_NONE;

		int32 ReachedCount = 0;

		bool IsComplete() const { return NextIndex == INDEX_NONE; }
	};

	/** Stored is what the save kept, Tier is the board's tier now. */
	FView Build(const TSet<FName>& Stored, int32 Tier);

	/** "Next: Buy your first tool", or "Every milestone is reached" when there is none left. What the PC shows at the top of its career page. */
	FString NextText(const FView& View);

	/** "3 / 8". */
	FString CountText(const FView& View);

	/** One line per milestone, in order: "[x] " reached, "[>] " the next one, "[ ] " the ones after it. What the PC lists. */
	FString ListText(const FView& View);

	/** One line for the log and pb.Milestones: "3/8, next: ...", then the reached ids. */
	FString Describe(const FView& View);
}
