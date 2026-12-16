// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSSkillSlotWidget.generated.h"

class UGameplayAbility;
class UProgressBar;
class UTextBlock;

/** 스킬 한 칸. 남은 충전 수와 다음 충전까지의 쿨다운을 보인다. 값은 UYSCombatHUDComponent 가 쿨다운 변경 알림으로 내리고, 막대만 여기서 줄인다. */
UCLASS(Abstract)
class MNYS_API UYSSkillSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	TSubclassOf<UGameplayAbility> GetAbility() const { return Ability; }

	/** 최대 충전 수가 1 이면 숫자를 숨기고 막대만 보인다. */
	void SetCharges(int32 Available, int32 MaxCharges);

	/** EndTime 이 0 이면 차는 중인 충전이 없어 막대를 숨긴다. */
	void SetRecharge(float EndTime, float Duration);

protected :
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "YS | HUD")
	void OnChargesChanged(int32 Available, int32 MaxCharges);

private :
	float GetNow() const;

private :
	// HUD 에 놓은 칸마다 고른다. 칸을 더하는 데 코드는 필요 없다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "스킬"))
	TSubclassOf<UGameplayAbility> Ability;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ChargeText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> RechargeBar;

	float RechargeEndTime = 0.f;
	float RechargeDuration = 0.f;
};
