// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "YSAttackDirectionIndicatorWidget.generated.h"

class APlayerController;
class UCanvasPanel;
class UImage;

/** 공격 방향 경고. 예고를 시작한 적이 화면 밖에 있을 때만 화면 중심 둘레에 그 방향 표시를 세운다 — 위가 카메라 정면이다. 예고 시작 · 끝은 UYSCombatHUDComponent 가 내리고 틱은 표시 위치와 화면 안팎만 본다. 표시는 ArrowCanvas 아래에 코드가 만들며 모양은 브러시 두 개(일반 · 적색)로만 정한다. */
UCLASS(Abstract)
class MNYS_API UYSAttackDirectionIndicatorWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	UYSAttackDirectionIndicatorWidget(const FObjectInitializer& ObjectInitializer);

	void AddAttacker(AActor* Attacker, bool bUnjustable);
	void RemoveAttacker(AActor* Attacker);

protected :
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private :
	struct FYSIndicatedAttacker
	{
		TWeakObjectPtr<AActor> Attacker;
		bool bUnjustable = false;
	};

	UImage* GetOrCreateArrow(int32 Index);
	static bool IsOnScreen(const APlayerController* PC, const AActor* Attacker);

private :
	// 원 중심이 이 캔버스의 중심이다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> ArrowCanvas;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "원 반지름 (px)", ClampMin = "0"))
	float IndicatorRadius = 260.f;

	// 위쪽을 바깥으로 그린 모양이면 표시가 적 쪽을 가리킨다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "일반 예고 브러시"))
	FSlateBrush ArrowBrush;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "적색 예고 브러시"))
	FSlateBrush UnjustableArrowBrush;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Arrows;

	TArray<FYSIndicatedAttacker> Attackers;
};
