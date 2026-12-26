// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StateTreePropertyRef.h"
#include "StateTreeTaskBase.h"
#include "YSAIStateTreeTaskInstanceData.h"
#include "General/YSEnum.h"
#include "UObject/Object.h"
#include "YSAIStateTreeTask.generated.h"


USTRUCT()
struct MNYS_API FYSStateTreeTaskBase : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	
public : 
	using UInstanceDataType = UYSAIStateTreeTaskInstanceData;
	
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticClass(); }
	
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "타겟팅 처리")
struct MNYS_API FYSTargetingTask : public FYSStateTreeTaskBase
{
	GENERATED_BODY()
	
public :
	using UInstanceDataType = UYSAIStateTreeTask_TargetActor;
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticClass(); }
};

USTRUCT(DisplayName = "어빌리티 사용")
struct MNYS_API FYSUseAbilityTask : public FYSStateTreeTaskBase
{
	GENERATED_BODY()

public :
	using UInstanceDataType = UYSAIStateTreeTask_UseAbility;
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticClass(); }
};

USTRUCT()
struct MNYS_API FYSStateTree_ClaimWaitPoint
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, Category = "Input", meta = (DisplayName = "대기 점"))
	FVector WaitPoint = FVector::ZeroVector;

	// 목적지가 아니라 알리는 적과 듣는 적 사이의 거리다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "cm"))
	float EventRange = 3000.f;

	// 같은 점을 다시 알리는 간격. 0 이면 매 틱 알린다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "s"))
	float Interval = 0.5f;

	// 들어갈 때 입력에 남아 있던 앞 주기의 점. 이 값에서 바뀌어야 새로 고른 점으로 본다.
	UPROPERTY()
	FVector SeenPoint = FVector::ZeroVector;

	// 이번에 들어와 점을 알렸는지. 알린 뒤에만 다시 알린다.
	UPROPERTY()
	bool bClaimed = false;

	UPROPERTY()
	float TimeLeft = 0.f;
};

/** 걷기 · 쉬기를 묶은 대기 상태에 둔다. 점을 Team Sense 로 알린다. 알릴 때 명단에 없거나 지휘자나 Pawn 이 없으면 실패하므로 그 상태에 「끝남 → Root」 전이가 있어야 한다. */
USTRUCT(DisplayName = "대기 점 알리기")
struct MNYS_API FYSClaimWaitPointTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

public :
	using FInstanceDataType = FYSStateTree_ClaimWaitPoint;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct MNYS_API FYSStateTree_KeepWaitPoint
{
	GENERATED_BODY()

public :
	// Run Env Query 의 Result 처럼 흐름의 매개변수 「대기 점」에 바로 쓴다.
	UPROPERTY(EditAnywhere, Category = "Out", meta = (DisplayName = "대기 점", RefType = "/Script/CoreUObject.Vector"))
	FStateTreePropertyRef WaitPoint;

	// 흐름의 매개변수 「동료 떨어짐 거리」에 바인딩한다. 0 이면 동료를 보지 않는다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "동료 떨어짐 거리", ClampMin = "0", Units = "cm"))
	float MateSpacing = 0.f;
};

/** 판단 흐름에 들어올 때 지난 대기 점을 다시 쓸 수 있으면 그 점을 내보내고 성공한다. 못 쓰면 실패하므로 실패 전이가 EQS 로 가야 한다. */
USTRUCT(DisplayName = "대기 점 유지")
struct MNYS_API FYSKeepWaitPointTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

public :
	using FInstanceDataType = FYSStateTree_KeepWaitPoint;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "타겟 주시 (이 상태 동안만)")
struct MNYS_API FYSFocusTargetTask : public FYSStateTreeTaskBase
{
	GENERATED_BODY()

public :
	using UInstanceDataType = UYSAIStateTreeTask_FocusTarget;
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticClass(); }
};