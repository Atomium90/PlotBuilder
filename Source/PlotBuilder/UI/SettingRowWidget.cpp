#include "SettingRowWidget.h"
#include "UIStyle.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

void USettingRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SetSelected(false);
}

void USettingRowWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	// Also in the designer, where the names written on the instance show at once.
	TitleText->SetText(Title);
	HintText->SetText(Hint);
}

void USettingRowWidget::SetSelected(bool bSelected)
{
	RowBackground->SetBrush(UUIStyle::MakeRounded(bSelected && Style ? Style->RowActive : FLinearColor::Transparent, 0.f));

	if (SelectBar)
	{
		SelectBar->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

FReply USettingRowWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	OnSelected.Broadcast(Id);

	return FReply::Unhandled();
}
