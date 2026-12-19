#include "Progress/MilestoneRules.h"

#define LOCTEXT_NAMESPACE "Milestones"

namespace MilestoneRules
{
	namespace
	{
		constexpr float MilestonePerfectTolerance = 0.001f;

		/** Written to the save: never rename one, add a new one instead. */
		const TCHAR* MilestoneIdText(EMilestone Milestone)
		{
			switch (Milestone)
			{
			case EMilestone::FirstContract:      return TEXT("FirstContract");
			case EMilestone::FirstTool:          return TEXT("FirstTool");
			case EMilestone::PerfectMission:     return TEXT("PerfectMission");
			case EMilestone::Tier1:              return TEXT("Tier1");
			case EMilestone::FirstJackhammerJob: return TEXT("FirstJackhammerJob");
			case EMilestone::Tier2:              return TEXT("Tier2");
			case EMilestone::ParcelBought:       return TEXT("ParcelBought");
			case EMilestone::HomeVisited:        return TEXT("HomeVisited");
			default:                             return TEXT("");
			}
		}
	}

	bool IsFromTier(EMilestone Milestone)
	{
		return TierOf(Milestone) > 0;
	}

	int32 TierOf(EMilestone Milestone)
	{
		switch (Milestone)
		{
		case EMilestone::Tier1: return 1;
		case EMilestone::Tier2: return 2;
		default:                return 0;
		}
	}

	FName IdOf(EMilestone Milestone)
	{
		return FName(MilestoneIdText(Milestone));
	}

	EMilestone FromId(FName Id)
	{
		for (uint8 Index = 0; Index < static_cast<uint8>(EMilestone::Count); ++Index)
		{
			if (IdOf(static_cast<EMilestone>(Index)) == Id)
			{
				return static_cast<EMilestone>(Index);
			}
		}

		return EMilestone::Count;
	}

	FText TitleOf(EMilestone Milestone)
	{
		switch (Milestone)
		{
		case EMilestone::FirstContract:      return LOCTEXT("FirstContract", "Finish your first contract");
		case EMilestone::FirstTool:          return LOCTEXT("FirstTool", "Buy your first tool");
		case EMilestone::PerfectMission:     return LOCTEXT("PerfectMission", "Finish a contract with a perfect report");
		case EMilestone::Tier1:              return LOCTEXT("Tier1", "Reach tier 1: bigger houses");
		case EMilestone::FirstJackhammerJob: return LOCTEXT("FirstJackhammerJob", "Finish a contract using the jackhammer");
		case EMilestone::Tier2:              return LOCTEXT("Tier2", "Reach tier 2: the apartment block");
		case EMilestone::ParcelBought:       return LOCTEXT("ParcelBought", "Buy your parcel");
		case EMilestone::HomeVisited:        return LOCTEXT("HomeVisited", "Visit your home");
		default:                             return FText::GetEmpty();
		}
	}

	bool IsPerfect(float Quality)
	{
		return Quality >= 1.f - MilestonePerfectTolerance;
	}

	FView Build(const TSet<FName>& Stored, int32 Tier)
	{
		FView View;

		for (uint8 Index = 0; Index < static_cast<uint8>(EMilestone::Count); ++Index)
		{
			const EMilestone Milestone = static_cast<EMilestone>(Index);

			FRow& Row = View.Rows.AddDefaulted_GetRef();
			Row.Milestone = Milestone;
			Row.bReached = IsFromTier(Milestone) ? Tier >= TierOf(Milestone) : Stored.Contains(IdOf(Milestone));

			if (Row.bReached)
			{
				++View.ReachedCount;
			}
			else if (View.NextIndex == INDEX_NONE)
			{
				View.NextIndex = View.Rows.Num() - 1;
			}
		}

		return View;
	}

	FString NextText(const FView& View)
	{
		return View.IsComplete()
			? NSLOCTEXT("Milestones", "AllReached", "Every milestone is reached").ToString()
			: FText::Format(NSLOCTEXT("Milestones", "Next", "Next: {0}"), TitleOf(View.Rows[View.NextIndex].Milestone)).ToString();
	}

	FString CountText(const FView& View)
	{
		return FString::Printf(TEXT("%d / %d"), View.ReachedCount, View.Rows.Num());
	}

	FString ListText(const FView& View)
	{
		FString Text;

		for (int32 Index = 0; Index < View.Rows.Num(); ++Index)
		{
			const FRow& Row = View.Rows[Index];
			const TCHAR* Mark = Row.bReached ? TEXT("[x] ") : (Index == View.NextIndex ? TEXT("[>] ") : TEXT("[ ] "));

			Text += (Text.IsEmpty() ? TEXT("") : TEXT("\n"));
			Text += Mark + TitleOf(Row.Milestone).ToString();
		}

		return Text;
	}

	FString Describe(const FView& View)
	{
		FString Text = FString::Printf(TEXT("Milestones %d/%d"), View.ReachedCount, View.Rows.Num());

		Text += View.IsComplete()
			? FString(TEXT(", all reached"))
			: FString::Printf(TEXT(", next: %s"), *TitleOf(View.Rows[View.NextIndex].Milestone).ToString());

		FString Reached;

		for (const FRow& Row : View.Rows)
		{
			if (Row.bReached)
			{
				Reached += (Reached.IsEmpty() ? TEXT("") : TEXT(", ")) + IdOf(Row.Milestone).ToString();
			}
		}

		return Reached.IsEmpty() ? Text : Text + TEXT(" | ") + Reached;
	}
}

#undef LOCTEXT_NAMESPACE
