// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryTest.h"
#include "YSEnvQueryTest_HasGameplayEffect.generated.h"

class UGameplayEffect;

/** 액터에 지정한 GE 가 걸려 있는가. 「버프가 안 걸린 아군」처럼 BoolValue 를 끄고 걸러 쓴다. */
UCLASS(DisplayName = "게임 플레이 이펙트 보유")
class MNYS_API UYSEnvQueryTest_HasGameplayEffect : public UEnvQueryTest
{
	GENERATED_BODY()

public :
	UYSEnvQueryTest_HasGameplayEffect();

	virtual void RunTest(FEnvQueryInstance& QueryInstance) const override;

	virtual FText GetDescriptionTitle() const override;

public :
	UPROPERTY(EditDefaultsOnly, Category = "YS | Effect", meta = (DisplayName = "게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffect;
};
