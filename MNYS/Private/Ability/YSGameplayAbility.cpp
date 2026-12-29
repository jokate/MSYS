// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/YSGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "YSAbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Ability/EventAction/YSAbilityEventAction.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/AbilityComponent/YSPlaybackGraphAsset.h"
#include "AnimNotifyState/YSAnimNotifyState_SendGameplayTagEvent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "Character/Components/YSTargetingComponent.h"
#include "General/YSGameplayTag.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"
#include "Subsystem/YSWorldTagSubsystem.h"

namespace YSPlaybackPreview
{
	// 누르기 전이라 입력 기록이 없다. 이 의도의 누름 조건만 참으로 보고 나머지는 그래프 조건 그대로 평가한다. 소비(OnConditionEvaluatedComplete)는 부르지 않는다.
	bool AreConditionsSatisfied(const TArray<FInstancedStruct>& Conditions, const TSharedPtr<FYSPlaybackContext>& Context, const FGameplayTag& Intent)
	{
		for ( const FInstancedStruct& InstancedStruct : Conditions )
		{
			const FYSPlaybackCondition* Condition = InstancedStruct.GetPtr<FYSPlaybackCondition>();

			if ( Condition == nullptr )
			{
				continue;
			}

			const FYSPlaybackCondition_Input* InputCondition = InstancedStruct.GetPtr<FYSPlaybackCondition_Input>();

			if ( InputCondition != nullptr && InputCondition->bInvert == false && InputCondition->InputHistory.InputTag == Intent && InputCondition->InputHistory.InputPhase == EYSInputPhase::Pressed )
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

	// 경로 고르기(UYSAbilityPlaybackBase::TryResolveRoutes)와 같은 순서 · 같은 거르기로 통과한 첫 경로.
	const FYSPlaybackRoute* FindRoute(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, const TArray<FYSPlaybackRoute>& Routes, const TSharedPtr<FYSPlaybackContext>& Context, const FGameplayTag& Intent)
	{
		for ( const FYSPlaybackRoute& Route : Routes )
		{
			if ( AreConditionsSatisfied(Route.Conditions, Context, Intent) == false )
			{
				continue;
			}

			if ( UYSAbilityPlaybackBase::AreActionsReady(Route.Actions, Context) == false )
			{
				continue;
			}

			if ( Route.Target == EYSRouteTarget::Node && FYSPlaybackMachine::CanEnter(Nodes, Route.NextNodeIndex, Context) == false )
			{
				continue;
			}

			return &Route;
		}

		return nullptr;
	}

	const UYSAbilityPlaybackBase* GetDestination(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, const FYSPlaybackRoute* Route)
	{
		if ( Route == nullptr || Route->Target != EYSRouteTarget::Node || Nodes.IsValidIndex(Route->NextNodeIndex) == false )
		{
			return nullptr;
		}

		return Nodes[Route->NextNodeIndex];
	}

	// 묶음은 진입 경로로, 즉시 분기는 그 경로로 내려가 실제로 재생할 노드까지 간다. 상태 기계의 진입 경로 고르기와 같은 깊이 한도.
	const UYSAbilityPlaybackBase* Descend(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, const UYSAbilityPlaybackBase* Node, const TSharedPtr<FYSPlaybackContext>& Context, const FGameplayTag& Intent)
	{
		for ( int32 Depth = 0; Depth < FYSPlaybackMachine::MaxDepth; ++Depth )
		{
			if ( IsValid(Node) == false )
			{
				return nullptr;
			}

			const TArray<FYSPlaybackRoute>* Routes = nullptr;

			if ( const UYSPlaybackGroup* Group = Cast<UYSPlaybackGroup>(Node) )
			{
				Routes = &Group->EntryRoutes;
			}
			else if ( const UYSPlaybackTask_Branch* Branch = Node->Tasks.Num() > 0 ? Cast<UYSPlaybackTask_Branch>(Node->Tasks[0]) : nullptr )
			{
				Routes = Branch->OutputRoutes.IsValidIndex(0) ? &Branch->OutputRoutes[0].Routes : nullptr;
			}
			else
			{
				return Node;
			}

			if ( Routes == nullptr )
			{
				return nullptr;
			}

			Node = GetDestination(Nodes, FindRoute(Nodes, *Routes, Context, Intent));
		}

		return nullptr;
	}
}

FYSAbilityHitContext::FYSAbilityHitContext(AActor* Instigator, UYSGameplayAbility* InOwningAbility)
	: InstigatorActor(Instigator), OwningAbility(InOwningAbility)
{
}

void FYSAbilityHitContext::ReportHit(UObject* HitObject, const TArray<FHitResult>& HitResults)
{
	UYSGameplayAbility* Ability = OwningAbility.Get();

	if ( IsValid(Ability) == false )
	{
		return;
	}

	for ( const FHitResult& HitResult : HitResults )
	{
		AddHitActor(HitResult.GetActor());
		UpdateHitResult(HitObject, HitResult);
	}

	// 플레이백 OnHit 이 노드를 넘기면 듣는 쪽이 보는 노드 번호가 바뀐다. 먼저 알린다.
	if ( UYSAbilitySystemComponent* ASC = Cast<UYSAbilitySystemComponent>(Ability->GetAbilitySystemComponentFromActorInfo()) )
	{
		ASC->OnAbilityHit.Broadcast(Ability, HitResults);
	}

	Ability->GetPlaybackMachine().OnHit(HitResults);
}

void FYSAbilityHitContext::OnOwnerEnded()
{
	EndedEffectScale = GetEffectScale();
	OwningAbility = nullptr;
	HitActors.Reset();
	RecentHitResults.Reset();

	OnOwnerEndedEvent.Broadcast();
	OnOwnerEndedEvent.Clear();
}

float FYSAbilityHitContext::GetEffectScale() const
{
	const UYSGameplayAbility* Ability = OwningAbility.Get();
	return IsValid(Ability) ? Ability->GetEffectScale() : EndedEffectScale;
}

EYSHitTrait FYSAbilityHitContext::GetHitTraits() const
{
	UYSGameplayAbility* Ability = OwningAbility.Get();

	if ( IsValid(Ability) == false )
	{
		return EYSHitTrait::None;
	}

	const UYSAbilityPlaybackBase* Node = Ability->GetPlaybackMachine().GetCurrent();
	const EYSHitTrait NodeTraits = Node != nullptr ? Node->GetHitTraits() : EYSHitTrait::None;

	return NodeTraits | Ability->GetAddedHitTraits();
}

UYSGameplayAbility::UYSGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	PlaybackMachine.SetHost(this);
}

void UYSGameplayAbility::AddRuntimeEffectSpecHandle(const FActiveGameplayEffectHandle& Handle)
{
	AddEndCleanup([WeakASC = TWeakObjectPtr<UAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()), Handle]()
	{
		if ( UAbilitySystemComponent* ASC = WeakASC.Get() )
		{
			ASC->RemoveActiveGameplayEffect(Handle);
		}
	});
}

