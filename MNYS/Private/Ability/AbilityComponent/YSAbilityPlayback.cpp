// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AbilityComponent/YSAbilityPlayback.h"

#include "AbilitySystemBlueprintLibrary.h"

#include "Ability/YSGameplayAbility.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/AbilityComponent/YSPlaybackAction.h"
#include "Ability/AbilityComponent/YSPlaybackCondition.h"
#include "Ability/AbilityComponent/YSPlaybackMachine.h"
#include "Ability/AbilityComponent/YSPlaybackTask.h"

void UYSAbilityPlaybackBase::Play(const TSharedPtr<FYSPlaybackContext>& Context)
{
	CapturedContext = Context;
	const int32 Serial = ++PlaySerial;
	bDidWork = EnterActions.Num() > 0;

	for ( const UYSPlaybackAction* Action : EnterActions )
	{
		if ( IsValid(Action) )
		{
			Action->Execute(CapturedContext);
		}
	}
	
	// 묶음은 자식을 담으려고 켜진다. 태스크가 없어도 끝나지 않는다.
	if ( Tasks.Num() == 0 && IsGroup() == false )
	{
		RequestTransition(INDEX_NONE);
		return;
	}

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) == false )
		{
			continue;
		}

		Task->Start(this);
		bDidWork |= Task->DidStartWork();

		// 시작하자마자 전환이 확정됐다. 이 노드는 이미 끝났거나 새로 시작됐다.
		if ( PlaySerial != Serial )
		{
			return;
		}
	}
}

bool UYSAbilityPlaybackBase::Resume(const TSharedPtr<FYSPlaybackContext>& Context, const FGameplayTag& InputTag, EYSInputPhase InputPhase)
{
	if ( Context.IsValid() == false )
	{
		return false;
	}

	CapturedContext = Context;
	const int32 Serial = ++PlaySerial;
	bDidWork = false;

	{
		// 경로가 체인을 끝내면 어빌리티가 컨텍스트를 놓는다. 되돌릴 때까지 붙잡아 둔다.
		const TSharedPtr<FYSPlaybackContext> KeptContext = Context;
		TGuardValue<bool> TapOnlyGuard(KeptContext->bTapOnly, true);

		for ( UYSPlaybackTask* Task : Tasks )
		{
			if ( IsValid(Task) && Task->ResolveInputNow(this, InputTag, InputPhase) && PlaySerial != Serial )
			{
				return true;
			}
		}
	}

	// 유지 경로로 남으면 몽타주 없는 노드가 켜진 채 멈춘다. 갈 경로 없음과 같게 본다.
	EndPlay();
	return false;
}

bool UYSAbilityPlaybackBase::HasResumeRoute(const FGameplayTag& InputTag, EYSInputPhase InputPhase, FGameplayTagContainer* OutWaitedInputs) const
{
	bool bHasRoute = false;

	for ( const UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) == false )
		{
			continue;
		}

		const UYSPlaybackTask_WaitInput* WaitInput = Cast<UYSPlaybackTask_WaitInput>(Task);

		if ( OutWaitedInputs != nullptr && IsValid(WaitInput) && WaitInput->InputTag.IsValid() )
		{
			OutWaitedInputs->AddTag(WaitInput->InputTag);
		}

		if ( Task->AcceptsInput(InputTag, InputPhase) == false || Task->OutputRoutes.IsValidIndex(0) == false )
		{
			continue;
		}

		// Resume 는 첫 출력의 경로만 본다. 유지 경로는 갈 경로 없음으로 끝난다.
		for ( const FYSPlaybackRoute& Route : Task->OutputRoutes[0].Routes )
		{
			if ( Route.Target != EYSRouteTarget::Stay )
			{
				bHasRoute = true;
			}
		}
	}

	return bHasRoute;
}

void UYSAbilityPlaybackBase::ReleaseMotionWarp()
{
	// 모션 워프는 몽타주 재생 Task 가 걸었다. 건 쪽이 푼다.
	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) )
		{
			Task->ReleaseMotionWarp();
		}
	}
}

bool UYSAbilityPlaybackBase::HandleInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase)
{
	if ( CapturedContext.IsValid() == false )
	{
		return false;
	}

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) && Task->IsRunning() && Task->HandleInput(InputTag, InputPhase) )
		{
			return true;
		}
	}

	// 못 받은 입력으로 체인을 끝내지 않는다. 다른 어빌리티로 넘길지는 행동 판정이 정하고 그때 끊는다.
	return false;
}

bool UYSAbilityPlaybackBase::HandleInputWindowClosed()
{
	if ( CapturedContext.IsValid() == false )
	{
		return false;
	}

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) && Task->IsRunning() && Task->HandleInputWindowClosed() )
		{
			return true;
		}
	}

	return false;
}

bool UYSAbilityPlaybackBase::IsInLateInput() const
{
	if ( CapturedContext.IsValid() == false )
	{
		return false;
	}

	for ( const UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) && Task->IsRunning() && Task->IsInLateInput() )
		{
			return true;
		}
	}

	return false;
}

void UYSAbilityPlaybackBase::EndPlay()
{
	++PlaySerial;

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) )
		{
			Task->Stop();
		}
	}

	CapturedContext = nullptr;
}

