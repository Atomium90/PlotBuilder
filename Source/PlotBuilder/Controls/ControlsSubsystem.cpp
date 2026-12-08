#include "Controls/ControlsSubsystem.h"
#include "Controls/PlayerSettingsSave.h"
#include "Controls/SettingsSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Debug/DebugDisplay.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "PlotBuilder.h"
#include "UserSettings/EnhancedInputUserSettings.h"

namespace
{
	EPlayerMappableKeySlot ControlsSlotToEngine(ControlsRules::ESlot Slot)
	{
		return Slot == ControlsRules::ESlot::Primary ? EPlayerMappableKeySlot::First : EPlayerMappableKeySlot::Second;
	}

	/** The lines that may use the same key on purpose: the code turns Interact off in build mode, where E turns the piece. */
	const TArray<ControlsRules::FSharedPair>& ControlsSharedPairs()
	{
		static const TArray<ControlsRules::FSharedPair> Pairs = { { FName(TEXT("Interact")), FName(TEXT("Build_RotateRight")) } };
		return Pairs;
	}

	/** The groups in the order the screen shows them (the display category set on each marked mapping). */
	const TCHAR* const ControlsGroupOrder[] = { TEXT("Move"), TEXT("Tools"), TEXT("Menus"), TEXT("Build mode") };

	/** Lines the list shows but the player cannot change: the look is the mouse, and Escape is reserved. Each goes at the end of its group. */
	struct FControlsFixedLine
	{
		const TCHAR* Id;
		const TCHAR* Label;
		const TCHAR* Category;
		const TCHAR* KeyText;
	};

	const FControlsFixedLine ControlsFixedLines[] =
	{
		{ TEXT("Look"), TEXT("Look"), TEXT("Move"), TEXT("Mouse") },
		{ TEXT("Pause"), TEXT("Pause"), TEXT("Menus"), TEXT("Esc") }
	};

	/** The player's key in a slot of a line, read without touching the profile (the engine's own lookup adds an empty line for an unknown name). */
	const FPlayerKeyMapping* ControlsFindMapping(const UEnhancedPlayerMappableKeyProfile& Profile, FName Id, EPlayerMappableKeySlot Slot)
	{
		const FKeyMappingRow* Row = Profile.FindKeyMappingRow(Id);

		if (!Row)
		{
			return nullptr;
		}

		for (const FPlayerKeyMapping& Mapping : Row->Mappings)
		{
			if (Mapping.GetSlot() == Slot)
			{
				return &Mapping;
			}
		}

		return nullptr;
	}

	FString ControlsKeyOrDash(const FKey& Key)
	{
		return Key.IsValid() ? ControlsRules::KeyLabel(Key) : FString(TEXT("-"));
	}
}

void UControlsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	// The engine's settings object is made by the Enhanced Input subsystem of the same player: it has to exist first.
	Collection.InitializeDependency<UEnhancedInputLocalPlayerSubsystem>();

	Super::Initialize(Collection);

	// The settings slot has one owner, the game instance's settings subsystem (made before any local player): the mouse is read from its object.
	if (const USettingsSubsystem* Settings = GetSettings())
	{
		MouseSettings = Settings->GetSave();
	}

	// Without it (it cannot be missing in a game) the mouse settings live in memory only.
	if (!MouseSettings)
	{
		MouseSettings = Cast<UPlayerSettingsSave>(UGameplayStatics::CreateSaveGameObject(UPlayerSettingsSave::StaticClass()));
	}

	// The engine makes the user settings later, when the player controller is set: this is told when it has.
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->OnPostUserSettingsInitialized.AddUniqueDynamic(this, &UControlsSubsystem::HandleInputSettingsReady);
	}
}

void UControlsSubsystem::Deinitialize()
{
	if (UEnhancedInputUserSettings* InputSettings = GetInputSettings())
	{
		InputSettings->OnSettingsChanged.RemoveDynamic(this, &UControlsSubsystem::HandleInputSettingsChanged);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->OnPostUserSettingsInitialized.RemoveDynamic(this, &UControlsSubsystem::HandleInputSettingsReady);
	}

	Super::Deinitialize();
}

UControlsSubsystem* UControlsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const ULocalPlayer* LocalPlayer = World ? World->GetFirstLocalPlayerFromController() : nullptr;

	return ULocalPlayer::GetSubsystem<UControlsSubsystem>(LocalPlayer);
}

UControlsSubsystem* UControlsSubsystem::ForController(const APlayerController* Controller)
{
	return ULocalPlayer::GetSubsystem<UControlsSubsystem>(Controller ? Controller->GetLocalPlayer() : nullptr);
}

