// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSHpGaugeWidget.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

void UYSHpGaugeWidget::SetHp(float Hp, float MaxHp)
{
	HpBar->SetPercent(MaxHp > 0.f ? FMath::Clamp(Hp / MaxHp, 0.f, 1.f) : 0.f);

	if ( IsValid(HpText) )
	{
		// 살아 있으면 0 으로 보이지 않게 최소 1 이다.
		const int32 ShownHp = Hp > 0.f ? FMath::Max(1, FMath::RoundToInt(Hp)) : 0;
		HpText->SetText(FText::Format(NSLOCTEXT("YSHUD", "HpGauge", "{0} / {1}"), ShownHp, FMath::RoundToInt(MaxHp)));
	}

	if ( IsValid(DownedPanel) )
	{
		DownedPanel->SetVisibility(Hp <= 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UYSHpGaugeWidget::SetLabel(const FText& Label)
{
	if ( IsValid(LabelText) )
	{
		LabelText->SetText(Label);
	}
}

void UYSHpGaugeWidget::SetHighlighted(bool bHighlighted)
{
	SetRenderOpacity(bHighlighted ? 1.f : DimOpacity);
}
