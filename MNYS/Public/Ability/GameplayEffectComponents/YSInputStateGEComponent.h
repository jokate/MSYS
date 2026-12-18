// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSGameplayEffectComponent.h"
#include "YSInputStateGEComponent.generated.h"

class UAbilitySystemComponent;

UCLASS(DisplayName = "입력 State 전환 (플레이어 한정)")
class MNYS_API UYSInputStateGEComponent : public UYSGameplayEffectComponent
{
	GENERATED_BODY()
	
public : 
	virtual void OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer, FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;
	
protected : 
	virtual void OnActiveGameplayEffectRemoved(const FGameplayEffectRemovalInfo& GameplayEffectRemovalInfo, FActiveGameplayEffectsContainer* ActiveGEContainer) const override;
	
public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, DisplayName = "변경할 State", meta = (GetOptions = "MNYS.YSDeveloperSettings.GetInputStateOptions"))
	FName TargetToChange;

	// 저스트 파생 창처럼 고르면 닫히는 창. 이 State 의 입력으로 새 어빌리티가 켜지면 GE 를 지운다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, DisplayName = "이 State 입력으로 어빌리티가 켜지면 끝")
	bool bEndOnStateInputUsed = false;

	/** State 를 올린 GE 중 가장 늦게 끝나는 것의 끝 시각과 길이. 시간이 정해진 GE 가 없으면 false. */
	static bool FindStateTime(const UAbilitySystemComponent* ASC, FName State, float& OutEndTime, float& OutDuration);

	/** Intent 가 속한 State 를 올린 GE 중 bEndOnStateInputUsed 인 것을 지운다. */
	static void EndWindowsForIntent(UAbilitySystemComponent* ASC, const FGameplayTag& Intent);
};