void UYSGameplayAbility::ActivePlayback(int32 Index)
{
	PlaybackMachine.Transition(Index);
}

void UYSGameplayAbility::OnPlaybackEntering(UYSAbilityPlaybackBase& Node)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

	if ( IsValid(ASC) && Node.OwnedTags.IsEmpty() == false )
	{
		ASC->AddLooseGameplayTags(Node.OwnedTags);
		NodeTagASC = ASC;
		HeldNodeTags.Append(Node.OwnedTags.GetGameplayTagArray());
	}

	// 조준하다 취소해도 쿨다운이 돌지 않게, 시전이 확정되는 노드까지 커밋을 미룰 수 있다.
	if ( Node.bCommitOnEnter == false || bHasCommitted )
	{
		return;
	}

	bHasCommitted = true;
	CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
}

void UYSGameplayAbility::OnPlaybackEntered(UYSAbilityPlaybackBase& Node)
{
	// 묶음은 자식을 담을 뿐이다. 일은 잎이 한다.
	if ( Node.IsGroup() )
	{
		return;
	}

	bPlaybackDidWork |= Node.DidWork();
}

void UYSGameplayAbility::OnPlaybackExited(UYSAbilityPlaybackBase& Node)
{
	UAbilitySystemComponent* ASC = NodeTagASC.Get();

	if ( IsValid(ASC) == false || Node.OwnedTags.IsEmpty() )
	{
		return;
	}

	for ( const FGameplayTag& Tag : Node.OwnedTags )
	{
		if ( HeldNodeTags.RemoveSingle(Tag) > 0 )
		{
			ASC->RemoveLooseGameplayTag(Tag);
		}
	}
}

