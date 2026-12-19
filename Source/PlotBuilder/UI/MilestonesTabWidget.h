#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MilestonesTabWidget.generated.h"

class UTextBlock;

/**
 *  The Career tab of the PC (GDD §11.5): the next milestone, how many are reached, and the whole list with a mark on each line. A milestone
 *  is a marker only, it pays nothing, so the tab has no button. The text comes from MilestoneRules (tested without a level) and this widget
 *  only puts it in the named text blocks.
 *
 *  The terminal calls Refresh when the tab opens. Every named widget is optional, so a layout with only some of them still works.
 */
UCLASS(Abstract)
class UMilestonesTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Redraws the tab from the save and the reputation as they are now. */
	void Refresh();

protected:

	/** "Next: Buy your first tool", or the line that says every milestone is reached. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NextText;

	/** "3 / 8". */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountText;

	/** One line per milestone, each with "[x]", "[>]" or "[ ]" in front. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ListText;
};