void UYSAbilityPlaybackBase::OnHit(const TArray<FHitResult>& HitResults)
{	
	const int32 Serial = PlaySerial;

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) && Task->IsRunning() )
		{
			Task->HandleHit(HitResults);
		}

		if ( PlaySerial != Serial )
		{
			return;
		}
	}
}

void UYSAbilityPlaybackBase::HandleContextTagChanged()
{
	const int32 Serial = PlaySerial;

	for ( UYSPlaybackTask* Task : Tasks )
	{
		if ( IsValid(Task) && Task->IsRunning() )
		{
			Task->HandleContextTagChanged();
		}

		if ( PlaySerial != Serial )
		{
			return;
		}
	}
}

bool UYSAbilityPlaybackBase::RequestTransition(int32 NextNodeIndex)
{
	FYSPlaybackMachine* Machine = CapturedContext.IsValid() ? CapturedContext->Machine : nullptr;

	if ( Machine == nullptr )
	{
		return false;
	}

	if ( NextNodeIndex == INDEX_NONE )
	{
		Machine->Finish();
		return true;
	}

	// 상태 기계가 끝낼 노드의 EndPlay(모든 EndTask)를 켤 노드의 Play 보다 먼저 부른다.
	Machine->Transition(NextNodeIndex);
	return true;
}

bool UYSAbilityPlaybackBase::TryResolveRoutes(const TArray<FYSPlaybackRoute>& Routes)
{
	if ( CapturedContext.IsValid() == false )
	{
		return false;
	}

	const FYSPlaybackMachine* Machine = CapturedContext->Machine;

	for ( const FYSPlaybackRoute& Route : Routes )
	{
		if ( AreConditionsSatisfied(Route.Conditions, CapturedContext) == false )
		{
			continue;
		}

		// 행동이 할 수 없는 경로(넘길 어빌리티가 시작 못 함)는 건너뛰어 다음 경로로 간다. 지금 어빌리티는 끊기지 않는다.
		if ( AreActionsReady(Route.Actions, CapturedContext) == false )
		{
			continue;
		}

		// 들어갈 수 없는 목적지(진입 경로를 못 고르는 묶음)는 입력을 먹기 전에 건너뛴다.
		if ( Route.Target == EYSRouteTarget::Node && Machine != nullptr && Machine->CanEnter(Route.NextNodeIndex) == false )
		{
			continue;
		}

		// 전환이 확정된 시점에만 부른다 — 여기서 입력이 소비된다.
		ConsumeConditions(Route.Conditions, CapturedContext);

		// 행동은 전환보다 먼저 돈다. 체인이 끝나면 어빌리티의 이벤트 대기 Task 가 함께 죽어 이벤트를 받을 곳이 없다.
		const int32 Serial = PlaySerial;
		const int32 Epoch = Machine != nullptr ? Machine->GetEpoch() : 0;

		ExecuteActions(Route.Actions, CapturedContext);

		// 행동이 일으킨 이벤트가 이미 전이했다. 묶음은 자식만 바뀌어도 여기서 멈춘다.
		if ( PlaySerial != Serial || ( Machine != nullptr && Machine->GetEpoch() != Epoch ) )
		{
			return true;
		}

		switch ( Route.Target )
		{
		case EYSRouteTarget::Stay :
			return true;
		case EYSRouteTarget::Node :
			return RequestTransition(Route.NextNodeIndex);
		default :
			return RequestTransition(INDEX_NONE);
		}
	}

	return false;
}

bool UYSAbilityPlaybackBase::AreActionsReady(const TArray<TObjectPtr<UYSPlaybackAction>>& Actions, const TSharedPtr<FYSPlaybackContext>& Context)
{
	for ( const UYSPlaybackAction* Action : Actions )
	{
		if ( IsValid(Action) && Action->CanExecute(Context) == false )
		{
			return false;
		}
	}

	return true;
}

bool UYSAbilityPlaybackBase::AreConditionsSatisfied(const TArray<FInstancedStruct>& Conditions, const TSharedPtr<FYSPlaybackContext>& Context)
{
	// 조건은 AND 결합이다. 하나라도 실패하면 나머지는 볼 필요가 없다.
	for ( const FInstancedStruct& InstancedStruct : Conditions )
	{
		const FYSPlaybackCondition* Condition = InstancedStruct.GetPtr<FYSPlaybackCondition>();

		if ( Condition == nullptr )
		{
			continue;
		}

		if ( Condition->Evaluate(Context) == false )
		{
			return false;
		}
	}

	return true;
}

void UYSAbilityPlaybackBase::ConsumeConditions(const TArray<FInstancedStruct>& Conditions, const TSharedPtr<FYSPlaybackContext>& Context)
{
	for ( const FInstancedStruct& InstancedStruct : Conditions )
	{
		if ( const FYSPlaybackCondition* Condition = InstancedStruct.GetPtr<FYSPlaybackCondition>() )
		{
			Condition->OnConditionEvaluatedComplete(Context);
		}
	}
}

void UYSAbilityPlaybackBase::ExecuteActions(const TArray<TObjectPtr<UYSPlaybackAction>>& Actions, const TSharedPtr<FYSPlaybackContext>& Context)
{
	for ( const UYSPlaybackAction* Action : Actions )
	{
		if ( IsValid(Action) )
		{
			Action->Execute(Context);
		}
	}
}
