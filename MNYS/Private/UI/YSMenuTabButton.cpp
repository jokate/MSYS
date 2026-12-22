#include "UI/YSMenuTabButton.h"

#include "Components/TextBlock.h"

void UYSMenuTabButton::SetLabel(const FText& Label)
{
	LabelText->SetText(Label);
}

void UYSMenuTabButton::SetNotice(bool bShow)
{
	if ( IsValid(NoticeMark) == false )
	{
		return;
	}

	NoticeMark->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
