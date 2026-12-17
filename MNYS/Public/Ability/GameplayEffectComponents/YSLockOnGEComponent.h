// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSGameplayEffectComponent.h"
#include "YSLockOnGEComponent.generated.h"

/** GE 를 건 공격자에게 락온한다. 원거리 판정이었으면 공격자가 공격 사정거리 안일 때만 바꾸고, 밖이면 지금 타겟을 지킨다. */
UCLASS(DisplayName = "버프 대상 락온 (플레이어 한정)")
class MNYS_API UYSLockOnGEComponent : public UYSGameplayEffectComponent
{
	GENERATED_BODY()
	
public : 
	virtual void OnActiveGameplayEffectRemoved(const FGameplayEffectRemovalInfo& GameplayEffectRemovalInfo, FActiveGameplayEffectsContainer* ActiveGEContainer) const override;
	virtual void OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer, FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;
};
