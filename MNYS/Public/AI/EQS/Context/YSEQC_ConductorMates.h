// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "YSEQC_ConductorMates.generated.h"

class AAIController;

/** 질의한 몬스터의 퍼셉션에서 지금 감지 중인 동료의 Team 자극 위치. 알리지 않은 동료의 현재 위치는 주지 않는다. */
UCLASS(meta = (DisplayName = "전투 지휘자 동료 대기 점"))
class MNYS_API UYSEQC_ConductorMates : public UEnvQueryContext
{
	GENERATED_BODY()

public :
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;

	/** EQS 와 대기 점 유지 판정이 같은 값을 본다. */
	static void CollectMatePoints(const AAIController* Controller, TArray<FVector>& OutPoints);
};
