// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"
#include "YSAIAbilitySystemComponent.generated.h"

/** 몬스터의 ASC. 지금 쓸 스킬과 노리는 스킬을 들고 있다. */
UCLASS()
class MNYS_API UYSAIAbilitySystemComponent : public UYSAbilitySystemComponent
{
	GENERATED_BODY()

public:
	/** 이번 프레임의 스킬 선택. 프레임마다 처음 불릴 때 한 번 계산한다. */
	const FYSAIAbilitySelection& GetAbilitySelection();

private:
	FYSAIAbilitySelection AbilitySelection;
	uint64 SelectionFrame = MAX_uint64;
};
