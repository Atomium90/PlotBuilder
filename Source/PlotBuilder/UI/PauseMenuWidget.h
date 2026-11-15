#pragma once

#include "CoreMinimal.h"
#include "GameScreenWidget.h"
#include "Controls/PauseRules.h"
#include "PauseMenuWidget.generated.h"

class UBorder;
class UButton;
class USettingsControlsWidget;
class UTextBlock;
class UUIStyle;
class UWidget;
class UWidgetSwitcher;

/**
 *  The pause menu (Escape): a column on the left with the frozen game on the right, and, one click away, the Settings page. It is a
 *  screen of the HUD like the shop or the notebook, and it asks the HUD to stop the game while it is open (bPausesGame). What it offers
 *  depends on where the player is (PauseRules): Back to the warehouse only works at home, the notebook entry only exists in a mission, and
 *  Quit game says what it costs on a confirmation card.
 *
 *  It owns Escape. One press does one step, the top of the stack first (ControlsRules::ResolveEscape): stop waiting for a key, close the
 *  card, leave Settings, then resume. It is also the one place that sees every key, mouse button and wheel step before its children, so
 *  while a key cap of the Controls page is waiting for a key it hands them over (USettingsControlsWidget::HandleCapturedKey).
 *
 *  Entries that the first version does not do (Main menu, Credits, the notebook) are greyed tiles drawn by the Blueprint, with their
 *  reason. The widget Blueprint only lays it out. The names below are required unless said otherwise.
 */
UCLASS(Abstract)
class UPauseMenuWidget : public UGameScreenWidget
{
	GENERATED_BODY()

public:

	UPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	virtual void OnScreenOpened() override;
	virtual void OnScreenClosed() override;

protected:

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	/** Page 0 is the menu, page 1 the Settings window. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	/** The menu page. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlaceText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

	/** The greyed notebook tile: only in a mission. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> NotebookTile;

	/** Back to the warehouse: the tile, its button, its name and the reason shown under it when it is greyed. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WarehouseTile;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> WarehouseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WarehouseTitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WarehouseReasonText;

	/** The Settings page: the Controls page, Back, Reset section, and the number of changed keys beside "Controls" (optional). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingsControlsWidget> ControlsPage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResetSectionButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ControlsBadgeText;

	/** The confirmation card, over everything: the shade and the card are one widget, shown or collapsed together. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ConfirmLayer;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmTitleText;

	/** The loss, in the danger colour. Empty when nothing is lost. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmWarningText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmBodyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ConfirmYesButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> ConfirmYesLook;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmYesLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ConfirmNoButton;

private:

	enum class EConfirm : uint8
	{
		None,
		Quit,
		ResetControls
	};

	static constexpr int32 MenuPageIndex = 0;
	static constexpr int32 SettingsPageIndex = 1;

	UFUNCTION()
	void HandleResume();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleBack();

	UFUNCTION()
	void HandleWarehouse();

	UFUNCTION()
	void HandleQuit();

	UFUNCTION()
	void HandleResetSection();

	UFUNCTION()
	void HandleConfirmYes();

	UFUNCTION()
	void HandleConfirmNo();

	void HandleListChanged();

	void ShowMenuPage();
	void ShowSettingsPage();
	bool IsSettingsOpen() const;

	/** Draws the entries for the place the player is in. */
	void ApplyPlace();

	void ShowConfirm(EConfirm Kind);
	void HideConfirm();

	/** What one press of Escape does now. */
	void AnswerEscape();

	/** A key cap is waiting for a key. */
	bool IsCapturingKey() const;

	/** Puts the keyboard focus on the first thing to press, a moment after the HUD has given it to the screen. */
	void FocusSoon();
	void FocusEntry();

	void DoQuit();

	PauseRules::EPlace Place = PauseRules::EPlace::Hub;
	EConfirm Confirm = EConfirm::None;
};
