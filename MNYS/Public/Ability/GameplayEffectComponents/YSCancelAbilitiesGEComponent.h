// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSGameplayEffectComponent.h"
#include "YSCancelAbilitiesGEComponent.generated.h"

class UGameplayAbility;

/** GE 가 걸리는 순간 진행 중인 어빌리티를 끊는다. 그 뒤 새로 켜는 것은 막지 않는다. */
UCLASS(DisplayName = "진행 중인 어빌리티 끊기")
class MNYS_API UYSCancelAbilitiesGEComponent : public UYSGameplayEffectComponent
{
	GENERATED_BODY()

public :
	virtual void OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer, FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;

public :
	// 파생까지 끊는다. 비우면 아무것도 끊지 않는다. 피격 · 사망 어빌리티가 들어가지 않게 좁게 잡는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Cancel", meta = (DisplayName = "끊을 어빌리티 클래스"))
	TArray<TSubclassOf<UGameplayAbility>> AbilityClasses;
};
