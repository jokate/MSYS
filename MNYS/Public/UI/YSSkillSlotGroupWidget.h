// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSSkillSlotGroupWidget.generated.h"

class UWidgetAnimation;
class UWidgetTree;
class UYSSkillSlotWidget;

/** 스킬 칸 묶음. 어느 입력 상태에서 보이고 숨을지를 묶음마다 적는다. 상태는 UYSCombatHUDComponent 가 입력 상태 변경 알림으로 내린다. */
UCLASS(Abstract)
class MNYS_API UYSSkillSlotGroupWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	/** 묶음 안의 칸까지 모은다. */
	static void CollectSkillSlots(const UWidgetTree* Tree, TArray<UYSSkillSlotWidget*>& OutSlots);

	TArray<UYSSkillSlotWidget*> GetSkillSlots() const;

	/** EndTime · Duration 은 그 입력 상태를 올린 GE 의 끝 시각과 길이다. 그런 GE 가 없으면 0 이다. */
	virtual void ApplyInputState(FName InputState, float EndTime, float Duration);

private :
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "입력 상태"))
	TArray<FName> InputStates;

	// 켜면 위 입력 상태에서만 숨는다. 끄면 위 입력 상태에서만 보인다.
	UPROPERTY(EditAnywhere, Category = "YS | HUD", meta = (DisplayName = "위 상태에서 숨김"))
	bool bHideInStates = true;

	// 숨어 있던 묶음이 보이게 될 때 한 번 재생한다. 묶음 애셋에 같은 이름의 애니메이션을 만들면 묶인다.
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ShowAnimation;
};
