// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSHpGaugeWidget.generated.h"

class UProgressBar;
class UTextBlock;

/** 체력 게이지 한 칸. 값 · 이름 · 강조는 UYSCombatHUDComponent 가 내린다. 체력이 0 이면 쓰러짐 표지를 띄운다. */
UCLASS(Abstract)
class MNYS_API UYSHpGaugeWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	void SetHp(float Hp, float MaxHp);
	void SetLabel(const FText& Label);

	/** 조작 중인 대원이면 true. 아니면 칸을 흐리게 한다. */
	void SetHighlighted(bool bHighlighted);

private :
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HpBar;

	// "현재 / 최대"
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HpText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LabelText;

	// 쓰러짐 표지. 체력이 0 일 때만 보인다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DownedPanel;

	UPROPERTY(EditDefaultsOnly, Category = "YS | HUD", meta = (DisplayName = "조작 중이 아닐 때 불투명도", ClampMin = "0", ClampMax = "1"))
	float DimOpacity = 0.6f;
};
