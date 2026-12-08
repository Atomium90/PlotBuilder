#pragma once

#include "CoreMinimal.h"

/**
 *  The rules of the Video and Audio pages: the ranges and steps of each setting, the list of resolutions, the countdown of the
 *  "Keep these display settings?" card, and the counts the rail and the footer show. There is no engine object in here, so the
 *  answers are tested on their own: the settings subsystem reads and applies the real values, and the widgets only draw what these
 *  functions say.
 */
namespace SettingsRules
{
	// ----- Ranges and steps -----

	/** Horizontal field of view, in degrees, one degree per step. The default is the value of the mockup, to be tuned in play. */
	constexpr int32 FieldOfViewMin = 70;
	constexpr int32 FieldOfViewMax = 110;
	constexpr int32 FieldOfViewDefault = 90;

	/** Volumes are shown and stored as whole percents. */
	constexpr int32 VolumeMin = 0;
	constexpr int32 VolumeMax = 100;
	constexpr int32 VolumeDefault = 100;

	/** The field of view for a value that may be fractional or out of range: rounded to the degree, then kept inside the range. */
	int32 ClampFieldOfView(float Degrees);

	/** The percent a volume factor (0 to 1) stands for: rounded, kept inside 0 to 100. */
	int32 VolumeToPercent(float Volume);

	/** The volume factor (0 to 1) a percent stands for. A percent outside 0 to 100 is clamped. */
	float PercentToVolume(int32 Percent);

	/** The frame caps the page offers, in the order of the list: 30, 60, 120, 144, then 0 for no cap. */
	const TArray<int32>& FrameCapOptions();

	/** A frame cap the page can show: one of the options as it is, 0 or less for no cap, anything else the closest capped option (a saved 100 shows as 120). */
	int32 NormalizeFrameCap(int32 Cap);

	/** The position of a frame cap in FrameCapOptions, after normalising it. */
	int32 FrameCapIndex(int32 Cap);

	/** "30", "144", "Unlimited". */
	FString FrameCapLabel(int32 Cap);

	// ----- Resolutions -----

	/**
	 *  The resolutions the dropdown shows: what the engine lists, without the empty or negative ones and the duplicates, plus the current
	 *  one when the engine does not list it (a window dragged to an odd size), largest first (width, then height). An invalid current
	 *  resolution is not added.
	 */
	TArray<FIntPoint> BuildResolutionList(const TArray<FIntPoint>& FromEngine, const FIntPoint& Current);

	/** The position of a resolution in a list, or INDEX_NONE. */
	int32 ResolutionIndex(const TArray<FIntPoint>& List, const FIntPoint& Resolution);

	/** "1920 x 1080". */
	FString ResolutionLabel(const FIntPoint& Resolution);

	// ----- The two pages' values -----

	enum class EWindowChoice : uint8
	{
		Fullscreen,
		Borderless,
		Windowed
	};

	/** What the Video page edits. */
	struct FVideoValues
	{
		FIntPoint Resolution = FIntPoint(1920, 1080);
		EWindowChoice Window = EWindowChoice::Borderless;
		/** Off by default, like the engine (r.VSync is 0 in its base configuration). */
		bool bVSync = false;

		/** 0 is no cap. */
		int32 FrameCap = 0;

		int32 FieldOfView = FieldOfViewDefault;

		bool operator==(const FVideoValues& Other) const;
		bool operator!=(const FVideoValues& Other) const { return !(*this == Other); }
	};

	/** What the Audio page edits, in percents. */
	struct FAudioValues
	{
		int32 Master = VolumeDefault;
		int32 Effects = VolumeDefault;

		/** The game goes silent when its window loses focus (the engine does this by default). */
		bool bMuteInBackground = true;

		bool operator==(const FAudioValues& Other) const;
		bool operator!=(const FAudioValues& Other) const { return !(*this == Other); }
	};

