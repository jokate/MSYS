// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "General/YSEnum.h"
#include "StateTreeConditionBase.h"
#include "UObject/Object.h"
#include "YSAIStateTreeConditionInstanceData.generated.h"


class AYSAIController;

USTRUCT()
struct FYSTargetingActorInstancedData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere)
	bool bInvert = false;
};

USTRUCT()
struct MNYS_API FYSAIStateTreeConditionBase : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	
public : 
	virtual AYSAIController* GetAIControllerFromContext(FStateTreeExecutionContext& Context) const;
};


USTRUCT(DisplayName = "타겟팅 액터가 존재하는가?")
struct MNYS_API FYSTargetingActorCondition : public FYSAIStateTreeConditionBase
{
	GENERATED_BODY()
	
public : 
	using UInstanceDataType = FYSTargetingActorInstancedData;
	
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
	
};



USTRUCT()
struct FYSHasTagConditionInstancedData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere)
	bool bInvert = false;
	
	UPROPERTY(EditAnywhere)
	bool bConsiderationWorld = false;
	
	UPROPERTY(EditAnywhere)
	FGameplayTag ConsiderationTag;
};

USTRUCT(DisplayName = "태그가 현재 존재하는가?")
struct MNYS_API FYSHasTagCondition : public FYSAIStateTreeConditionBase
{
	GENERATED_BODY()
	
public : 
	using UInstanceDataType = FYSHasTagConditionInstancedData;

	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

};



USTRUCT()
struct FYSConductorPermitConditionInstancedData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	bool bInvert = false;

	UPROPERTY(EditAnywhere)
	EYSConductorPermit Permit = EYSConductorPermit::Beat;
};

/** 회복 중인 허락은 없는 것으로 본다. */
USTRUCT(DisplayName = "전투 지휘자 허락 있음")
struct MNYS_API FYSConductorPermitCondition : public FYSAIStateTreeConditionBase
{
	GENERATED_BODY()

public :
	using UInstanceDataType = FYSConductorPermitConditionInstancedData;

	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

};



USTRUCT()
struct FYSWaitPointKeptConditionInstancedData
{
	GENERATED_BODY()

	// 흐름의 매개변수 「동료 떨어짐 거리」에 바인딩한다. 0 이면 동료를 보지 않는다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "동료 떨어짐 거리", ClampMin = "0", Units = "cm"))
	float MateSpacing = 0.f;

	UPROPERTY(EditAnywhere)
	bool bInvert = false;
};

/** 걷는 동안 EQS 를 다시 돌릴지 가를 때 쓴다. */
USTRUCT(DisplayName = "대기 점 유지 가능")
struct MNYS_API FYSWaitPointKeptCondition : public FYSAIStateTreeConditionBase
{
	GENERATED_BODY()

public :
	using UInstanceDataType = FYSWaitPointKeptConditionInstancedData;

	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

};
