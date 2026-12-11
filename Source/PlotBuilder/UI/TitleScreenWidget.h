#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Controls/TitleRules.h"
#include "TitleScreenWidget.generated.h"

class UButton;
class UPauseMenuWidget;
class UWidget;

/**
 *  The title screen (GDD §14): a column on the left over the turning house, with Continue, New game, Settings, Credits and Quit.
 *  Continue is only there when there is a saved game, and New game only asks before erasing when there is one (TitleRules).
 *
 *  Settings, Credits and the two questions of a new game are not made again here: the pause menu is nested in this widget, hidden,
 *  and opened over the title on one of its pages (UPauseMenuWidget::OpenFromTitle).
 *
 *  ATitleDirector puts it on screen. The widget Blueprint only lays it out; the names below are required.
 */
UCLASS(Abstract)
class UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Puts the keyboard focus on the first entry: Continue when it is there, New game when not. */
	void FocusFirstEntry();

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/** The name of the game and the buttons: hidden while the nested menu is over the title. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MenuColumn;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NewGameButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CreditsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

	/** The pause menu, laid over the whole screen. Only its Settings and Credits pages and its cards are ever seen here. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPauseMenuWidget> MenuPages;

private:

	UFUNCTION()
	void HandleContinue();

	UFUNCTION()
	void HandleNewGame();

	UFUNCTION()
	void HandleSettings();

	UFUNCTION()
	void HandleCredits();

	UFUNCTION()
	void HandleQuit();

	/** The nested menu asked to be closed: the title comes back. */
	UFUNCTION()
	void HandlePagesClosed();

	/** Swaps the column for the nested menu, which the caller then opens on a page. */
	void ShowPages();

	TitleRules::FEntryPlan Plan;
};