	/** What the Game page edits. */
	struct FGameValues
	{
		/** The controls card is open when a map starts. On by default. */
		bool bControlsReminder = true;

		bool operator==(const FGameValues& Other) const { return bControlsReminder == Other.bControlsReminder; }
		bool operator!=(const FGameValues& Other) const { return !(*this == Other); }
	};

	/** The values with every field made valid: field of view and volumes clamped, frame cap normalised. Resolution and window are kept. */
	FVideoValues Sanitized(const FVideoValues& Values);
	FAudioValues Sanitized(const FAudioValues& Values);

	/**
	 *  How many settings differ between two sets of values, one per field. It answers both counts: "N changed" compares the values with
	 *  the defaults (the orange dot of the rail), and "N changes not applied" compares the edited values with the applied ones.
	 */
	int32 CountDifferences(const FVideoValues& A, const FVideoValues& B);
	int32 CountDifferences(const FAudioValues& A, const FAudioValues& B);
	int32 CountDifferences(const FGameValues& A, const FGameValues& B);

	/** "No changes", "1 change", "3 changes". Used by both counts, with their own suffix added by the widget. */
	FString ChangeCountLabel(int32 Count);

	// ----- "Start a new game" -----

	/**
	 *  The two cards that stand between the player and the erasing: the first says what is erased, the second says it cannot be undone.
	 *  Only a "yes" on the second card erases. Escape or "Cancel" on either closes the flow and nothing is touched. Pure state: the pause
	 *  menu draws the card of Step and calls Advance on every "yes".
	 */
	struct FNewGameFlow
	{
		enum class EStep : uint8
		{
			/** No card. */
			Closed,

			/** "Start a new game?": what is erased. */
			First,

			/** "Are you sure?": it cannot be undone. */
			Second
		};

		EStep Step = EStep::Closed;

		/** Opens the first card, from any state (a flow cut short starts again from the first card). */
		void Open() { Step = EStep::First; }

		/** "Yes" on the open card. The first card leads to the second (false); the second one is the answer that erases (true, the flow closes). With no card open nothing happens (false). */
		bool Advance();

		/** "Cancel" or Escape. */
		void Cancel() { Step = EStep::Closed; }

		bool IsOpen() const { return Step != EStep::Closed; }
	};

	/** What a new game erases, as the first card says it: the money, the tools, the parcel and the house. The settings and the keys stay. */
	FString NewGameErases();

	// ----- The "Keep these display settings?" countdown -----

	/**
	 *  The card that follows a resolution or window change. It counts down from StartSeconds; if the player does nothing (or cancels)
	 *  the old settings come back. Pure state: the settings subsystem calls Tick every frame while it is pending and acts when the
	 *  state changes to Confirmed or Reverted.
	 */
	struct FKeepCountdown
	{
		enum class EState : uint8
		{
			/** No card. */
			Idle,

			/** The card is open and counting down. */
			Pending,

			/** The player kept the new settings. */
			Confirmed,

			/** The player cancelled, or the time ran out: the old settings come back. */
			Reverted
		};

		static constexpr float StartSeconds = 12.f;

		EState State = EState::Idle;
		float Remaining = 0.f;

		/** Opens the card, from any state, with the full time. */
		void Start();

		/** Time passes. Only a pending card counts down; it is reverted the moment the time reaches 0 (exactly 0 included). A negative step is ignored. */
		void Tick(float DeltaSeconds);

		/** "Keep": true if the card was pending, which is when the new settings are kept. After the expiry or a cancel it does nothing and returns false. */
		bool Confirm();

		/** "Revert" or Escape: true if the card was pending. Does nothing and returns false otherwise. */
		bool Cancel();

		bool IsPending() const { return State == EState::Pending; }

		/** The whole seconds the card shows: 12, 11, ... 1, never 0 while pending (a partial second counts as a whole one). 0 when no card is pending. */
		int32 SecondsShown() const;
	};
}
