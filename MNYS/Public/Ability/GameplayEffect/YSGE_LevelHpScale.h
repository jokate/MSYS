// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "YSGE_LevelHpScale.generated.h"

/** 레벨 체력 배율을 최대 체력에 곱해 둔다. 값은 UYSAbilitySystemComponent::ApplyLevelHpScale 이 SetByCaller 이름으로 넣는다. */
UCLASS()
class MNYS_API UYSGE_LevelHpScale : public UGameplayEffect
{
	GENERATED_BODY()

public :
	UYSGE_LevelHpScale();

	static const FName ScaleName;
};