UEnhancedInputUserSettings* UControlsSubsystem::GetInputSettings() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);

	return Input ? Input->GetUserSettings() : nullptr;
}

USettingsSubsystem* UControlsSubsystem::GetSettings() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<USettingsSubsystem>() : nullptr;
}

bool UControlsSubsystem::IsEnabled() const
{
	return GetInputSettings() != nullptr;
}

void UControlsSubsystem::AddContexts(const TArray<UInputMappingContext*>& Contexts)
{
	for (const UInputMappingContext* Context : Contexts)
	{
		if (!Context)
		{
			continue;
		}

		KnownContexts.AddUnique(Context);

		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (Mapping.IsPlayerMappable())
			{
				LineOrder.AddUnique(Mapping.GetMappingName());
			}
		}
	}

	RegisterContexts();
}

void UControlsSubsystem::RegisterContexts()
{
	UEnhancedInputUserSettings* InputSettings = GetInputSettings();

	if (!InputSettings || KnownContexts.IsEmpty())
	{
		return;
	}

	InputSettings->OnSettingsChanged.AddUniqueDynamic(this, &UControlsSubsystem::HandleInputSettingsChanged);

	for (const UInputMappingContext* Context : KnownContexts)
	{
		InputSettings->RegisterInputMappingContext(Context);
	}

	// A key the player changed in an earlier session is loaded with the settings: telling them changed makes the input use it now.
	InputSettings->OnSettingsChanged.Broadcast(InputSettings);
}

void UControlsSubsystem::HandleInputSettingsReady(const UEnhancedInputUserSettings* /*Ready*/)
{
	RegisterContexts();
}

TArray<FControlsLine> UControlsSubsystem::GetLines() const
{
	TArray<FControlsLine> Lines;

	const UEnhancedInputUserSettings* InputSettings = GetInputSettings();
	const UEnhancedPlayerMappableKeyProfile* Profile = InputSettings ? InputSettings->GetActiveKeyProfile() : nullptr;

	if (!Profile)
	{
		return Lines;
	}

	// A line the contexts did not announce (a context added somewhere else) goes last, by name, so none is hidden.
	TArray<FName> Ids = LineOrder;
	TArray<FName> Others;

	for (const TPair<FName, FKeyMappingRow>& Pair : Profile->GetPlayerMappingRows())
	{
		if (Pair.Value.HasAnyMappings() && !Ids.Contains(Pair.Key))
		{
			Others.Add(Pair.Key);
		}
	}

	Others.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	Ids.Append(Others);

	for (const FName& Id : Ids)
	{
		const FPlayerKeyMapping* First = ControlsFindMapping(*Profile, Id, EPlayerMappableKeySlot::First);
		const FPlayerKeyMapping* Second = ControlsFindMapping(*Profile, Id, EPlayerMappableKeySlot::Second);

		if (!First && !Second)
		{
			continue;
		}

		const FPlayerKeyMapping& Source = First ? *First : *Second;

		FControlsLine Line;
		Line.Row.Id = Id;
		Line.Label = Source.GetDisplayName();
		Line.Category = Source.GetDisplayCategory();

		if (First)
		{
			Line.Row.Primary = First->GetCurrentKey();
			Line.DefaultPrimary = First->GetDefaultKey();
		}

		if (Second)
		{
			Line.Row.Alternate = Second->GetCurrentKey();
			Line.DefaultAlternate = Second->GetDefaultKey();
		}

		Line.bChanged = Line.Row.Primary != Line.DefaultPrimary || Line.Row.Alternate != Line.DefaultAlternate;
		Lines.Add(MoveTemp(Line));
	}

	// The lines are listed by group, in the order of the screen. The contexts do not follow it (the menu keys are in all three), so the
	// groups are put in order here, and a group this list does not know comes after them. Inside a group the order is the contexts'.
	TArray<FString> Groups;

	for (const TCHAR* Known : ControlsGroupOrder)
	{
		Groups.Add(Known);
	}

	for (const FControlsLine& Line : Lines)
	{
		Groups.AddUnique(Line.Category.ToString());
	}

	TArray<FControlsLine> Sorted;

	for (const FString& Group : Groups)
	{
		for (const FControlsLine& Line : Lines)
		{
			if (Line.Category.ToString() == Group)
			{
				Sorted.Add(Line);
			}
		}
	}

	Lines = MoveTemp(Sorted);

	for (const FControlsFixedLine& Fixed : ControlsFixedLines)
	{
		FControlsLine Line;
		Line.Row.Id = FName(Fixed.Id);
		Line.Row.bFixed = true;
		Line.Label = FText::FromString(Fixed.Label);
		Line.Category = FText::FromString(Fixed.Category);
		Line.FixedKeyText = FText::FromString(Fixed.KeyText);

		int32 InsertAt = INDEX_NONE;

		for (int32 Index = 0; Index < Lines.Num(); ++Index)
		{
			if (Lines[Index].Category.ToString() == Fixed.Category)
			{
				InsertAt = Index + 1;
			}
		}

		if (InsertAt == INDEX_NONE)
		{
			Lines.Add(MoveTemp(Line));
		}
		else
		{
			Lines.Insert(MoveTemp(Line), InsertAt);
		}
	}

	return Lines;
}

