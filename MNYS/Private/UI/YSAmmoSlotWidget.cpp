// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/YSAmmoSlotWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Data/YSAmmoTypes.h"
#include "Engine/Texture2D.h"

void UYSAmmoSlotWidget::SetAmmo(const FYSAmmoDefinition* Definition, int32 Level)
{
	// 빈 칸도 자리는 남긴다. 접으면 남은 칸이 당겨져 몇 장 썼는지 보이지 않는다.
	SetVisibility(Definition != nullptr ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	if ( Definition == nullptr )
	{
		return;
	}

	if ( IsValid(Icon) )
	{
		Icon->SetBrushFromTexture(Definition->Icon);
	}

	if ( IsValid(LevelText) )
	{
		LevelText->SetText(FText::AsNumber(Level));
	}
}
