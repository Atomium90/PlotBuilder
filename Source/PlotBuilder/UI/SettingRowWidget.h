#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SettingRowWidget.generated.h"

class UBorder;
class UTextBlock;
class UUIStyle;
class UWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSettingRowSelected, FName);

/**
 *  The background and the names of one line of the Video or Audio page: the name of the setting and its one-line hint on the left, the
 *  right half left empty. The page lays its control (a slider, a switch, a dropdown, a segment) over that half in an overlay, and tells
 *  the row it is selected when the control is used. A press anywhere else on the line selects it too, which is what the page's side
 *  panel follows. It says it was selected and changes nothing itself.
 *
 *  The widget Blueprint only lays it out. The names below are required unless said otherwise.
 */
UCLASS(Abstract)
class USettingRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** The line the side panel shows: an accent bar on the left and a lifted background. */
	void SetSelected(bool bSelected);

	FName GetId() const { return Id; }

	/** A press landed on the line. */
	FOnSettingRowSelected OnSelected;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;

	/** A press on the line selects it. The press is not handled here. */
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TObjectPtr<UUIStyle> Style;

	/** Who the page knows this line as ("Fov", "Resolution"). Set on each instance. */
	UPROPERTY(EditAnywhere, Category = "Setting")
	FName Id;

	UPROPERTY(EditAnywhere, Category = "Setting")
	FText Title;

	UPROPERTY(EditAnywhere, Category = "Setting")
	FText Hint;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> RowBackground;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HintText;

	/** The accent bar at the left edge of the selected line. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectBar;
};
