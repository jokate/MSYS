// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"

bool UYSInputStateGEComponent::FindStateTime(const UAbilitySystemComponent* ASC, FName State, float& OutEndTime, float& OutDuration)
{
	OutEndTime = 0.f;
	OutDuration = 0.f;

	if ( IsValid(ASC) == false || State.IsNone() )
	{
		return false;
	}

	for ( auto It = ASC->GetActiveGameplayEffects().CreateConstIterator(); It; ++It )
	{
		const UYSInputStateGEComponent* Component = It->Spec.Def ? It->Spec.Def->FindComponent<UYSInputStateGEComponent>() : nullptr;

		if ( Component == nullptr || Component->TargetToChange != State )
		{
			continue;
		}

		if ( It->GetDuration() <= 0.f || It->GetEndTime() <= OutEndTime )
		{
			continue;
		}

		OutEndTime = It->GetEndTime();
		OutDuration = It->GetDuration();
	}

	return OutDuration > 0.f;
}

void UYSInputStateGEComponent::EndWindowsForIntent(UAbilitySystemComponent* ASC, const FGameplayTag& Intent)
{
	if ( IsValid(ASC) == false || Intent.IsValid() == false )
	{
		return;
	}

	// 의도 태그는 "<State>.Input.<키>" 꼴이다.
	const FString IntentName = Intent.ToString();
	TArray<FActiveGameplayEffectHandle> ToRemove;

	for ( auto It = ASC->GetActiveGameplayEffects().CreateConstIterator(); It; ++It )
	{
		const UYSInputStateGEComponent* Component = It->Spec.Def ? It->Spec.Def->FindComponent<UYSInputStateGEComponent>() : nullptr;

		if ( Component == nullptr || Component->bEndOnStateInputUsed == false )
		{
			continue;
		}

		if ( IntentName.StartsWith(Component->TargetToChange.ToString() + TEXT(".")) == false )
		{
			continue;
		}

		ToRemove.Add(It->Handle);
	}

	for ( const FActiveGameplayEffectHandle& Handle : ToRemove )
	{
		ASC->RemoveActiveGameplayEffect(Handle);
	}
}

void UYSInputStateGEComponent::OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer,
                                                       FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
	Super::OnGameplayEffectApplied(ActiveGEContainer, GESpec, PredictionKey);
	
	UAbilitySystemComponent* ASC = ActiveGEContainer.Owner;
	
	if ( IsValid(ASC) == false )
		return;
	
	UYSInputStateMachineComponent* InputStateComponent = UYSInputStateMachineComponent::Get(ASC->GetOwner());
	if ( IsValid(InputStateComponent))
	{
		InputStateComponent->AddStateStack(TargetToChange);
	}
}

void UYSInputStateGEComponent::OnActiveGameplayEffectRemoved(const FGameplayEffectRemovalInfo& GameplayEffectRemovalInfo, FActiveGameplayEffectsContainer* ActiveGEContainer ) const
{
	FScopedActiveGameplayEffectLock ActiveScopeLock(*ActiveGEContainer);

	const FActiveGameplayEffect* ActiveGE = GameplayEffectRemovalInfo.ActiveEffect;
	if (!ensure(ActiveGE))
	{
		return;
	}

	UAbilitySystemComponent* ASC = ActiveGEContainer->Owner;
	if (!ensure(IsValid(ASC)))
	{
		return;
	}

	// 같은 상태를 올린 GE 가 아직 살아 있으면 내리지 않는다 (상태 스택은 요청자를 세지 않음). 지금 빠지는 GE 는 제거 대기로 표시돼 순회에서 빠진다.
	for ( auto It = ActiveGEContainer->CreateConstIterator(); It; ++It )
	{
		const UYSInputStateGEComponent* Other = It->Spec.Def ? It->Spec.Def->FindComponent<UYSInputStateGEComponent>() : nullptr;

		if ( Other != nullptr && Other->TargetToChange == TargetToChange )
		{
			return;
		}
	}

	UYSInputStateMachineComponent* InputStateComponent = UYSInputStateMachineComponent::Get(ASC->GetOwner());
	if ( IsValid(InputStateComponent))
	{
		InputStateComponent->RemoveStateStack(TargetToChange);
	}
}
