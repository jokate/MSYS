// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTree/Task/YSAIStateTreeTask.h"

#include "StateTreeExecutionContext.h"
#include "AI/YSAIController.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISense_Team.h"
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
	bool ReportTeamEvent(FYSStateTree_ClaimWaitPoint& InstanceData, const UYSConductorSubsystem* Conductor, APawn* Pawn)
	{
		// 명단에서 빠진 처치된 적의 트리가 아직 돌아도 다시 알리지 않게 한다.
		if ( FYSConductorMember::Find(Conductor->GetMembers(), Pawn) == nullptr )
		{
			return false;
		}

		const FAITeamStimulusEvent Event(Pawn, Pawn, InstanceData.WaitPoint, InstanceData.EventRange);
		UAIPerceptionSystem::OnEvent(Pawn->GetWorld(), Event);
		InstanceData.TimeLeft = InstanceData.Interval;
		return true;
	}
}

EStateTreeRunStatus FYSClaimWaitPointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	InstanceData.SeenPoint = InstanceData.WaitPoint;
	InstanceData.bClaimed = false;

	AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());

	if ( IsValid(UYSConductorSubsystem::Get(Context.GetWorld())) == false || IsValid(Controller) == false || IsValid(Controller->GetPawn()) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FYSClaimWaitPointTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());
	APawn* Pawn = IsValid(Controller) ? Controller->GetPawn() : nullptr;

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	if ( InstanceData.WaitPoint.Equals(InstanceData.SeenPoint) == false )
	{
		InstanceData.SeenPoint = InstanceData.WaitPoint;
		InstanceData.bClaimed = ReportTeamEvent(InstanceData, Conductor, Pawn);

		if ( InstanceData.bClaimed == false )
		{
			return EStateTreeRunStatus::Failed;
		}

		Controller->RememberWaitPoint(InstanceData.WaitPoint);
		return EStateTreeRunStatus::Running;
	}

	if ( InstanceData.bClaimed == false )
	{
		return EStateTreeRunStatus::Running;
	}

	InstanceData.TimeLeft -= DeltaTime;

	if ( InstanceData.TimeLeft <= 0.f && ReportTeamEvent(InstanceData, Conductor, Pawn) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FYSKeepWaitPointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	const AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());
	FVector* WaitPoint = InstanceData.WaitPoint.GetMutablePtr<FVector>(Context);

	if ( IsValid(Controller) == false || WaitPoint == nullptr )
	{
		return EStateTreeRunStatus::Failed;
	}

	return Controller->FindKeptWaitPoint(InstanceData.MateSpacing, *WaitPoint) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}
