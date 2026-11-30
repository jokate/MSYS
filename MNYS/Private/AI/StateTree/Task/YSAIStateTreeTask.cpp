// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTree/Task/YSAIStateTreeTask.h"

#include "StateTreeExecutionContext.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "GameFramework/Controller.h"
#include "Subsystem/YSConductorSubsystem.h"

EStateTreeRunStatus FYSStateTreeTaskBase::EnterState(FStateTreeExecutionContext& Context,
                                                     const FStateTreeTransitionResult& Transition) const
{
	UInstanceDataType* InstanceData = Context.GetInstanceDataPtr<UInstanceDataType>(*this);
	check(InstanceData);

	return InstanceData->EnterState(Context, Transition);
}

EStateTreeRunStatus FYSStateTreeTaskBase::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	UInstanceDataType* InstanceData = Context.GetInstanceDataPtr<UInstanceDataType>(*this);
	check(InstanceData);

	return InstanceData->Tick(Context, DeltaTime);
}

void FYSStateTreeTaskBase::ExitState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	UInstanceDataType* InstanceData = Context.GetInstanceDataPtr<UInstanceDataType>(*this);
	check(InstanceData);

	InstanceData->ExitState(Context, Transition);
}

namespace
{
	const APawn* GetOwnerControllerPawn(const FStateTreeExecutionContext& Context)
	{
		const AController* Controller = Cast<AController>(Context.GetOwner());
		return IsValid(Controller) ? Controller->GetPawn() : nullptr;
	}

	void RememberTargetLocation(FYSStateTree_ClaimWaitPoint& InstanceData, const AActor* Target)
	{
		if ( IsValid(Target) == false )
		{
			InstanceData.bHasTargetLocation = false;
			return;
		}

		InstanceData.bHasTargetLocation = true;
		InstanceData.TargetLocationAtClaim = Target->GetActorLocation();
	}

	// 알린 뒤의 타겟 위치를 모르면 다시 고르지 않는다.
	bool ShouldReassign(const FYSStateTree_ClaimWaitPoint& InstanceData, const AActor* Target)
	{
		if ( InstanceData.bHasTargetLocation == false || IsValid(Target) == false )
		{
			return false;
		}

		return FVector::Dist2D(Target->GetActorLocation(), InstanceData.TargetLocationAtClaim) > InstanceData.ReassignDistance;
	}

	TArray<EYSConductorPermit> MakeRequests(const FYSStateTree_ClaimWaitPoint& InstanceData, const APawn* Pawn)
	{
		const bool bArrived = FVector::Dist2D(Pawn->GetActorLocation(), InstanceData.WaitPoint) <= InstanceData.ArriveTolerance;

		if ( bArrived )
		{
			return InstanceData.RequestPermits;
		}

		return InstanceData.RequestPermits.FilterByPredicate([&InstanceData](EYSConductorPermit Permit)
		{
			return InstanceData.PermitsAfterArrival.Contains(Permit) == false;
		});
	}
}

EStateTreeRunStatus FYSClaimWaitPointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	InstanceData.SeenPoint = InstanceData.WaitPoint;
	InstanceData.bClaimed = false;
	InstanceData.bHasTargetLocation = false;
	InstanceData.SentPermits.Reset();

	if ( IsValid(UYSConductorSubsystem::Get(Context.GetWorld())) == false || IsValid(GetOwnerControllerPawn(Context)) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FYSClaimWaitPointTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	const APawn* Pawn = GetOwnerControllerPawn(Context);

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	const AActor* Target = UYSAIPerceptionComponent::GetBestTarget(Cast<AActor>(Context.GetOwner()));

	if ( InstanceData.WaitPoint.Equals(InstanceData.SeenPoint) == false )
	{
		InstanceData.SeenPoint = InstanceData.WaitPoint;
		InstanceData.bClaimed = Conductor->ClaimWaitPoint(Pawn, InstanceData.WaitPoint);
		RememberTargetLocation(InstanceData, Target);
		return InstanceData.bClaimed ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
	}

	if ( InstanceData.bClaimed == false )
	{
		return EStateTreeRunStatus::Running;
	}

	if ( InstanceData.bHasTargetLocation == false )
	{
		RememberTargetLocation(InstanceData, Target);
	}

	if ( ShouldReassign(InstanceData, Target) )
	{
		return EStateTreeRunStatus::Failed;
	}

	const TArray<EYSConductorPermit> Requests = MakeRequests(InstanceData, Pawn);

	if ( Requests != InstanceData.SentPermits )
	{
		InstanceData.SentPermits = Requests;
		Conductor->SetRequests(Pawn, Requests);
	}

	return EStateTreeRunStatus::Running;
}

void FYSClaimWaitPointTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	const APawn* Pawn = GetOwnerControllerPawn(Context);

	InstanceData.SentPermits.Reset();

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	// 받은 박자는 거두지 않는다. 「박자 접근」 상태가 이어서 쓴다.
	Conductor->SetRequests(Pawn, {});
	Conductor->ReleaseWaitPoint(Pawn);
}
