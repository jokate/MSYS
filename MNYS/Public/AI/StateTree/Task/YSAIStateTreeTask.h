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

	// 이동 태스크가 수용 반경만큼 앞에서 멈추는 것을 받는다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "대기 점 도착 여유 (cm)", ClampMin = "0"))
	float ArriveTolerance = 100.f;

	// 목적지가 아니라 알리는 적과 듣는 적 사이의 거리다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "cm"))
	float EventRange = 3000.f;

	// 같은 점을 다시 알리는 간격. 0 이면 매 틱 알린다.
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", Units = "s"))
	float Interval = 0.5f;

	// 들어갈 때 입력에 남아 있던 앞 주기의 점. 이 값에서 바뀌어야 새로 고른 점으로 본다.
	UPROPERTY()
	FVector SeenPoint = FVector::ZeroVector;

	// 이번에 들어와 점을 알렸는지. 알린 뒤에만 다시 알리고 도착을 알린다.
	UPROPERTY()
	bool bClaimed = false;

	UPROPERTY()
	float TimeLeft = 0.f;
};

/** 걷기 · 쉬기를 묶은 대기 상태에 둔다. 점을 Team Sense 로 알리고, 그 점과 닿았는지를 AI 컨트롤러에 적는다. 알릴 때 명단에 없거나 지휘자나 Pawn 이 없으면 실패하므로 그 상태에 「끝남 → Root」 전이가 있어야 한다. */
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

USTRUCT()
struct MNYS_API FYSStateTree_RequestPermits
{
	GENERATED_BODY()

public :
	// 비어 있으면 아무 허락도 신청하지 않는다.
	UPROPERTY(EditAnywhere, Category = "Input", meta = (DisplayName = "신청할 허락"))
	TArray<EYSConductorPermit> RequestPermits;

	// 참이면 신청을 비운다.
	UPROPERTY(EditAnywhere, Category = "Input", meta = (DisplayName = "어빌리티 도는 중"))
	bool bIsAbilityActive = false;

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (DisplayName = "도착해야 보내는 허락"))
	TArray<EYSConductorPermit> PermitsAfterArrival;

	UPROPERTY()
	TArray<EYSConductorPermit> SentPermits;
};

/** 판단 흐름 자리 상태에 둔다. 흐름이 무엇이든 그 자리에 있는 동안만 지휘자에 허락을 신청하고, 떠날 때 신청과 「도착함」을 되돌린다. Details 에 Tasks 칸이 안 보이는 링크 상태에 붙으므로 MCP 로 고친다. */
USTRUCT(DisplayName = "허락 신청")
struct MNYS_API FYSRequestPermitsTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

public :
	using FInstanceDataType = FYSStateTree_RequestPermits;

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