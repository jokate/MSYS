// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/GameplayEffectComponents/YSLockOnGEComponent.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"

void UYSLockOnGEComponent::OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer,
	FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
	Super::OnGameplayEffectApplied(ActiveGEContainer, GESpec, PredictionKey);
	
	UAbilitySystemComponent* ASC = ActiveGEContainer.Owner;
	
	if ( IsValid(ASC) == false )
		return;
	
	UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(ASC->GetOwner());

	if ( IsValid(CombatTarget) == false )
	{
		return;
	}

	const FGameplayEffectContextHandle& Context = GESpec.GetEffectContext();
	AActor* Attacker = Context.GetInstigator();

	// 공격자로 바꿀 수 없으면 지금 타겟을 강제로 굳히지 않는다.
	if ( CombatTarget->ResolveCounterTarget(Attacker, UYSBlueprintFunctionLibrary::IsRangedHit(Context)) != Attacker )
	{
		return;
	}

	CombatTarget->ForceLockOn(Attacker);
}
