// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTree/Task/YSAIStateTreeTask.h"

#include "StateTreeExecutionContext.h"
#include "Character/YSMonster.h"
#include "Data/YSDataStruct.h"
#include "GameFramework/Controller.h"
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

	APawn* GetOwnerControllerPawn(const FStateTreeExecutionContext& Context)
	{
		const AController* Controller = Cast<AController>(Context.GetOwner());
		return IsValid(Controller) ? Controller->GetPawn() : nullptr;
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
			return InstanceData.PermitsAfterArrival.Contains(Permit) == false || InstanceData.EarlyPermits.Contains(Permit);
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

	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	const APawn* Pawn = GetOwnerControllerPawn(Context);

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	Conductor->SetArrived(Pawn, false);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FYSClaimWaitPointTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());
	APawn* Pawn = GetOwnerControllerPawn(Context);

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Failed;
	}

	if ( InstanceData.WaitPoint.Equals(InstanceData.SeenPoint) == false )
	{
		InstanceData.SeenPoint = InstanceData.WaitPoint;
		InstanceData.bClaimed = ReportTeamEvent(InstanceData, Conductor, Pawn);
		return InstanceData.bClaimed ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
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

	Conductor->SetArrived(Pawn, FVector::Dist2D(Pawn->GetActorLocation(), InstanceData.WaitPoint) <= InstanceData.ArriveTolerance);
	return EStateTreeRunStatus::Running;
}

void FYSClaimWaitPointTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	Conductor->SetArrived(GetOwnerControllerPawn(Context), false);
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
	const APawn* Pawn = GetOwnerControllerPawn(Context);

	if ( IsValid(Conductor) == false || IsValid(Pawn) == false )
	{
		return EStateTreeRunStatus::Running;
	}

	TArray<EYSConductorPermit> Requests = MakeRequests(InstanceData, Conductor->IsArrived(Pawn));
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
	const APawn* Pawn = GetOwnerControllerPawn(Context);

	InstanceData.SentPermits.Reset();

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	// 받은 박자는 거두지 않는다. 「박자 접근」 상태가 이어서 쓴다.
	Conductor->SetRequests(Pawn, {});
	Conductor->SetArrived(Pawn, true);
}
