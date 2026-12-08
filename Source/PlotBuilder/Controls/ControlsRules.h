#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/**
 *  The rules of the key remapping screen. There is no engine object in them, so they are tested on hand-made rows: the controls
 *  subsystem gathers the rows from Enhanced Input, the widgets ask these functions, and nothing else decides whether a key is taken,
 *  reserved or can be swapped, or what Escape does.
 */
namespace ControlsRules
{
	/** A line of the list has two places for a key. */
	enum class ESlot : uint8
	{
		Primary,
		Alternate
	};

	/** One line of the list: an action and the two keys it can have. */
	struct FRow
	{
		FName Id;
		FKey Primary;
		FKey Alternate;

		/** Shown with the padlock (look, pause). Its keys cannot be changed, and it cannot give its key to another line. */
		bool bFixed = false;

		const FKey& GetKey(ESlot Slot) const { return Slot == ESlot::Primary ? Primary : Alternate; }
		void SetKey(ESlot Slot, const FKey& NewKey) { (Slot == ESlot::Primary ? Primary : Alternate) = NewKey; }
	};

	/** Two lines that may use the same key on purpose (Interact and Rotate right: the code turns Interact off in build mode). */
	struct FSharedPair
	{
		FName A;
		FName B;
	};

	enum class EBindResult : uint8
	{
		/** The key can go on that slot (or the slot can be cleared). */
		Ok,

		/** The slot already has that key. */
		Unchanged,

		/** The line is a fixed one. */
		Fixed,

		/** The key belongs to the game (the console, Escape). */
		Reserved,

		/** Another line uses the key. See FBindCheck::Conflicts. */
		Conflict,

		/** No line has that id. */
		UnknownRow
	};

	struct FBindCheck
	{
		EBindResult Result = EBindResult::Ok;

		/** The lines that use the key: others, and the line itself when it has the key on its other slot. Empty unless Result is Conflict. */
		TArray<FName> Conflicts;

		/** "Swap keys" is offered: exactly one line holds the key, and it is not a fixed one. */
		bool bCanSwap = false;
	};

	/**
	 *  What happens if this slot of this line is given NewKey (an invalid key clears the slot). Changes nothing. ConsoleKeys are the keys
	 *  that open the console on this machine, besides the tilde: the engine adds the one of the keyboard layout at start-up (the key left
	 *  of 1 on a French keyboard). They are kept for the console like the tilde.
	 */
	FBindCheck CheckBind(const TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot, const FKey& NewKey, const TArray<FKey>& ConsoleKeys = TArray<FKey>());

	/**
	 *  "Swap keys": the slot takes NewKey, and the line that had it takes what the slot held (nothing, if it was empty, so that line is
	 *  left without a key). False, and nothing changed, when CheckBind does not allow a swap.
	 */
	bool Swap(TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot, const FKey& NewKey);

	/** The line that shares this slot's key on purpose, or NAME_None. Drives the "Shared with ..." pill. */
	FName SharedWith(const TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot);

	/** How many lines the player can change have no key at all. The footer reads "2 actions have no key". */
	int32 CountWithoutKey(const TArray<FRow>& Rows);

	/**
	 *  Whether Key is one of the keys of a line: how a screen that closes on the key of its action decides. Row is null for a line that is not
	 *  known (the user settings are off), and then the default key decides. A known line that has no key matches nothing: Escape still closes.
	 */
	bool IsKeyOfLine(const FKey& Key, const FRow* Row, const FKey& DefaultKey);

	/** The key belongs to the game and no action can take it: Escape, the tilde, and the console keys of this machine. */
	bool IsReserved(const FKey& Key, const TArray<FKey>& ConsoleKeys = TArray<FKey>());

	/** What reserves it, to end "This key is reserved for ...": "the console", "pause and cancel". Empty for a key that is not reserved. */
	FString ReservedFor(const FKey& Key, const TArray<FKey>& ConsoleKeys = TArray<FKey>());

	/** The short name a list or a hint shows for a key: "Left click", "Wheel down", "Num +". Empty for no key. */
	FString KeyLabel(const FKey& Key);

	/**
	 *  The factor the look input is multiplied by, for a slider position from 0 to 1: 0.25 at the left end, 1 in the middle (the
	 *  default, so the game feels as it did before the setting existed) and 4 at the right end. Each half of the slider doubles the
	 *  speed twice, so the steps feel even. A position outside 0 to 1 is clamped.
	 */
	float LookScale(float Slider);

	/**
	 *  Whether a line of the list shows for what the player typed in the search box: the text, trimmed, is somewhere in the name of the
	 *  action, its group or its keys, whatever the case. An empty text shows every line.
	 */
	bool MatchesSearch(const FString& Query, const FString& Label, const FString& Category, const FString& Keys);

	/** What is open when Escape is pressed, from the top of the stack down. */
	struct FEscapeState
	{
		/** A key cap is waiting for a key. */
		bool bCapturingKey = false;

		/** A confirmation card is open (quit, reset). */
		bool bConfirmOpen = false;

		/** The Settings page of the pause menu is shown. */
		bool bSettingsOpen = false;

		/** The pause menu is open. */
		bool bPauseOpen = false;

		/** Another screen is open: the shop, the bag, the notebook, the terminal, the debrief. */
		bool bOtherScreenOpen = false;
	};

	enum class EEscapeAction : uint8
	{
		CancelCapture,
		CancelConfirm,
		BackToPauseMenu,
		ResumeGame,

		/** Another screen is open: it closes itself as it does today, and the pause does not open. */
		LetScreenHandle,
		OpenPause
	};

	/** What Escape does: one step at a time, the top of the stack first, and a press that closes something never opens the pause. */
	EEscapeAction ResolveEscape(const FEscapeState& State);
}