void UYSGameplayAbility::ReleaseHeldNodeTags()
{
	UAbilitySystemComponent* ASC = NodeTagASC.Get();

	if ( IsValid(ASC) )
	{
		for ( const FGameplayTag& Tag : HeldNodeTags )
		{
			ASC->RemoveLooseGameplayTag(Tag);
		}
	}

	HeldNodeTags.Reset();
}

bool UYSGameplayAbility::CheckCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(ActorInfo->AbilitySystemComponent);
	
	const FYSSkillInfo* SkillInfo = GetSkillInfo();
	
	if ( IsValid(YSASC) == false || SkillInfo == nullptr )
	{
		return true;
	}

	if ( SkillInfo->bHasCooldown == false )
	{
		return true;
	}

	return YSASC->IsOnCooldown(GetClass(), GetMaxCharges()) == false;
}

void UYSGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(ActorInfo->AbilitySystemComponent);
	const FYSSkillInfo* SkillInfo = GetSkillInfo();
	
	if ( IsValid(YSASC) == false || SkillInfo == nullptr )
	{
		return;
	}

	if ( SkillInfo->bHasCooldown == false )
	{
		return;
	}
	
	const float Multiplier = YSASC->GetNumericAttribute(UYSCharacterAttributeSetBase::GetCooldownMultiplierAttribute());
	YSASC->StartCoolDown(GetClass(), SkillInfo->Cooldown * Multiplier);
}

void UYSGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                         const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                         const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());

	EndCleanups.Reset();

	AActor* OwnerActor = GetOwningActorFromActorInfo();

	if ( const UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(OwnerActor) )
	{
		const FActiveGameplayEffectHandle StateHandle = InputStateMachine->ApplyStateEffect(InputState);

		if ( StateHandle.IsValid() )
		{
			AddRuntimeEffectSpecHandle(StateHandle);
		}
	}
	
	if ( bBlockMovementDuringAbility )
	{
		UYSCharacterMovementComponent* MovementComponent = UYSCharacterMovementComponent::Get(OwnerActor);
		
		if ( IsValid(MovementComponent) )
		{
			MovementComponent->SetMovementBlocked(true);
		}
	}

	UYSCharacterMovementComponent* MovementComponent = UYSCharacterMovementComponent::Get(OwnerActor);

	if ( bPassThroughPawnsDuringAbility && IsValid(MovementComponent) )
	{
		MovementComponent->BeginPawnPassThrough(this);

		AddEndCleanup([WeakMovement = TWeakObjectPtr<UYSCharacterMovementComponent>(MovementComponent), this]()
		{
			if ( UYSCharacterMovementComponent* Movement = WeakMovement.Get() )
			{
				Movement->EndPawnPassThrough(this);
			}
		});
	}

	// 지상에서 켜면 의미가 없고, 복구 대상만 늘어난다.
	if ( IsValid(MovementComponent) && MovementComponent->IsFalling() )
	{
		if ( bFreezeInAirDuringAbility )
		{
			MovementComponent->SuspendGravity(this);
			MovementComponent->Velocity = FVector::ZeroVector;

			AddEndCleanup([WeakMovement = TWeakObjectPtr<UYSCharacterMovementComponent>(MovementComponent), this]()
			{
				if ( UYSCharacterMovementComponent* Movement = WeakMovement.Get() )
				{
					Movement->ResumeGravity(this);
				}
			});
		}
			
		YSASC->AddAirUsage(Handle);
	}
	
	_PrepareForAbilityEvent();
	
	HitContext = MakeShared<FYSAbilityHitContext>(GetOwningActorFromActorInfo(), this);
	PlaybackContext = MakeShared<FYSPlaybackContext>();
	bHasCommitted = false;
	bPlaybackDidWork = false;

	// 체인이 동기로 끝나면 EndAbility 가 먼저 도므로 월드 태그를 앞서 더한다 (뒤에 더하면 짝이 되는 제거가 없어 영구히 남음).
	_AddWorldTag();
	SetupPlayBack(TriggerEventData);

	// 일이 시작된 노드 없이 체인이 끝났다(빈 노드 · 범위 밖 · null · 몽타주 재생 실패). 아무것도 안 한 어빌리티에 쿨다운을 걸지 않는다.
	if ( IsActive() == false && bPlaybackDidWork == false )
	{
		return;
	}

	if ( bHasCommitted == false && HasCommitOnEnterNode() == false )
	{
		bHasCommitted = true;
		CommitAbility(Handle, ActorInfo, ActivationInfo);
	}
}

void UYSGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// 취소 방송 중 몽타주 태스크가 '중단'으로 먼저 끝내면, CancelAbility 의 EndAbility 가 한 번 더 온다.
	if ( IsEndAbilityValid(Handle, ActorInfo) == false )
	{
		return;
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

	// 스코프 락으로 미뤄졌으면 그 호출이 다시 들어올 때 정리한다.
	if ( IsActive() )
	{
		return;
	}

	AActor* OwnerActor = GetOwningActorFromActorInfo();

	UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());

	if ( IsValid(YSASC) )
	{
		YSASC->RemoveActiveEffectsWithTags(BuffTags);
	}

	// 실행 중 새 등록이 생겨도 이번 목록만 돌도록 옮겨서 돈다. ASC 유무와 무관하게 돌아야 하므로 위 블록 밖에 둔다.
	{
		TArray<TFunction<void()>> Cleanups = MoveTemp(EndCleanups);
		EndCleanups.Reset();

		for ( int32 i = Cleanups.Num() - 1; i >= 0; --i )
		{
			Cleanups[i]();
		}
	}

	PlaybackMachine.Stop();
	ReleaseHeldNodeTags();
	
	if ( bBlockMovementDuringAbility )
	{
		UYSCharacterMovementComponent* MovementComponent = UYSCharacterMovementComponent::Get(OwnerActor);
		
		if ( IsValid(MovementComponent) )
		{
			MovementComponent->SetMovementBlocked(false);
		}
	}
	
	if ( UYSTargetingComponent* Targeting = UYSTargetingComponent::Get(OwnerActor) )
	{
		Targeting->EndTargeting(this);
	}

	_RemoveWorldTag();

	bHasCommitted = false;

	if ( HitContext.IsValid() )
	{
		if ( bWasCancelled || bCancelling )
		{
			HitContext->ReleaseAllLinkedActors(EYSReleaseReason::Cancelled);
		}

		HitContext->OnOwnerEnded();
	}

	HitContext = nullptr;
	PlaybackContext = nullptr;
}

void UYSGameplayAbility::CancelAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateCancelAbility)
{
	TGuardValue<bool> CancellingGuard(bCancelling, true);
	Super::CancelAbility(Handle, ActorInfo, ActivationInfo, bReplicateCancelAbility);
}

bool UYSGameplayAbility::TryTransition(const FGameplayTag& InputGameplayTag, EYSInputPhase InputPhase)
{
	// 입력 처리 여부를 TryTransition 의 반환으로 알린다 (예: 콤보 입력이 처리됐는지 무시됐는지 구분).
	return PlaybackMachine.HandleInput(InputGameplayTag, InputPhase);
}


void UYSGameplayAbility::NotifyPlaybackChainFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UYSAbilityPlaybackBase* UYSGameplayAbility::GetPlaybackNode(int32 Index)
{
	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& PlaybackArray = GetPlaybackArray();

	if ( PlaybackArray.IsValidIndex(Index) )
	{
		return PlaybackArray[Index];
	}

	return nullptr;
}

void UYSGameplayAbility::EnsureRuntimePlaybacks()
{
	if ( IsValid(PlaybackGraph) == false || PlaybackGraph->Playbacks.Num() == 0 )
	{
		RuntimePlaybacks.Reset();
		return;
	}

	// 같은 컴파일 결과로 이미 사본을 떴으면 그대로 쓴다. 개수만 비교하면 노드를 바꿔 다시 컴파일해도 낡은 사본을 쓴다.
	if ( RuntimePlaybacks.Num() > 0 && CachedPlaybackSerial == PlaybackGraph->CompileSerial )
	{
		return;
	}

	RuntimePlaybacks.Reset(PlaybackGraph->Playbacks.Num());

	for ( const TObjectPtr<UYSAbilityPlaybackBase>& Source : PlaybackGraph->Playbacks )
	{
		// Outer 는 this — 어빌리티 인스턴스마다 자기 사본을 갖고 수명을 같이한다.
		RuntimePlaybacks.Add(IsValid(Source) ? DuplicateObject<UYSAbilityPlaybackBase>(Source, this) : nullptr);
	}

	CachedPlaybackSerial = PlaybackGraph->CompileSerial;
}