TArray<ControlsRules::FRow> UControlsSubsystem::GetRows() const
{
	TArray<ControlsRules::FRow> Rows;

	for (const FControlsLine& Line : GetLines())
	{
		Rows.Add(Line.Row);
	}

	return Rows;
}

FKey UControlsSubsystem::GetKey(FName Id, ControlsRules::ESlot Slot) const
{
	const UEnhancedInputUserSettings* InputSettings = GetInputSettings();
	const UEnhancedPlayerMappableKeyProfile* Profile = InputSettings ? InputSettings->GetActiveKeyProfile() : nullptr;
	const FPlayerKeyMapping* Mapping = Profile ? ControlsFindMapping(*Profile, Id, ControlsSlotToEngine(Slot)) : nullptr;

	return Mapping ? Mapping->GetCurrentKey() : FKey();
}

bool UControlsSubsystem::IsKeyOf(FName Id, const FKey& Key, const FKey& DefaultKey) const
{
	const UEnhancedInputUserSettings* InputSettings = GetInputSettings();
	const UEnhancedPlayerMappableKeyProfile* Profile = InputSettings ? InputSettings->GetActiveKeyProfile() : nullptr;
	const FPlayerKeyMapping* First = Profile ? ControlsFindMapping(*Profile, Id, EPlayerMappableKeySlot::First) : nullptr;
	const FPlayerKeyMapping* Second = Profile ? ControlsFindMapping(*Profile, Id, EPlayerMappableKeySlot::Second) : nullptr;

	// A line the settings do not know (they are off, or the id is wrong): the default key decides.
	if (!First && !Second)
	{
		return ControlsRules::IsKeyOfLine(Key, nullptr, DefaultKey);
	}

	ControlsRules::FRow Row;
	Row.Id = Id;
	Row.Primary = First ? First->GetCurrentKey() : FKey();
	Row.Alternate = Second ? Second->GetCurrentKey() : FKey();

	return ControlsRules::IsKeyOfLine(Key, &Row, DefaultKey);
}

bool UControlsSubsystem::WidgetKeyIs(const UUserWidget* Widget, FName Id, const FKey& Key, const FKey& DefaultKey)
{
	const UControlsSubsystem* Controls = Widget ? ULocalPlayer::GetSubsystem<UControlsSubsystem>(Widget->GetOwningLocalPlayer()) : nullptr;

	return Controls ? Controls->IsKeyOf(Id, Key, DefaultKey) : ControlsRules::IsKeyOfLine(Key, nullptr, DefaultKey);
}

FString UControlsSubsystem::GetKeyText(FName Id) const
{
	const FKey Primary = GetKey(Id, ControlsRules::ESlot::Primary);

	return ControlsRules::KeyLabel(Primary.IsValid() ? Primary : GetKey(Id, ControlsRules::ESlot::Alternate));
}

FString UControlsSubsystem::KeyTextOf(const UObject* WorldContext, FName Id, const FString& DefaultText)
{
	const UControlsSubsystem* Controls = Get(WorldContext);

	if (!Controls || !Controls->IsEnabled())
	{
		return DefaultText;
	}

	const FString Key = Controls->GetKeyText(Id);

	return Key.IsEmpty() ? FString(TEXT("-")) : Key;
}

FText UControlsSubsystem::FollowKey(const UObject* WorldContext, FName Id, const FString& DefaultText, const FText& Text)
{
	const FString Key = KeyTextOf(WorldContext, Id, DefaultText);
	const FString Token = FString::Printf(TEXT("[%s]"), *DefaultText);
	const FString Written = Text.ToString();

	if (Key == DefaultText || !Written.Contains(Token))
	{
		return Text;
	}

	return FText::FromString(Written.Replace(*Token, *FString::Printf(TEXT("[%s]"), *Key)));
}

FName UControlsSubsystem::SharedWith(FName Id, ControlsRules::ESlot Slot) const
{
	return ControlsRules::SharedWith(GetRows(), ControlsSharedPairs(), Id, Slot);
}

