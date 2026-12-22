// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "YSSkillSlotWidget.generated.h"

class UCommonActionWidget;
class UGameplayAbility;
class UInputAction;
class UProgressBar;
class UTextBlock;

/** 스킬 한 칸. 남은 충전 수와 다음 충전까지의 쿨다운을 보인다. 값은 UYSCombatHUDComponent 가 쿨다운 변경 알림으로 내리고, 막대와 남은 초만 여기서 줄인다. 남은 충전이 없으면 칸을 흐리게 한다. 입력을 적은 칸은 지금 입력 상태에서 그 입력에 묶인 스킬로 바뀐다. */
UCLASS(Abstract)
class MNYS_API UYSSkillSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	TSubclassOf<UGameplayAbility> GetAbility() const { return BoundAbility != nullptr ? BoundAbility : Ability; }
	const FGameplayTag& GetInputTag() const { return InputTag; }

	/** 지금 이 입력에 묶인 스킬. 묶인 것이 없으면 InAbility 를, 이름이 따로 없으면 InName 을 비운다. 그때는 칸에 적어 둔 값으로 돌아간다. */
	void SetBoundSkill(TSubclassOf<UGameplayAbility> InAbility, const FText& InName);

	/** 키 아이콘이 보일 입력 액션. 그 액션에 묶인 키와 지금 쓰는 기기의 아이콘은 UCommonActionWidget 이 고른다. */
	void SetInputAction(const UInputAction* InAction);

	/** 최대 충전 수가 1 이면 숫자를 숨기고 막대만 보인다. */
	void SetCharges(int32 Available, int32 MaxCharges);

	/** EndTime 이 0 이면 차는 중인 충전이 없어 막대를 숨긴다. */
	void SetRecharge(float EndTime, float Duration);

protected :
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "YS | HUD")
	void OnChargesChanged(int32 Available, int32 MaxCharges);

private :
	void RefreshRecharge();
	float GetNow() const;
	void ShowName(const FText& InName);

private :
	// HUD 에 놓은 칸마다 고른다. 칸을 더하는 데 코드는 필요 없다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "스킬"))
	TSubclassOf<UGameplayAbility> Ability;

	// 비우면 위 스킬만 보인다. 적으면 입력 상태(저스트 등)가 바뀔 때 그 입력에 묶인 스킬로 바뀐다. 바뀐 이름은 그 스킬 그래프 첫 노드의 표시 이름이다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "입력", Categories = "Input"))
	FGameplayTag InputTag;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "평소 이름"))
	FText SkillName;

	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "쓸 수 없을 때 불투명도", ClampMin = "0", ClampMax = "1"))
	float UnusableOpacity = 0.35f;

	UPROPERTY(Transient)
	TSubclassOf<UGameplayAbility> BoundAbility;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonActionWidget> KeyIcon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ChargeText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> RechargeBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RechargeText;

	float RechargeEndTime = 0.f;
	float RechargeDuration = 0.f;
	bool bHasCharge = true;
};
