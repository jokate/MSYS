// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSTargetSelectWidget.generated.h"

/** 타겟을 고르는 동안 지금 클릭하면 잡힐 적의 머리 위에 Marker 를 세운다. 화면 밖이면 그 방향 가장자리에 세운다. */
UCLASS(Abstract)
class MNYS_API UYSTargetSelectWidget : public UUserWidget
{
	GENERATED_BODY()

protected :
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private :
	FVector2D CalculateKeyPosition(const AActor* Enemy, const FVector2D& CanvasSize) const;

private :
	// 캔버스 패널 자식이어야 한다. 슬롯 정렬의 아래 가운데가 머리 위에 온다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Marker;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "머리와 표시 사이 (px)"))
	float HeadGap = 8.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "화면 가장자리 여백 (px)", ClampMin = "0"))
	float EdgeMargin = 60.f;
};
