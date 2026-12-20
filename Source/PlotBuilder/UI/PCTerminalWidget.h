#pragma once

#include "CoreMinimal.h"
#include "GameScreenWidget.h"
#include "PCTerminalWidget.generated.h"

class UButton;
class UInfoTooltipWidget;
class UMilestonesTabWidget;
class UMissionBoardWidget;
class UParcelTabWidget;
class UTextBlock;
class UToolsTabWidget;
class UWidget;
class UWidgetSwitcher;

/**
 *  The PC of the office: one window with three tabs, Contracts, Tools and Parcel, a fourth one for the career milestones when the layout has
 *  it, and the balance on the right of the tab bar. Each tab is a widget of its own in the same switcher (the board, UToolsTabWidget,
 *  UParcelTabWidget, UMilestonesTabWidget); this window opens them, and redraws the balance when one of them made a purchase.
 *
 *  The HUD opens it (ATerminal::Use). It always opens on the Contracts tab with a fresh board. The Tools, Parcel and Career tabs are
 *  locked until the initiation contract is done (UContractSubsystem::ArePurchasesOpen); the milestones are kept all the same. The widget Blueprint only lays it out (the named
 *  widgets below are required).
 */
UCLASS(Abstract)
class UPCTerminalWidget : public UGameScreenWidget
{
	GENERATED_BODY()

public:

	virtual void OnScreenOpened() override;

protected:

	virtual void NativeOnInitialized() override;

	/** The card shown while the pointer rests on a locked tab. Leave empty for no tooltip. */
	UPROPERTY(EditDefaultsOnly, Category = "PC")
	TSubclassOf<UInfoTooltipWidget> TooltipClass;

	/** How faded a locked tab is drawn. */
	UPROPERTY(EditDefaultsOnly, Category = "PC")
	float LockedTabOpacity = 0.4f;

	/** The tab contents, in the order of the tabs: Contracts, Tools, Parcel, and Career as the fourth when the layout has it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> TabSwitcher;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ContractsTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ToolsTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ParcelTab;

	/** The orange line under the active tab. Each is shown only while its tab is the active one. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ContractsMark;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ToolsMark;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ParcelMark;

	/** The Career tab. Optional with its mark and its page: without all three there is no fourth tab (absent beats a tab that does nothing). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> MilestonesTab;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MilestonesMark;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMilestonesTabWidget> MilestonesPage;

	/** The Contracts tab, the first content of the switcher. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMissionBoardWidget> MissionBoard;

	/** The Tools tab. Optional so a window laid out before the tab existed still works (its page is then a placeholder). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UToolsTabWidget> ToolsPage;

	/** The Parcel tab. Optional for the same reason. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UParcelTabWidget> ParcelPage;

	/** The player's money (the infinity sign when it is infinite). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BalanceText;

	/** Where the player stands ("Tier 0 · 47 to tier 1"), next to the balance. Optional. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReputationText;

private:

	void SelectTab(int32 Index);
	void RefreshBalance();
	void SetTabLocked(UButton& Tab, bool bLocked);

	UFUNCTION()
	void HandleContractsTab();

	UFUNCTION()
	void HandleToolsTab();

	UFUNCTION()
	void HandleParcelTab();

	UFUNCTION()
	void HandleMilestonesTab();
};
