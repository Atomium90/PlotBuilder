#pragma once

#include "CoreMinimal.h"
#include "Controls/ControlsRules.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "ControlsSubsystem.generated.h"

class APlayerController;
class UEnhancedInputUserSettings;
class UInputMappingContext;
class UPlayerSettingsSave;
class USettingsSubsystem;
class UUserWidget;

DECLARE_MULTICAST_DELEGATE(FOnControlsChanged);

/** One line of the Controls list as the screen draws it: a remappable action, or a fixed line (look, pause). */
struct FControlsLine
{
	/** Id (the mapping name set in the input mapping context) and the two keys it has now. */
	ControlsRules::FRow Row;

	/** Name and group, both set in the input mapping context ("Move forward", "Move"). */
	FText Label;
	FText Category;

	/** What Reset puts back. */
	FKey DefaultPrimary;
	FKey DefaultAlternate;

	/** A key differs from its default: the line gets its Reset button. Never true for a fixed line. */
	bool bChanged = false;

	/** A fixed line shows this where a key would be ("Mouse", "Esc"). */
	FText FixedKeyText;
};

/**
 *  The keys and the mouse of the local player, for the Settings screen and for the screens that print a key. It wraps Enhanced Input's
 *  user settings (which hold the keys, rebuild the input when one changes and write their own file) and adds what the engine does not
 *  have: the rules of ControlsRules (conflicts, swap keys, reserved keys), and the mouse settings (UPlayerSettingsSave, the object
 *  USettingsSubsystem owns and writes, so the mouse and the video and audio settings share one slot without overwriting each other).
 *
 *  The list comes from the input mapping contexts: every mapping marked as player mappable there, with its name, label and group, in
 *  the order the contexts and their mappings are listed. A new remappable action is therefore a change in the context, not in code.
 *  A line has two places for a key, Primary and Alternate; the engine calls them slots First and Second.
 *
 *  It lives on the local player, so it follows the player from the hub to a mission and back. Nothing happens until the project
 *  setting "Enable User Settings" of Enhanced Input is on: the list is then empty, and the game plays with the default keys.
 */
