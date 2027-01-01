// Fill out your copyright notice in the Description page of Project Settings.


#include "Input/StateMachine/YSInputStates.h"

#include "AbilitySystemInterface.h"
#include "YSAbilitySystemComponent.h"
#include "YSDeveloperSettings.h"
#include "Ability/YSActionJudge.h"
#include "GameplayEffect.h"
#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"
#include "General/YSGeneratedGameplayTags.h"
#include "General/YSInputGameplayTags.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"

bool UYSInputStates::ProcessInput(const FGameplayTag& InputGameplayTag, EYSInputPhase InputPhase, bool bBuffered)
{
	UYSAbilitySystemComponent* ASC = OwnerASC.Get();
	UYSInputStateMachineComponent* InputStateMachineComponent = OwnerStateMachineManager.Get();
	if ( IsValid(ASC) == false || IsValid(InputStateMachineComponent) == false )
	{
		return false;
	}

	const FYSInputWindowRule* WindowRule = GetWindowRule();

	// 받는 입력을 정한 창은 나머지를 버린다 (스위치 공격 끊기 창은 회피 · 공격만).
	if ( WindowRule != nullptr && WindowRule->AcceptInputs.Num() > 0 && WindowRule->AcceptInputs.Contains(InputGameplayTag) == false )
	{
		return false;
	}

	TArray<FGameplayTag> Candidates;
	ResolveStateTags(InputGameplayTag, Candidates);

	if ( Candidates.Num() == 0 )
	{
		return false;
	}

	// 히스토리는 세부 태그로만 남긴다. FYSPlaybackCondition_Input 이 정확 비교라 후보를 다 넣으면 어느 것을 조건에 써야 할지 모호하다.
	InputStateMachineComponent->RecordInputHistory(Candidates[0], InputPhase);

	bool bHandled = ASC->GetActionJudge()->Judge(Candidates, InputPhase, bBuffered);

	// 창이 못 받은 입력은 창 아래 상태가 평소대로 해석한다 (스위치 창 안 공격은 늘 무언가 나간다).
	if ( bHandled == false && WindowRule != nullptr && WindowRule->UnhandledFallThroughInputs.Contains(InputGameplayTag) )
	{
		if ( UYSInputStates* Below = FindStateBelow(InputStateMachineComponent) )
		{
			bHandled = Below->ProcessInput(InputGameplayTag, InputPhase, bBuffered);
		}
	}

	// 라우팅이 끝난 뒤 닫는다. 먼저 닫으면 상태가 바뀌어 다음 입력부터가 아니라 이 입력까지 영향을 받는다.
	if ( WindowRule != nullptr && InputPhase == EYSInputPhase::Pressed && WindowRule->CloseInputs.Contains(InputGameplayTag) )
	{
		CloseWindow();
	}

	return bHandled;
}

bool UYSInputStates::CanBuffer(const FGameplayTag& InputGameplayTag, bool bBlocked)
{
	if ( bBlocked )
	{
		return Definition.DropWhileBlockedInputs.Contains(InputGameplayTag) == false;
	}

	const FYSInputWindowRule* WindowRule = GetWindowRule();

	// 창이 버린 입력이 다음 창에서 되살아나지 않게 한다 (전환 공격 중 연타한 공격이 후딜에서 평타로 새는 것).
	if ( WindowRule != nullptr && WindowRule->AcceptInputs.Num() > 0 && WindowRule->AcceptInputs.Contains(InputGameplayTag) == false )
	{
		return false;
	}

	TArray<FGameplayTag> Intents;
	ResolveStateTags(InputGameplayTag, Intents);
	return Intents.Num() > 0;
}

float UYSInputStates::GetBufferTime() const
{
	return Definition.BufferTime > 0.f ? Definition.BufferTime : GetDefault<UYSDeveloperSettings>()->InputBufferTime;
}

UYSInputStates* UYSInputStates::FindStateBelow(const UYSInputStateMachineComponent* InputStateMachineComponent) const
{
	const TArray<FName>& Requests = InputStateMachineComponent->InputStateRequests;
	const int32 Index = Requests.Find(StateName);

	if ( Index == INDEX_NONE || Index == 0 )
	{
		return nullptr;
	}

	UYSInputStates* Below = InputStateMachineComponent->FindState(Requests[Index - 1]);
	return ( IsValid(Below) && Below != this ) ? Below : nullptr;
}

void UYSInputStates::CloseWindow() const
{
	UYSAbilitySystemComponent* ASC = OwnerASC.Get();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	const FName WindowState = StateName;

	FGameplayEffectQuery Query;
	Query.CustomMatchDelegate.BindLambda([WindowState](const FActiveGameplayEffect& ActiveEffect)
	{
		const UGameplayEffect* Definition = ActiveEffect.Spec.Def;

		if ( IsValid(Definition) == false )
		{
			return false;
		}

		const UYSInputStateGEComponent* StateComponent = Definition->FindComponent<UYSInputStateGEComponent>();
		return StateComponent != nullptr && StateComponent->TargetToChange == WindowState;
	});

	ASC->RemoveActiveEffects(Query);
}

void UYSInputStates::ResolveStateTags(const FGameplayTag& InputGameplayTag, TArray<FGameplayTag>& OutTags)
{
	if ( const TArray<FGameplayTag>* Cached = ResolvedTagCache.Find(InputGameplayTag) )
	{
		OutTags = *Cached;
		return;
	}

	TArray<FString> Scopes;
	if ( Definition.bHasStateInputTags )
	{
		Scopes.Add(StateName.ToString());
	}

	Scopes.Append(Definition.CategoryNames);

	TArray<FGameplayTag> Resolved;

	for ( const FString& Scope : Scopes )
	{
		const FString TagStr = FString::Printf(TEXT("%s.%s"), *Scope, *InputGameplayTag.ToString());
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), /*ErrorIfNotFound=*/false);

		if ( Tag.IsValid() )
		{
			Resolved.Add(Tag);
		}
	}

	ResolvedTagCache.Emplace(InputGameplayTag, Resolved);
	OutTags = Resolved;
}

void UYSInputStates::InitState(AActor* Owner, FName InStateName, const FYSInputStateDefinition& InDefinition)
{
	StateName = InStateName;
	Definition = InDefinition;
	OwnerActor = Owner;
	if ( IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner) )
	{
		OwnerASC = Cast<UYSAbilitySystemComponent>(ASI->GetAbilitySystemComponent());
	}
	
	if (UYSInputStateMachineComponent* InputStateMachineComponent = UYSInputStateMachineComponent::Get(Owner))
	{
		OwnerStateMachineManager = InputStateMachineComponent;
	}
}
