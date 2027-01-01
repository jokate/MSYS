// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSAmmoSlotWidget.generated.h"

class UImage;
class UTextBlock;
struct FYSAmmoDefinition;

/** 장전된 탄 한 칸. 아이콘과 단계를 보인다. */
UCLASS(Abstract)
class MNYS_API UYSAmmoSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	/** Definition 이 nullptr 이면 빈 칸이다. */
	void SetAmmo(const FYSAmmoDefinition* Definition, int32 Level);

protected :
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelText;
};
