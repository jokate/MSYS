// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/Ability/YSGameplayAbility_Hit.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "YSBattleActor.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"

void UYSGameplayAbility_Hit::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                             const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                             const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if ( IsActive() == false )
	{
		return;
	}

	// 착지 대기 · 다운 유지 노드는 몽타주가 없어 사망 · 부활 몽타주에 끊기지 않는다.
	for ( const FGameplayTag& EndEvent : { YSTags::Event_OnDead.GetTag(), YSTags::Event_OnFatal.GetTag() } )
	{
		UAbilityTask_WaitGameplayEvent* WaitEnd = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, EndEvent, nullptr, true);

		if ( IsValid(WaitEnd) )
		{
			WaitEnd->EventReceived.AddDynamic(this, &ThisClass::OnOwnerDead);
			WaitEnd->ReadyForActivation();
		}
	}
	
	//_ProcessDamage(TriggerEventData);
}

void UYSGameplayAbility_Hit::SetupPlayBack(const FGameplayEventData* TriggerEventData)
{
	const TSharedPtr<FYSPlaybackContext>& Context = GetAbilityPlaybackContext();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();

	if ( Context.IsValid() == false || IsValid(ASC) == false || Spec == nullptr )
	{
		Super::SetupPlayBack(TriggerEventData);
		return;
	}

	Context->ContextTags.Reset();

	if ( TriggerEventData != nullptr )
	{
		Context->ContextTags.AddTag(TriggerEventData->EventTag);
		Context->ContextTags.AppendTags(TriggerEventData->TargetTags);
	}

	// 앞 리액션의 노드 태그는 그 리액션을 끝내면 사라진다. 끝내기 전에 읽어 둔다.
	if ( ASC->HasMatchingGameplayTag(YSTags::State_Airborne) )
	{
		Context->ContextTags.AddTag(YSTags::State_Airborne);
	}

	if ( ASC->HasMatchingGameplayTag(YSTags::State_Down) )
	{
		Context->ContextTags.AddTag(YSTags::State_Down);
	}

	// 몽타주가 없는 노드(착지 대기 · 다운 유지)는 새 몽타주에 끊기지 않으니 직접 끝낸다.
	for ( UGameplayAbility* Instance : Spec->GetAbilityInstances() )
	{
		if ( Instance == this || IsValid(Instance) == false || Instance->IsActive() == false )
		{
			continue;
		}

		Instance->CancelAbility(Instance->GetCurrentAbilitySpecHandle(), Instance->GetCurrentActorInfo(), Instance->GetCurrentActivationInfo(), true);
	}

	Super::SetupPlayBack(TriggerEventData);
}

void UYSGameplayAbility_Hit::OnOwnerDead(FGameplayEventData Payload)
{
	CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}

bool UYSGameplayAbility_Hit::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if ( IYSBattleActor* BattleActor = Cast<IYSBattleActor>(ActorInfo->OwnerActor) )
	{
		if ( BattleActor->IsDead() )
			return false;
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}
