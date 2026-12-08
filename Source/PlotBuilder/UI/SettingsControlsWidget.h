#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Controls/ControlsRules.h"
#include "Controls/ControlsSubsystem.h"
#include "SettingsControlsWidget.generated.h"

class UBorder;
class UButton;
class UControlRowWidget;
class UEditableTextBox;
class UScrollBox;
class USlider;
class UTextBlock;
class UUIStyle;
class UWidget;

/**
 *  The Controls page of the Settings screen: the mouse (sensitivity, inverted vertical look), the list of the remappable actions with
 *  their Primary and Alternate keys, and the side panel that answers the player (the selected action, what a key cap is waiting for,
 *  why a key is refused, the "Swap keys" question). It reads and changes the keys only through UControlsSubsystem, which applies the
 *  rules of ControlsRules and saves.
 *
 *  Waiting for a key: clicking a cap starts it. The screen that hosts this page sees every key, mouse button and wheel step before its
 *  children and hands them over with HandleCapturedKey (Escape and Delete are answered by the screen: CancelOpenState, ClearCaptured).
 *  The page does not read keys itself because the buttons it is made of would take them first.
 *
 *  The widget Blueprint only lays it out. The names below are required.
 */
UCLASS(Abstract)
class USettingsControlsWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The page is shown: reads the list, nothing selected, nothing waiting for a key. */
	void OnPageShown();

	/** The page is left (back to the menu, or the screen closes). */
	void OnPageHidden();

	/** A key cap is waiting for a key. */
	bool IsCapturing() const { return bCapturing; }

	/** The "Swap keys" question is open. */
	bool IsAnswering() const { return bConflictOpen; }

	/** Escape: closes the wait for a key, or the question. False if neither was open. */
	bool CancelOpenState();

	/** The player pressed a key (or a mouse button, or turned the wheel) while a cap was waiting. */
	void HandleCapturedKey(const FKey& Key);

	/** Delete while a cap is waiting: the slot is emptied. */
	void ClearCaptured();

	/** Every key back to its default. The screen has asked first. The mouse settings stay. */
	void ResetAll();

	/** How many lines differ from their default. */
	int32 CountChanged() const;

	/** Fired when the list changed (a key, a reset): the rail's counter reads it again. */
	FSimpleMulticastDelegate OnListChanged;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	/** The widget Blueprint of a line (WBP_ControlRow). */
	UPROPERTY(EditDefaultsOnly, Category = "Controls")
	TSubclassOf<UControlRowWidget> RowClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> ListHost;

	/** The mouse: sensitivity (0 to 1) and its value in percent. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> MouseSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MouseValueText;

	/** The vertical inversion switch: a button, its track (the knob sits left or right in it) and its "Off" or "On". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> InvertButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> InvertTrack;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InvertText;

	/** The search box over the list ("Search 24 actions") and the text shown when nothing matches. Both optional. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> SearchBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> NoResultText;

	/** "3 changed", or "2 actions have no key". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FooterText;

	/** The side panel. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SelectedNameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DefaultText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NowText;

	/** What the panel says: wait for a key, a refusal, the question. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	/** Cancel and Swap keys, shown together while the question is open. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> QuestionButtons;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CancelButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SwapButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResetRowButton;

private:

	UFUNCTION()
	void HandleSearchChanged(const FText& Text);

	/** Whether a line shows for the text typed in the search box. */
	bool IsShownBySearch(const FControlsLine& Line) const;

	UFUNCTION()
	void HandleSliderChanged(float Value);

	UFUNCTION()
	void HandleSliderReleased();

	UFUNCTION()
	void HandleInvertClicked();

	UFUNCTION()
	void HandleCancelClicked();

	UFUNCTION()
	void HandleSwapClicked();

	UFUNCTION()
	void HandleResetRowClicked();

	/** The controls subsystem changed a key: the list is drawn again. */
	void HandleControlsChanged();

	void HandleRowSelected(FName Id);
	void HandleSlotClicked(FName Id, ControlsRules::ESlot KeySlot);
	void HandleRowReset(FName Id);

	/** Makes every row, with a title before each group. */
	void RebuildList();

	/** Writes the lines into the rows already there, or rebuilds if the lines are not the same. */
	void RefreshList();

	void ShowMouse();
	void ShowSelected();
	void ShowFooter();

	/** The text of the panel's message, in the danger colour or the muted one. */
	void SetMessage(const FText& Text, bool bDanger);

	void BeginCapture(FName Id, ControlsRules::ESlot KeySlot);
	void EndCapture();
	void OpenQuestion(const FKey& Key, const ControlsRules::FBindCheck& Check);
	void CloseQuestion();

	const FControlsLine* FindLine(FName Id) const;

	/** The keys of a line as one text ("Z / Up arrow"), or "none". */
	static FText KeysText(const FKey& Primary, const FKey& Alternate);

	UControlsSubsystem* GetControls() const;

	/** The lines as of the last read. */
	TArray<FControlsLine> Lines;

	UPROPERTY()
	TMap<FName, TObjectPtr<UControlRowWidget>> Rows;

	/** What the search box holds, as the list was last made from it. */
	FString SearchQuery;

	FName SelectedId;

	bool bCapturing = false;
	FName CapturingId;
	ControlsRules::ESlot CapturingSlot = ControlsRules::ESlot::Primary;

	/** The question: this slot of this line was given a key that another line has. */
	bool bConflictOpen = false;
	FName QuestionId;
	ControlsRules::ESlot QuestionSlot = ControlsRules::ESlot::Primary;
	FKey QuestionKey;

	FDelegateHandle ChangedHandle;
};
