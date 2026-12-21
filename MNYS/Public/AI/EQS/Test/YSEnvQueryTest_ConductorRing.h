// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryTest.h"
#include "YSEnvQueryTest_ConductorRing.generated.h"

/** 점이 질의 주인의 링 안이면 1, 링에서 벗어난 거리만큼 줄어 Falloff 에서 0. 링은 쥔 허락의 링, 없으면 종 행의 선호 링이다. */
UCLASS(DisplayName = "전투 지휘자 링")
class MNYS_API UYSEnvQueryTest_ConductorRing : public UEnvQueryTest
{
	GENERATED_BODY()

public :
	UYSEnvQueryTest_ConductorRing();

	virtual void RunTest(FEnvQueryInstance& QueryInstance) const override;

	virtual FText GetDescriptionTitle() const override;

public :
	// 링의 중심. 대개 플레이어다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Conductor", meta = (DisplayName = "중심"))
	TSubclassOf<UEnvQueryContext> Center;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Conductor", meta = (DisplayName = "링 밖 0 이 되는 거리 (cm)", ClampMin = "1"))
	float Falloff = 300.f;
};
