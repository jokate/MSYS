// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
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

	// 비어 있으면 아무 허락도 신청하지 않는다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "신청할 허락"))
	TArray<EYSConductorPermit> RequestPermits;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "도착해야 보내는 허락"))
	TArray<EYSConductorPermit> PermitsAfterArrival = { EYSConductorPermit::Jab };

	// 이동 태스크가 수용 반경만큼 앞에서 멈추는 것을 받는다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "대기 점 도착 여유 (cm)", ClampMin = "0"))
	float ArriveTolerance = 100.f;

	// 점을 알린 뒤 타겟이 이만큼 움직이면 실패해 다시 고르게 한다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "대기 점 다시 고르기 거리 (cm)", ClampMin = "0"))
	float ReassignDistance = 300.f;

	// 들어갈 때 입력에 남아 있던 앞 주기의 점. 이 값에서 바뀌어야 새로 고른 점으로 본다.
	UPROPERTY()
	FVector SeenPoint = FVector::ZeroVector;

	UPROPERTY()
	bool bClaimed = false;

	UPROPERTY()
	bool bHasTargetLocation = false;

	UPROPERTY()
	FVector TargetLocationAtClaim = FVector::ZeroVector;

	UPROPERTY()
	TArray<EYSConductorPermit> SentPermits;
};

/** 걷기 · 쉬기를 묶은 대기 상태에 둔다. 점을 알린 뒤 신청할 허락이 바뀔 때마다 지휘자에 보내고, 떠날 때 점과 신청을 거둔다. 다시 고르기는 실패로 알리므로 그 상태에 「끝남 → Root」 전이가 있어야 한다. */
USTRUCT(DisplayName = "대기 점 알리기")
struct MNYS_API FYSClaimWaitPointTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

public :
	using FInstanceDataType = FYSStateTree_ClaimWaitPoint;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "타겟 주시 (이 상태 동안만)")
struct MNYS_API FYSFocusTargetTask : public FYSStateTreeTaskBase
{
	GENERATED_BODY()

public :
	using UInstanceDataType = UYSAIStateTreeTask_FocusTarget;
	virtual const UStruct* GetInstanceDataType() const override { return UInstanceDataType::StaticClass(); }
};