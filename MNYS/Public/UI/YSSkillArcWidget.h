// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/YSSkillSlotGroupWidget.h"
#include "YSSkillArcWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;
class UTextBlock;

/** 캐릭터 옆에 뜨는 스킬 칸 묶음. 칸을 세로 호 위에 세우고, 입력 상태가 끝날 때까지 남은 시간을 고리와 숫자로 보인다. HUD 캔버스의 왼쪽 위 (0, 0) 에 놓고, 칸과 TimeText 는 이 위젯의 캔버스 패널 자식으로 둔다. 틱은 화면 투영과 남은 시간만 한다. */
UCLASS(Abstract)
class MNYS_API UYSSkillArcWidget : public UYSSkillSlotGroupWidget
{
	GENERATED_BODY()

public :
	virtual void ApplyInputState(FName InputState, float EndTime, float Duration) override;

protected :
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private :
	void PlaceSlots();
	void FollowPawn();
	FVector2D GetTimerCenter() const;
	float GetRemaining() const;

private :
	// 아래 자리는 모두 이 위젯의 왼쪽 위에서 잰다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "호 중심 (px)"))
	FVector2D ArcCenter = FVector2D(20.f, 150.f);

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "호 반지름 (px)", ClampMin = "1"))
	float ArcRadius = 170.f;

	// 호는 오른쪽으로 볼록하다. 첫 칸이 위 끝, 마지막 칸이 아래 끝에 선다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "호 반각 (도)", ClampMin = "0", ClampMax = "90"))
	float ArcHalfAngle = 38.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "호와 칸 사이 (px)"))
	float SlotGap = 14.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "호 선 색"))
	FLinearColor ArcColor = FLinearColor(1.f, 1.f, 1.f, 0.6f);

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "선 두께", ClampMin = "1"))
	float LineThickness = 2.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "남은 시간 자리 (호 반지름 비율)", ClampMin = "0", ClampMax = "1"))
	float TimerRatio = 0.5f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "남은 시간 고리 반지름 (px)", ClampMin = "1"))
	float TimerRadius = 26.f;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "남은 시간 고리 색"))
	FLinearColor TimerColor = FLinearColor(1.f, 0.75f, 0.2f);

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "캐릭터에서 호 중심까지 (px)"))
	FVector2D FollowOffset = FVector2D(40.f, 0.f);

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "캐릭터가 화면에 없을 때 호 중심 (화면 비율)"))
	FVector2D FallbackPosition = FVector2D(0.55f, 0.45f);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeText;

	// 남은 시간 고리. M_UI_RadialTimer 를 브러시로 둔다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> TimerRing;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TimerMaterial;

	float WindowEndTime = 0.f;
	float WindowDuration = 0.f;

	// 바뀔 때만 고리와 글자를 고친다.
	float ShownProgress = -1.f;
	int32 ShownTenths = -1;
};