bool UYSGameplayAbility::CanStartPlayback(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	// 사본이 아니라 그래프 원본을 본다. 발동 전이라 사본이 없을 수 있고, 조건만 읽는다.
	if ( IsValid(PlaybackGraph) == false )
	{
		return false;
	}

	return FYSPlaybackMachine::CanEnter(PlaybackGraph->Playbacks, 0, Context);
}

bool UYSGameplayAbility::PreviewInput(const FGameplayTag& Intent, const UYSAbilityPlaybackBase*& OutNode)
{
	OutNode = nullptr;

	if ( PlaybackContext.IsValid() == false )
	{
		return false;
	}

	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes = GetPlaybackArray();
	bool bAccepted = false;

	// 상태 기계가 입력 · 창 닫힘을 받는 순서(바깥 묶음 → 잎)와 노드의 태스크 순서를 따른다.
	for ( const int32 Index : PlaybackMachine.GetActiveChain() )
	{
		const UYSAbilityPlaybackBase* Node = Nodes.IsValidIndex(Index) ? Nodes[Index].Get() : nullptr;

		if ( IsValid(Node) == false )
		{
			continue;
		}

		for ( const UYSPlaybackTask* Task : Node->Tasks )
		{
			const UYSPlaybackTask_WaitInput* WaitInput = Cast<UYSPlaybackTask_WaitInput>(Task);

			if ( IsValid(WaitInput) == false || WaitInput->IsRunning() == false || WaitInput->AcceptsInput(Intent, EYSInputPhase::Pressed) == false )
			{
				continue;
			}

			const FYSPlaybackRoute* Route = WaitInput->OutputRoutes.IsValidIndex(0) ? YSPlaybackPreview::FindRoute(Nodes, WaitInput->OutputRoutes[0].Routes, PlaybackContext, Intent) : nullptr;

			if ( Route != nullptr )
			{
				OutNode = YSPlaybackPreview::Descend(Nodes, YSPlaybackPreview::GetDestination(Nodes, Route), PlaybackContext, Intent);
				return true;
			}

			// 창이 닫힐 때 고르는 대기는 경로가 없어도 누름을 받는다. 그 누름은 새 어빌리티로 넘어가지 않는다.
			bAccepted = bAccepted || WaitInput->bWaitInputWindowClose;
		}
	}

	return bAccepted;
}

const UYSAbilityPlaybackBase* UYSGameplayAbility::PreviewStart(const FGameplayTag& Intent, AActor* Instigator) const
{
	// 발동 전이라 사본이 없을 수 있다. CanStartPlayback 처럼 그래프 원본의 조건만 읽는다.
	if ( IsValid(PlaybackGraph) == false || PlaybackGraph->Playbacks.IsValidIndex(0) == false )
	{
		return nullptr;
	}

	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes = PlaybackGraph->Playbacks;
	const TSharedPtr<FYSPlaybackContext> Context = MakeShared<FYSPlaybackContext>();
	Context->OwnerAbility = const_cast<UYSGameplayAbility*>(this);
	Context->Instigator = Instigator;

	return YSPlaybackPreview::Descend(Nodes, Nodes[0], Context, Intent);
}

const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& UYSGameplayAbility::GetPlaybackArray()
{
	EnsureRuntimePlaybacks();

	return RuntimePlaybacks;
}


void UYSGameplayAbility::_ProcessEvent(FGameplayEventData Payload)
{
	if ( EventActionMap.Contains(Payload.EventTag) == false )
	{
		return;
	}

	// 같은 ASC 의 다른 어빌리티가 보낸 이벤트는 받지 않는다. 노티파이 · 피격처럼 보낸 어빌리티가 없는 이벤트는 그대로 받는다.
	const UGameplayAbility* Sender = Payload.ContextHandle.GetAbilityInstance_NotReplicated();

	if ( IsValid(Sender) && Sender != this && Sender->GetAbilitySystemComponentFromActorInfo() == GetAbilitySystemComponentFromActorInfo() )
	{
		return;
	}

	const TArray<UYSAbilityEventAction*>& EventActions = EventActionMap[Payload.EventTag].GetEventActions();

	for ( UYSAbilityEventAction* Action : EventActions )
	{
		if ( IsValid(Action) )
		{
			Action->Execute(this, Payload);
		}
	}
}

