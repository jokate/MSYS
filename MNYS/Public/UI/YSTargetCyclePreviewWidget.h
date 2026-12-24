// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSTargetCyclePreviewWidget.generated.h"

/** 수동 전환을 누르면 잡힐 적을 미리 보인다. 화면 전체를 덮는 캔버스 안에서 PrevKey · NextKey 를 그 적의 머리 위에 세우고, 화면 밖이면 그 방향 가장자리에 세운다. 적의 화면 위치가 매 프레임 바뀌므로 틱마다 전투 타겟 컴포넌트에 묻고 자리를 다시 놓는다. */
UCLASS(Abstract)
class MNYS_API UYSTargetCyclePreviewWidget : public UUserWidget
{
	GENERATED_BODY()

protected :
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private :
	void PlaceKey(UWidget* Key, const AActor* Enemy, const FVector2D& CanvasSize, float OffsetX) const;
	FVector2D CalculateKeyPosition(const AActor* Enemy, const FVector2D& CanvasSize) const;

private :
	// 둘 다 캔버스 패널 자식이어야 한다. 슬롯 정렬의 아래 가운데가 머리 위에 온다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PrevKey;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> NextKey;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "머리와 키 사이 (px)"))
	float HeadGap = 8.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "화면 가장자리 여백 (px)", ClampMin = "0"))
	float EdgeMargin = 60.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "같은 적일 때 벌리는 거리 (px)", ClampMin = "0"))
	float SharedOffset = 20.f;
};
