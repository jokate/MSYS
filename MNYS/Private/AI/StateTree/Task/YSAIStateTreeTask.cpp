// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTree/Task/YSAIStateTreeTask.h"

#include "StateTreeExecutionContext.h"
#include "AI/YSAIController.h"
#include "Character/YSMonster.h"
#include "Data/YSDataStruct.h"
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
	void FilterBySpecies(const APawn* Pawn, TArray<EYSConductorPermit>& InOutPermits)
	{
		const AYSMonster* Monster = Cast<AYSMonster>(Pawn);
		const FYSMonsterSpecies* Species = IsValid(Monster) ? Monster->FindSpecies() : nullptr;

		if ( Species == nullptr || Species->AllowedPermits.IsEmpty() )
		{
			return;
		}

		InOutPermits.RemoveAll([Species](EYSConductorPermit Permit) { return Species->AllowedPermits.Contains(Permit) == false; });
	}

	TArray<EYSConductorPermit> MakeRequests(const FYSStateTree_RequestPermits& InstanceData, bool bArrived)
	{
		if ( InstanceData.bIsAbilityActive )
		{
			return {};
		}

		if ( bArrived )
		{
			return InstanceData.RequestPermits;
		}

		return InstanceData.RequestPermits.FilterByPredicate([&InstanceData](EYSConductorPermit Permit)
		{
			return InstanceData.PermitsAfterArrival.Contains(Permit) == false;
		});
	}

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

	Controller->SetArrived(false);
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

	Controller->SetArrived(FVector::Dist2D(Pawn->GetActorLocation(), InstanceData.WaitPoint) <= InstanceData.ArriveTolerance);
	return EStateTreeRunStatus::Running;
}

void FYSClaimWaitPointTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());

	if ( IsValid(Controller) == false )
	{
		return;
	}

	Controller->SetArrived(false);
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

EStateTreeRunStatus FYSRequestPermitsTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	// 들어온 틱에는 보내지 않는다. 흐름이 아직 「도착함」을 내리기 전이라 도착해야 보내는 허락이 먼저 나간다.
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	InstanceData.SentPermits.Reset();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FYSRequestPermitsTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	const AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());
	const APawn* Pawn = IsValid(Controller) ? Controller->GetPawn() : nullptr;

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Running;
	}

	TArray<EYSConductorPermit> Requests = MakeRequests(InstanceData, Controller->IsArrived());
	FilterBySpecies(Pawn, Requests);

	if ( Requests == InstanceData.SentPermits )
	{
		return EStateTreeRunStatus::Running;
	}

	InstanceData.SentPermits = Requests;
	Conductor->SetRequests(Pawn, Requests);
	return EStateTreeRunStatus::Running;
}

void FYSRequestPermitsTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	AYSAIController* Controller = Cast<AYSAIController>(Context.GetOwner());

	InstanceData.SentPermits.Reset();

	if ( IsValid(Controller) == false )
	{
		return;
	}

	Controller->SetArrived(true);

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	// 받은 박자는 거두지 않는다. 「박자 접근」 상태가 이어서 쓴다.
	Conductor->SetRequests(Controller->GetPawn(), {});
}