int32 UControlsSubsystem::CountWithoutKey() const
{
	return ControlsRules::CountWithoutKey(GetRows());
}

ControlsRules::FBindCheck UControlsSubsystem::CheckBind(FName Id, ControlsRules::ESlot Slot, const FKey& Key) const
{
	// The console keys are the engine's list: the tilde, and the key of the keyboard layout that it adds at start-up (the key left of 1 on a French keyboard).
	return ControlsRules::CheckBind(GetRows(), ControlsSharedPairs(), Id, Slot, Key, GetDefault<UInputSettings>()->ConsoleKeys);
}

FString UControlsSubsystem::ReservedFor(const FKey& Key) const
{
	return ControlsRules::ReservedFor(Key, GetDefault<UInputSettings>()->ConsoleKeys);
}

ControlsRules::FBindCheck UControlsSubsystem::TryBind(FName Id, ControlsRules::ESlot Slot, const FKey& Key)
{
	const ControlsRules::FBindCheck Check = CheckBind(Id, Slot, Key);

	if (Check.Result == ControlsRules::EBindResult::Ok)
	{
		++BatchDepth;
		ApplyKey(Id, Slot, Key);
		--BatchDepth;

		Commit();
	}

	return Check;
}

bool UControlsSubsystem::SwapKeys(FName Id, ControlsRules::ESlot Slot, const FKey& Key)
{
	const TArray<ControlsRules::FRow> Before = GetRows();
	TArray<ControlsRules::FRow> After = Before;

	if (!ControlsRules::Swap(After, ControlsSharedPairs(), Id, Slot, Key))
	{
		return false;
	}

	++BatchDepth;

	for (int32 Index = 0; Index < After.Num(); ++Index)
	{
		if (After[Index].Primary != Before[Index].Primary)
		{
			ApplyKey(After[Index].Id, ControlsRules::ESlot::Primary, After[Index].Primary);
		}

		if (After[Index].Alternate != Before[Index].Alternate)
		{
			ApplyKey(After[Index].Id, ControlsRules::ESlot::Alternate, After[Index].Alternate);
		}
	}

	--BatchDepth;

	Commit();
	return true;
}

void UControlsSubsystem::ResetRow(FName Id)
{
	UEnhancedInputUserSettings* InputSettings = GetInputSettings();

	if (!InputSettings)
	{
		return;
	}

	FMapPlayerKeyArgs Args;
	Args.MappingName = Id;

	FGameplayTagContainer Failure;

	++BatchDepth;
	InputSettings->ResetAllPlayerKeysInRow(Args, Failure);
	--BatchDepth;

	if (!Failure.IsEmpty())
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("UControlsSubsystem::ResetRow: could not reset '%s': %s"), *Id.ToString(), *Failure.ToString());
	}

	Commit();
}

void UControlsSubsystem::ResetAll()
{
	UEnhancedInputUserSettings* InputSettings = GetInputSettings();

	if (!InputSettings)
	{
		return;
	}

	FGameplayTagContainer Failure;

	++BatchDepth;
	InputSettings->ResetKeyProfileIdToDefault(InputSettings->GetActiveKeyProfileId(), Failure);
	--BatchDepth;

	if (!Failure.IsEmpty())
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("UControlsSubsystem::ResetAll: could not reset the keys: %s"), *Failure.ToString());
	}

	Commit();
}

void UControlsSubsystem::ApplyKey(FName Id, ControlsRules::ESlot Slot, const FKey& Key)
{
	UEnhancedInputUserSettings* InputSettings = GetInputSettings();

	if (!InputSettings)
	{
		return;
	}

	FMapPlayerKeyArgs Args;
	Args.MappingName = Id;
	Args.Slot = ControlsSlotToEngine(Slot);
	Args.NewKey = Key;

	// The line may have one key in its context and the player gives it a second: the slot is made on the way.
	Args.bCreateMatchingSlotIfNeeded = true;

	FGameplayTagContainer Failure;

	// Not UnMapPlayerKey: that puts the default key back. Mapping the invalid key is what empties the slot.
	InputSettings->MapPlayerKey(Args, Failure);

	if (!Failure.IsEmpty())
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("UControlsSubsystem: could not set a key on '%s': %s"), *Id.ToString(), *Failure.ToString());
	}
}

void UControlsSubsystem::Commit()
{
	if (UEnhancedInputUserSettings* InputSettings = GetInputSettings())
	{
		InputSettings->ApplySettings();
		InputSettings->SaveSettings();
	}

	OnChanged.Broadcast();
}

