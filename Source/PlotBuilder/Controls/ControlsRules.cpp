#include "Controls/ControlsRules.h"

namespace ControlsRules
{
	namespace Private
	{
		const FRow* FindRowById(const TArray<FRow>& Rows, FName RowId)
		{
			return Rows.FindByPredicate([RowId](const FRow& Row) { return Row.Id == RowId; });
		}

		FRow* FindRowById(TArray<FRow>& Rows, FName RowId)
		{
			return Rows.FindByPredicate([RowId](const FRow& Row) { return Row.Id == RowId; });
		}

		bool AreShared(const TArray<FSharedPair>& Shared, FName First, FName Second)
		{
			for (const FSharedPair& Pair : Shared)
			{
				if ((Pair.A == First && Pair.B == Second) || (Pair.A == Second && Pair.B == First))
				{
					return true;
				}
			}

			return false;
		}
	}

	FBindCheck CheckBind(const TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot, const FKey& NewKey, const TArray<FKey>& ConsoleKeys)
	{
		FBindCheck Check;

		const FRow* Edited = Private::FindRowById(Rows, RowId);
		if (!Edited)
		{
			Check.Result = EBindResult::UnknownRow;
			return Check;
		}

		if (Edited->bFixed)
		{
			Check.Result = EBindResult::Fixed;
			return Check;
		}

		if (Edited->GetKey(Slot) == NewKey)
		{
			Check.Result = EBindResult::Unchanged;
			return Check;
		}

		// Clearing a slot is always allowed.
		if (!NewKey.IsValid())
		{
			return Check;
		}

		if (IsReserved(NewKey, ConsoleKeys))
		{
			Check.Result = EBindResult::Reserved;
			return Check;
		}

		for (const FRow& Row : Rows)
		{
			const bool bHoldsKey = Row.Primary == NewKey || Row.Alternate == NewKey;
			if (!bHoldsKey)
			{
				continue;
			}

			if (Row.Id != RowId && Private::AreShared(Shared, RowId, Row.Id))
			{
				continue;
			}

			// The edited slot itself does not hold NewKey (Unchanged was handled), so a hit on the edited line is its other slot.
			Check.Conflicts.AddUnique(Row.Id);
		}

		if (Check.Conflicts.IsEmpty())
		{
			return Check;
		}

		Check.Result = EBindResult::Conflict;

		const FRow* Holder = Check.Conflicts.Num() == 1 ? Private::FindRowById(Rows, Check.Conflicts[0]) : nullptr;
		Check.bCanSwap = Holder && !Holder->bFixed;

		return Check;
	}

	bool Swap(TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot, const FKey& NewKey)
	{
		const FBindCheck Check = CheckBind(Rows, Shared, RowId, Slot, NewKey);
		if (!Check.bCanSwap)
		{
			return false;
		}

		FRow* Edited = Private::FindRowById(Rows, RowId);
		FRow* Holder = Private::FindRowById(Rows, Check.Conflicts[0]);
		check(Edited && Holder);

		const ESlot HolderSlot = Holder->Primary == NewKey ? ESlot::Primary : ESlot::Alternate;
		const FKey OldKey = Edited->GetKey(Slot);

		// Edited and Holder may be the same line (the key was on its other slot): the two slots trade places.
		Edited->SetKey(Slot, NewKey);
		Holder->SetKey(HolderSlot, OldKey);

		return true;
	}

	FName SharedWith(const TArray<FRow>& Rows, const TArray<FSharedPair>& Shared, FName RowId, ESlot Slot)
	{
		const FRow* Edited = Private::FindRowById(Rows, RowId);
		if (!Edited || !Edited->GetKey(Slot).IsValid())
		{
			return NAME_None;
		}

		const FKey SlotKey = Edited->GetKey(Slot);
		for (const FRow& Row : Rows)
		{
			if (Row.Id != RowId && Private::AreShared(Shared, RowId, Row.Id) && (Row.Primary == SlotKey || Row.Alternate == SlotKey))
			{
				return Row.Id;
			}
		}

		return NAME_None;
	}

