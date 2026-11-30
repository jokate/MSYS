// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "YSEQC_ConductorMates.generated.h"

/** 전투 지휘자 명단에서 질의한 몬스터를 뺀 동료의 대기 점. 점을 아직 알리지 않은 동료는 지금 위치. */
UCLASS(meta = (DisplayName = "전투 지휘자 동료 대기 점"))
class MNYS_API UYSEQC_ConductorMates : public UEnvQueryContext
{
	GENERATED_BODY()

public :
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
