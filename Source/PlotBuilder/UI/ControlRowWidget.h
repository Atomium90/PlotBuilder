#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Controls/ControlsRules.h"
#include "Controls/ControlsSubsystem.h"
#include "ControlRowWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UUIStyle;
class UWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnControlRowId, FName);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnControlRowSlot, FName, ControlsRules::ESlot);

/** How one key cap of a row looks. */
enum class EKeyCapState : uint8
{
	/** A key. */
	Normal,

	/** No key: a "+" in an outline. */
	Empty,

	/** A fixed line: muted, nothing to click. */
	Fixed,

	/** Waiting for a key: "Press a key...", in the accent colour. */
	Capturing,

	/** The key the player tried is used by another line. */
	Conflict
};

/**
 *  One line of the Controls list: the action's name, the two key caps (Primary and Alternate), and what goes with them (a dot and a
 *  Reset link when the line differs from its default, a padlock when it is fixed, a pill when its key is shared on purpose). It can also
 *  be a group title ("MOVE") instead, so the list is made of one kind of widget. It says what was clicked and changes nothing itself:
 *  the page asks the controls subsystem.
 *
 *  The widget Blueprint only lays it out. The names below are required.
 */
UCLASS(Abstract)
class UControlRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Shows a line. SharedWithLabel is the name of the line that shares its key on purpose, empty for none. */
	void ShowLine(const FControlsLine& Line, const FText& SharedWithLabel);

	/** Shows a group title instead of a line. */
	void ShowGroup(const FText& Title);

	/** The line the side panel shows: an accent bar on the left and a lifted background. */
	void SetSelected(bool bSelected);

	/** Draws one of the two caps in a state (capturing, conflict), or back to what the key says with EKeyCapState::Normal. */
	void SetCapState(ControlsRules::ESlot KeySlot, EKeyCapState State);

	FName GetId() const { return Id; }

	bool IsGroup() const { return bGroup; }

	/** The name or the line was clicked. */
	FOnControlRowId OnSelected;

	/** A key cap was clicked. */
	FOnControlRowSlot OnSlotClicked;

	/** The Reset link was clicked. */
	FOnControlRowId OnResetClicked;

protected:

	virtual void NativeOnInitialized() override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	/** The line's content, hidden when the widget shows a group title. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LineContent;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GroupText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> RowBackground;

	/** The accent bar at the left edge of the selected line. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectBar;

	/** The dot before the name of a line that differs from its default. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ChangedDot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> LabelButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LabelText;

	/** "Shared with Rotate right". */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SharedPill;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SharedText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PrimaryButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> PrimaryCap;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PrimaryText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> AlternateButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> AlternateCap;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AlternateText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResetButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LockMark;

private:

	UFUNCTION()
	void HandleLabel();

	UFUNCTION()
	void HandlePrimary();

	UFUNCTION()
	void HandleAlternate();

	UFUNCTION()
	void HandleReset();

	void ApplyCap(UBorder* Cap, UTextBlock* Text, const FKey& Key, const FText& FixedText, EKeyCapState State) const;

	FName Id;
	bool bGroup = false;
	bool bFixed = false;
	FKey PrimaryKey;
	FKey AlternateKey;
	FText FixedKeyText;
};
