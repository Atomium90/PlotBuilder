#pragma once

#include "CoreMinimal.h"
#include "Components/TextBlock.h"
#include "KeyLabelText.generated.h"

/**
 *  A text block that shows the key of an action as the player has set it: "E", "Left click", "Num +". It stands in for the text block
 *  of a key cap or a hint ("[E] Go", "H  Controls") in a widget Blueprint, so the label follows the remapping instead of keeping the
 *  default key. The text written in the Blueprint stays what the designer and a game without user settings show.
 *
 *  Action is the id of the remappable line (ControlIds, the mapping name in the input mapping context). Pattern puts the label in a
 *  text: "{0}" alone, or "[{0}] Go". It follows the controls subsystem: when a key changes the text is written again.
 */
UCLASS(meta = (DisplayName = "Key Label Text"))
class UKeyLabelText : public UTextBlock
{
	GENERATED_BODY()

public:

	/** The remappable line whose key is shown (Interact, Menu_Shop...). None keeps the written text. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FName Action;

	/** The shown text; {0} is the key. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FText Pattern = INVTEXT("{0}");

protected:

	virtual void OnWidgetRebuilt() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:

	/** Writes the text from the key the action has now. Does nothing without an action or without the controls subsystem. */
	void Refresh();

	FDelegateHandle ChangedHandle;
};