void UControlsSubsystem::HandleInputSettingsChanged(UEnhancedInputUserSettings* /*Changed*/)
{
	// A change that did not come through here (the engine's own, a console command) still reaches the screen.
	if (BatchDepth == 0)
	{
		OnChanged.Broadcast();
	}
}

float UControlsSubsystem::GetMouseSensitivity() const
{
	return MouseSettings->MouseSensitivity;
}

void UControlsSubsystem::SetMouseSensitivity(float Slider, bool bSave)
{
	MouseSettings->MouseSensitivity = FMath::Clamp(Slider, 0.f, 1.f);

	if (bSave)
	{
		SaveMouse();
	}
}

bool UControlsSubsystem::IsLookInverted() const
{
	return MouseSettings->bInvertLook;
}

void UControlsSubsystem::SetLookInverted(bool bInvert)
{
	MouseSettings->bInvertLook = bInvert;
	SaveMouse();
}

void UControlsSubsystem::SaveMouse() const
{
	if (const USettingsSubsystem* Settings = GetSettings())
	{
		Settings->SaveSlot();
	}
	else
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("UControlsSubsystem: no settings subsystem, the mouse settings are kept in memory only."));
	}
}

void UControlsSubsystem::ScaleLook(float& Yaw, float& Pitch) const
{
	const float Scale = ControlsRules::LookScale(MouseSettings->MouseSensitivity);

	Yaw *= Scale;
	Pitch *= MouseSettings->bInvertLook ? -Scale : Scale;
}

FString UControlsSubsystem::Describe() const
{
	const TArray<FControlsLine> Lines = GetLines();
	const float Slider = MouseSettings->MouseSensitivity;

	FString Text = FString::Printf(TEXT("Controls: user settings %s | %d lines | %d without a key | mouse %d%% (x%.2f), look %s"),
		IsEnabled() ? TEXT("on") : TEXT("OFF"), Lines.Num(), ControlsRules::CountWithoutKey(GetRows()), FMath::RoundToInt(Slider * 100.f),
		ControlsRules::LookScale(Slider), MouseSettings->bInvertLook ? TEXT("inverted") : TEXT("normal"));

	FString Group;

	for (const FControlsLine& Line : Lines)
	{
		const FString LineGroup = Line.Category.ToString();

		if (LineGroup != Group)
		{
			Group = LineGroup;
			Text += FString::Printf(TEXT("\n[%s]"), *Group);
		}

		const FString Keys = Line.Row.bFixed ? Line.FixedKeyText.ToString() : ControlsKeyOrDash(Line.Row.Primary) + TEXT(" | ") + ControlsKeyOrDash(Line.Row.Alternate);
		Text += FString::Printf(TEXT("\n  %s (%s): %s%s"), *Line.Label.ToString(), *Line.Row.Id.ToString(), *Keys, Line.bChanged ? TEXT("  *changed*") : TEXT(""));
	}

	// A key used by two lines that are not a shared pair: the data is wrong, or a change slipped past the rules.
	TMap<FKey, TArray<FName>> Holders;

	for (const FControlsLine& Line : Lines)
	{
		if (Line.Row.bFixed)
		{
			continue;
		}

		for (const FKey& Key : { Line.Row.Primary, Line.Row.Alternate })
		{
			if (Key.IsValid())
			{
				Holders.FindOrAdd(Key).AddUnique(Line.Row.Id);
			}
		}
	}

	for (const TPair<FKey, TArray<FName>>& Pair : Holders)
	{
		bool bMistake = false;

		for (int32 First = 0; First < Pair.Value.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Pair.Value.Num(); ++Second)
			{
				const bool bShared = ControlsSharedPairs().ContainsByPredicate([&](const ControlsRules::FSharedPair& Shared)
				{
					return (Shared.A == Pair.Value[First] && Shared.B == Pair.Value[Second]) || (Shared.A == Pair.Value[Second] && Shared.B == Pair.Value[First]);
				});

				bMistake |= !bShared;
			}
		}

		if (bMistake)
		{
			TArray<FString> Names;

			for (const FName& Holder : Pair.Value)
			{
				Names.Add(Holder.ToString());
			}

			Text += FString::Printf(TEXT("\nUSED TWICE: %s by %s"), *ControlsRules::KeyLabel(Pair.Key), *FString::Join(Names, TEXT(", ")));
		}
	}

	return Text;
}

void UControlsSubsystem::ShowOnScreen(float Seconds) const
{
	const FString Text = Describe();

	UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);

	if (GEngine)
	{
		PBDebug::Message(MessageKey, Seconds, FColor::Cyan, Text);
	}
}
