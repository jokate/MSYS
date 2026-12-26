// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "StateTreeEvaluatorBase.h"
#include "AI/StateTree/Condition/YSAIStateTreeConditionInstanceData.h"
#include "General/YSEnum.h"
#include "UObject/Object.h"
#include "YSStateTreeEvaluator.generated.h"

class UEnvQuery;
USTRUCT(BlueprintType)
struct FYSStateTree_TargetInstancedData
{
	GENERATED_BODY()
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
	TObjectPtr<AActor> BestTarget = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
	TArray<TObjectPtr<AActor>> SkillTargets;
};

USTRUCT(DisplayName = "타겟팅 정보 가져오기")
struct MNYS_API FYSStateTreeEvaluatorTarget : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	
public : 
	using FInstanceDataType = FYSStateTree_TargetInstancedData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual void Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void TreeStop(FStateTreeExecutionContext& Context) const override;
};


USTRUCT(BlueprintType)
struct FYSStateTree_AbilityActivation
{
	GENERATED_BODY()
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
	FGameplayAbilitySpecHandle BestAbilitySpecHandle; 
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
	bool bIsEnableActivateAbility = false;
	
	// 만약 어빌리티 사용을 하려고 했는데 실패한 경우, Reposition을 잡아주기 위한 포지셔닝 EQS
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output")
	TObjectPtr<UEnvQuery> EnvQueryInstance = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output", meta = (DisplayName = "어빌리티 도는 중"))
	bool bIsAbilityActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output", meta = (DisplayName = "움직임"))
	EYSAIMoveIntent MoveIntent = EYSAIMoveIntent::Wait;

	// 노리는 스킬의 사거리 안쪽. Move To 의 Acceptable Radius 에 바인딩한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Output", meta = (DisplayName = "접근 반경"))
	float ApproachRadius = 0.f;
};

USTRUCT(DisplayName = "스킬 사용 관련 정보 캐싱")
struct MNYS_API FYSStateTreeEvaluatorAbilityActivation : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()
	
public : 
	using FInstanceDataType = FYSStateTree_AbilityActivation;
	
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};


USTRUCT(BlueprintType)
struct FYSStateTree_ConductorSlot
{
	GENERATED_BODY()

public :
	// 트리가 멈출 때는 빙의가 이미 풀렸을 수 있다. 등록한 폰을 들고 있다가 그 폰을 뺀다.
	UPROPERTY()
	TWeakObjectPtr<APawn> RegisteredPawn;
};

/** 트리 시작에 전투 지휘자 명단에 넣고 끝에 뺀다. 이 평가자가 있는 상태 트리의 적만 대기 점을 나누고 지표에 남는다. */
USTRUCT(DisplayName = "대기 자리 읽기")
struct MNYS_API FYSStateTreeEvaluatorConductorSlot : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()

public :
	using FInstanceDataType = FYSStateTree_ConductorSlot;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void TreeStop(FStateTreeExecutionContext& Context) const override;
};