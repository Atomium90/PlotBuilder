#include "Controls/SettingsRules.h"

namespace SettingsRules
{
	int32 ClampFieldOfView(float Degrees)
	{
		return FMath::Clamp(FMath::RoundToInt(Degrees), FieldOfViewMin, FieldOfViewMax);
	}

	int32 VolumeToPercent(float Volume)
	{
		return FMath::Clamp(FMath::RoundToInt(Volume * 100.f), VolumeMin, VolumeMax);
	}

	float PercentToVolume(int32 Percent)
	{
		return FMath::Clamp(Percent, VolumeMin, VolumeMax) / 100.f;
	}

	const TArray<int32>& FrameCapOptions()
	{
		static const TArray<int32> Options = { 30, 60, 120, 144, 0 };
		return Options;
	}

	int32 NormalizeFrameCap(int32 Cap)
	{
		if (Cap <= 0)
		{
			return 0;
		}

		// The closest capped option; on a tie the lower one, so the result never depends on the order of the list.
		int32 Best = 0;
		int32 BestDistance = MAX_int32;
		for (const int32 Option : FrameCapOptions())
		{
			if (Option <= 0)
			{
				continue;
			}

			const int32 Distance = FMath::Abs(Option - Cap);
			if (Distance < BestDistance || (Distance == BestDistance && Option < Best))
			{
				Best = Option;
				BestDistance = Distance;
			}
		}
		return Best;
	}

	int32 FrameCapIndex(int32 Cap)
	{
		return FrameCapOptions().IndexOfByKey(NormalizeFrameCap(Cap));
	}

	FString FrameCapLabel(int32 Cap)
	{
		const int32 Normalized = NormalizeFrameCap(Cap);
		return Normalized > 0 ? FString::FromInt(Normalized) : FString(TEXT("Unlimited"));
	}

	TArray<FIntPoint> BuildResolutionList(const TArray<FIntPoint>& FromEngine, const FIntPoint& Current)
	{
		TArray<FIntPoint> List;

		for (const FIntPoint& Resolution : FromEngine)
		{
			if (Resolution.X > 0 && Resolution.Y > 0)
			{
				List.AddUnique(Resolution);
			}
		}

		if (Current.X > 0 && Current.Y > 0)
		{
			List.AddUnique(Current);
		}

		List.Sort([](const FIntPoint& A, const FIntPoint& B)
		{
			return A.X != B.X ? A.X > B.X : A.Y > B.Y;
		});

		return List;
	}

	int32 ResolutionIndex(const TArray<FIntPoint>& List, const FIntPoint& Resolution)
	{
		return List.IndexOfByKey(Resolution);
	}

	FString ResolutionLabel(const FIntPoint& Resolution)
	{
		return FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y);
	}

	bool FVideoValues::operator==(const FVideoValues& Other) const
	{
		return Resolution == Other.Resolution
			&& Window == Other.Window
			&& bVSync == Other.bVSync
			&& FrameCap == Other.FrameCap
			&& FieldOfView == Other.FieldOfView;
	}

	bool FAudioValues::operator==(const FAudioValues& Other) const
	{
		return Master == Other.Master
			&& Effects == Other.Effects
			&& bMuteInBackground == Other.bMuteInBackground;
	}

	FVideoValues Sanitized(const FVideoValues& Values)
	{
		FVideoValues Result = Values;
		Result.FieldOfView = ClampFieldOfView(static_cast<float>(Values.FieldOfView));
		Result.FrameCap = NormalizeFrameCap(Values.FrameCap);
		return Result;
	}

	FAudioValues Sanitized(const FAudioValues& Values)
	{
		FAudioValues Result = Values;
		Result.Master = FMath::Clamp(Values.Master, VolumeMin, VolumeMax);
		Result.Effects = FMath::Clamp(Values.Effects, VolumeMin, VolumeMax);
		return Result;
	}

	int32 CountDifferences(const FVideoValues& A, const FVideoValues& B)
	{
		int32 Count = 0;
		Count += A.Resolution != B.Resolution ? 1 : 0;
		Count += A.Window != B.Window ? 1 : 0;
		Count += A.bVSync != B.bVSync ? 1 : 0;
		Count += A.FrameCap != B.FrameCap ? 1 : 0;
		Count += A.FieldOfView != B.FieldOfView ? 1 : 0;
		return Count;
	}

	int32 CountDifferences(const FAudioValues& A, const FAudioValues& B)
	{
		int32 Count = 0;
		Count += A.Master != B.Master ? 1 : 0;
		Count += A.Effects != B.Effects ? 1 : 0;
		Count += A.bMuteInBackground != B.bMuteInBackground ? 1 : 0;
		return Count;
	}

	int32 CountDifferences(const FGameValues& A, const FGameValues& B)
	{
		return A.bControlsReminder != B.bControlsReminder ? 1 : 0;
	}

	bool FNewGameFlow::Advance()
	{
		switch (Step)
		{
		case EStep::First:
			Step = EStep::Second;
			return false;

		case EStep::Second:
			Step = EStep::Closed;
			return true;

		default:
			return false;
		}
	}

	FString NewGameErases()
	{
		return TEXT("money, tools, parcel and house");
	}

	FString ChangeCountLabel(int32 Count)
	{
		if (Count <= 0)
		{
			return TEXT("No changes");
		}
		return Count == 1 ? FString(TEXT("1 change")) : FString::Printf(TEXT("%d changes"), Count);
	}

	void FKeepCountdown::Start()
	{
		State = EState::Pending;
		Remaining = StartSeconds;
	}

	void FKeepCountdown::Tick(float DeltaSeconds)
	{
		if (State != EState::Pending || DeltaSeconds <= 0.f)
		{
			return;
		}

		Remaining -= DeltaSeconds;
		if (Remaining <= 0.f)
		{
			Remaining = 0.f;
			State = EState::Reverted;
		}
	}

	bool FKeepCountdown::Confirm()
	{
		if (State != EState::Pending)
		{
			return false;
		}

		State = EState::Confirmed;
		return true;
	}

	bool FKeepCountdown::Cancel()
	{
		if (State != EState::Pending)
		{
			return false;
		}

		State = EState::Reverted;
		return true;
	}

	int32 FKeepCountdown::SecondsShown() const
	{
		return State == EState::Pending ? FMath::Max(1, FMath::CeilToInt(Remaining)) : 0;
	}
}