UCLASS()
class UControlsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:

	/** On-screen message key of ShowOnScreen. */
	static constexpr int32 MessageKey = 7800;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The subsystem of the first local player of WorldContext's world, or nullptr. */
	static UControlsSubsystem* Get(const UObject* WorldContext);

	/** The subsystem of that controller's local player, or nullptr (no controller, or not a local one). */
	static UControlsSubsystem* ForController(const APlayerController* Controller);

	/**
	 *  The controller says which contexts it adds, in order. They are registered with Enhanced Input's user settings, which is what makes
	 *  their marked keys remappable, and the list shows the lines in that order. The settings object does not exist yet when the
	 *  controller sets its input up (the engine makes it a moment later), so the registration waits for it. Calling this again with the
	 *  same contexts (a new map) changes nothing.
	 */
	void AddContexts(const TArray<UInputMappingContext*>& Contexts);

	/** True when Enhanced Input's user settings are on. Without them every call below does nothing and the list is empty. */
	bool IsEnabled() const;

	/** Every line in screen order, the fixed ones among them. */
	TArray<FControlsLine> GetLines() const;

	/** The key a line has in a slot (invalid: none, or no such line). For the screens that print a key. */
	FKey GetKey(FName Id, ControlsRules::ESlot Slot = ControlsRules::ESlot::Primary) const;

	/**
	 *  True if Key is one of the keys the line has now (ControlsRules::IsKeyOfLine). DefaultKey answers for a line the settings do not
	 *  know. For the screens that close on the key of their action.
	 */
	bool IsKeyOf(FName Id, const FKey& Key, const FKey& DefaultKey) const;

	/** The same question for a widget: it asks the subsystem of the widget's player, and the default key answers when there is none. */
	static bool WidgetKeyIs(const UUserWidget* Widget, FName Id, const FKey& Key, const FKey& DefaultKey);

	/** The short name of the first key the line has ("B", "Left click"), empty when it has none. For the footers and hints. */
	FString GetKeyText(FName Id) const;

	/**
	 *  The key of a line as text for the first local player, for a message written in code: "-" when the line has no key, DefaultText when
	 *  the controls are not available (the user settings are off, no player yet).
	 */
	static FString KeyTextOf(const UObject* WorldContext, FName Id, const FString& DefaultText);

	/** A text written with a default key in brackets ("[E] Go") shows the key the line has now instead ("[F] Go"). Any other text comes back as it is. */
	static FText FollowKey(const UObject* WorldContext, FName Id, const FString& DefaultText, const FText& Text);

	/** The line that shares this slot's key on purpose, or NAME_None. */
	FName SharedWith(FName Id, ControlsRules::ESlot Slot) const;

	/** How many lines the player can change have no key at all. */
	int32 CountWithoutKey() const;

	/** What would happen if this slot got this key. Changes nothing. An invalid key clears the slot. The keys that open the console on this machine are reserved. */
	ControlsRules::FBindCheck CheckBind(FName Id, ControlsRules::ESlot Slot, const FKey& Key) const;

	/** What keeps a reserved key ("the console", "pause and cancel"), for the refusal message. Empty if the key is not reserved. */
	FString ReservedFor(const FKey& Key) const;

	/** Gives the slot the key if the rules allow it, and saves. On a conflict nothing changes: the screen then offers SwapKeys. */
	ControlsRules::FBindCheck TryBind(FName Id, ControlsRules::ESlot Slot, const FKey& Key);

	/** "Swap keys": the slot takes the key and the line that had it takes what the slot held. False, nothing changed, when the rules do not allow it. */
	bool SwapKeys(FName Id, ControlsRules::ESlot Slot, const FKey& Key);

	/** Puts a line back to its default keys, and saves. */
	void ResetRow(FName Id);

	/** Puts every line back to its default keys, and saves. The mouse settings stay. */
	void ResetAll();

	/** Mouse sensitivity slider, 0 to 1. */
	float GetMouseSensitivity() const;

	/** Sets the slider. bSave false while the slider is being dragged: the screen saves once, with SaveMouse, when it lets go. Nobody is told: the look reads it at every move. */
	void SetMouseSensitivity(float Slider, bool bSave = true);

	bool IsLookInverted() const;

	void SetLookInverted(bool bInvert);

	/** Writes the mouse settings to their slot. */
	void SaveMouse() const;

	/** Applies the mouse settings to a look input: the factor of the slider, and the vertical sign when it is inverted. */
	void ScaleLook(float& Yaw, float& Pitch) const;

	/** The lines with their keys, the keys that are used twice by mistake, and the mouse settings. For the log and the on-screen readout. */
	FString Describe() const;

	/** Prints Describe() on screen for Seconds (pb.Controls). */
	void ShowOnScreen(float Seconds) const;

	/** Fired once after every change of the keys, when the data is already written. The mouse settings do not fire it: a slider being dragged must not rebuild the list under the pointer. */
	FOnControlsChanged OnChanged;

private:

	/** The settings subsystem of the game instance, which owns the "Settings" slot. */
	USettingsSubsystem* GetSettings() const;

	/** Enhanced Input's settings of this player, or nullptr when they are off. */
	UEnhancedInputUserSettings* GetInputSettings() const;

	/** Writes one key to the engine. An invalid key empties the slot (Enhanced Input's own "unmap" would put the default back). */
	void ApplyKey(FName Id, ControlsRules::ESlot Slot, const FKey& Key);

	/** The rows, for the rules. */
	TArray<ControlsRules::FRow> GetRows() const;

	/** After a change: tells Enhanced Input, writes its file, and tells the listeners once. */
	void Commit();

	UFUNCTION()
	void HandleInputSettingsChanged(UEnhancedInputUserSettings* Changed);

	/** The engine has just made the user settings (it does so when the player controller is set, after the contexts were added). */
	UFUNCTION()
	void HandleInputSettingsReady(const UEnhancedInputUserSettings* Ready);

	/** Registers the known contexts with the user settings and listens to them. Does nothing while they do not exist: HandleInputSettingsReady calls it again. */
	void RegisterContexts();

	/** The contexts the controller added, in order. */
	UPROPERTY()
	TArray<TObjectPtr<const UInputMappingContext>> KnownContexts;

	/** The ids of the remappable lines in screen order, from the contexts. */
	TArray<FName> LineOrder;

	/** While above 0 the engine's change notices are not passed on: a swap changes two lines and the screen redraws once, when it is done. */
	int32 BatchDepth = 0;

	UPROPERTY()
	TObjectPtr<UPlayerSettingsSave> MouseSettings;
};
