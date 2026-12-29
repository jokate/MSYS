#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/YSDataStruct.h"
#include "YSStatRadarWidget.generated.h"

/** 기초 스탯 6종을 육각형으로 그린다. HP 가 맨 위고 시계 방향으로 MEL · RNG · AGI · SYN · SCL 이다. 틱은 없고 값이 바뀔 때만 다시 그린다. */
UCLASS(Abstract)
class MNYS_API UYSStatRadarWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	void SetStats(const FYSStatBlock& InStats);

protected :
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private :
	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "반지름 (px)", ClampMin = "1"))
	float Radius = 80.f;

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "글자까지 거리 (px)", ClampMin = "0"))
	float LabelGap = 20.f;

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "글꼴"))
	FSlateFontInfo LabelFont;

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "글자 색"))
	FLinearColor LabelColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "눈금 색"))
	FLinearColor GridColor = FLinearColor(1.f, 1.f, 1.f, 0.25f);

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "면 색"))
	FLinearColor FillColor = FLinearColor(0.65f, 0.01f, 0.03f, 0.55f);

	UPROPERTY(EditAnywhere, Category = "YS | Radar", meta = (DisplayName = "선 색"))
	FLinearColor LineColor = FLinearColor(1.f, 0.12f, 0.15f, 1.f);

	FYSStatBlock Stats;
};