	int32 CountWithoutKey(const TArray<FRow>& Rows)
	{
		int32 Count = 0;
		for (const FRow& Row : Rows)
		{
			if (!Row.bFixed && !Row.Primary.IsValid() && !Row.Alternate.IsValid())
			{
				++Count;
			}
		}

		return Count;
	}

	bool IsKeyOfLine(const FKey& Key, const FRow* Row, const FKey& DefaultKey)
	{
		if (!Key.IsValid())
		{
			return false;
		}

		if (!Row)
		{
			return Key == DefaultKey;
		}

		return Row->Primary == Key || Row->Alternate == Key;
	}

	bool IsReserved(const FKey& Key, const TArray<FKey>& ConsoleKeys)
	{
		return Key == EKeys::Tilde || Key == EKeys::Escape || ConsoleKeys.Contains(Key);
	}

	FString ReservedFor(const FKey& Key, const TArray<FKey>& ConsoleKeys)
	{
		if (Key == EKeys::Tilde || ConsoleKeys.Contains(Key))
		{
			return TEXT("the console");
		}

		if (Key == EKeys::Escape)
		{
			return TEXT("pause and cancel");
		}

		return FString();
	}

	bool MatchesSearch(const FString& Query, const FString& Label, const FString& Category, const FString& Keys)
	{
		const FString Wanted = Query.TrimStartAndEnd();

		return Wanted.IsEmpty()
			|| Label.Contains(Wanted, ESearchCase::IgnoreCase)
			|| Category.Contains(Wanted, ESearchCase::IgnoreCase)
			|| Keys.Contains(Wanted, ESearchCase::IgnoreCase);
	}

	FString KeyLabel(const FKey& Key)
	{
		if (!Key.IsValid())
		{
			return FString();
		}

		struct FShortName
		{
			const FKey* ForKey;
			const TCHAR* Text;
		};

		static const FShortName ShortNames[] =
		{
			{ &EKeys::LeftMouseButton, TEXT("Left click") },
			{ &EKeys::RightMouseButton, TEXT("Right click") },
			{ &EKeys::MiddleMouseButton, TEXT("Middle click") },
			{ &EKeys::ThumbMouseButton, TEXT("Mouse 4") },
			{ &EKeys::ThumbMouseButton2, TEXT("Mouse 5") },
			{ &EKeys::MouseScrollUp, TEXT("Wheel up") },
			{ &EKeys::MouseScrollDown, TEXT("Wheel down") },
			{ &EKeys::Left, TEXT("Left arrow") },
			{ &EKeys::Right, TEXT("Right arrow") },
			{ &EKeys::Up, TEXT("Up arrow") },
			{ &EKeys::Down, TEXT("Down arrow") },
			{ &EKeys::SpaceBar, TEXT("Space") },
			{ &EKeys::Escape, TEXT("Esc") },
			{ &EKeys::Add, TEXT("Num +") },
			{ &EKeys::Subtract, TEXT("Num -") },
			{ &EKeys::Multiply, TEXT("Num *") },
			{ &EKeys::Divide, TEXT("Num /") },
			{ &EKeys::Decimal, TEXT("Num .") }
		};

		for (const FShortName& Entry : ShortNames)
		{
			if (*Entry.ForKey == Key)
			{
				return Entry.Text;
			}
		}

		return Key.GetDisplayName(false).ToString();
	}

	float LookScale(float Slider)
	{
		// 4 to the power of (-1 .. +1): 0.25, 1, 4.
		return FMath::Pow(4.f, (FMath::Clamp(Slider, 0.f, 1.f) - 0.5f) * 2.f);
	}

	EEscapeAction ResolveEscape(const FEscapeState& State)
	{
		if (State.bCapturingKey)
		{
			return EEscapeAction::CancelCapture;
		}

		if (State.bConfirmOpen)
		{
			return EEscapeAction::CancelConfirm;
		}

		if (State.bSettingsOpen)
		{
			return EEscapeAction::BackToPauseMenu;
		}

		if (State.bPauseOpen)
		{
			return EEscapeAction::ResumeGame;
		}

		if (State.bOtherScreenOpen)
		{
			return EEscapeAction::LetScreenHandle;
		}

		return EEscapeAction::OpenPause;
	}
}