void UYSGameplayAbility::_PrepareForAbilityEvent()
{
	for ( auto& EventAction : EventActionMap )
	{
		UAbilityTask_WaitGameplayEvent* Task = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, EventAction.Key, nullptr, false);

		if ( IsValid(Task) )
		{
			Task->EventReceived.AddDynamic(this, &UYSGameplayAbility::_ProcessEvent);
			Task->ReadyForActivation();
		}
	}
}

void UYSGameplayAbility::_AddWorldTag()
{
	UYSWorldTagSubsystem* WorldTagSubsystem = UYSWorldTagSubsystem::Get(this);
	if (WorldTagSubsystem)
	{
		for (const FGameplayTag& Tag : WorldTagContainer)
		{
			WorldTagSubsystem->AddWorldTag(Tag);
		}
	}
}

void UYSGameplayAbility::_RemoveWorldTag()
{
	UYSWorldTagSubsystem* WorldTagSubsystem = UYSWorldTagSubsystem::Get(this);
	if (WorldTagSubsystem)
	{
		for (const FGameplayTag& Tag : WorldTagContainer)
		{
			WorldTagSubsystem->RemoveWorldTag(Tag);
		}
	}
}

void UYSGameplayAbility::OnMontagePlayed()
{
	bool bReplicatedEndAbility = true;
	bool bWasCancelled = true;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, bReplicatedEndAbility, bWasCancelled);
}

void UYSGameplayAbility::OnMontageInterrupted()
{
	bool bReplicatedEndAbility = true;
	bool bWasCancelled = false;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, bReplicatedEndAbility, bWasCancelled);
}

// 해당 부분 리팩토링 필요. 만약에 내부 데이터가 추가 필요한 경우에 날아와야 함.
void UYSGameplayAbility::SetupPlayBack(const FGameplayEventData* TriggerEventData)
{
	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& PlaybackArray = GetPlaybackArray();

	if (!PlaybackArray.IsValidIndex(0))
	{
		return;
	}

	PlaybackContext->OwnerAbility = this;
	PlaybackContext->Instigator = GetOwningActorFromActorInfo();
	PlaybackContext->Machine = &PlaybackMachine;

	// 리플레이 전용...
	int32 StartIndex = 0;
	if ( TriggerEventData != nullptr && TriggerEventData->EventTag == YSTags::Event_Replay )
	{
		StartIndex = FMath::RoundToInt(TriggerEventData->EventMagnitude);
		PlaybackContext->Target = const_cast<AActor*>(TriggerEventData->Target.Get());

		// 비우면 판정 몽타주가 플레이어의 현재 타겟을 본다.
		PlaybackContext->FacingTarget = PlaybackContext->Target;
	}

	ActivePlayback(PlaybackArray.IsValidIndex(StartIndex) ? StartIndex : 0);
}

const FYSSkillInfo* UYSGameplayAbility::GetSkillInfo() const
{
	if ( SkillRow.IsNull() )
	{
		return nullptr;
	}
	
	return SkillRow.GetRow<FYSSkillInfo>(TEXT("context"));
}

int32 UYSGameplayAbility::GetMaxCharges() const
{
	const FYSSkillInfo* SkillInfo = GetSkillInfo();

	if ( SkillInfo == nullptr )
	{
		return 1;
	}

	return FMath::Max(SkillInfo->MaxCharges, 1);
}

FName UYSGameplayAbility::GetCooldownGroup() const
{
	const FYSSkillInfo* SkillInfo = GetSkillInfo();

	if ( SkillInfo == nullptr )
	{
		return NAME_None;
	}

	return SkillInfo->CooldownGroup;
}

bool UYSGameplayAbility::HasCommitOnEnterNode()
{
	for ( const TObjectPtr<UYSAbilityPlaybackBase>& Playback : GetPlaybackArray() )
	{
		if ( IsValid(Playback) && Playback->bCommitOnEnter )
		{
			return true;
		}
	}

	return false;
}
