// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/GameplayEffectComponents/YSCancelAbilitiesGEComponent.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Abilities/GameplayAbility.h"

void UYSCancelAbilitiesGEComponent::OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer,
	FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
	Super::OnGameplayEffectApplied(ActiveGEContainer, GESpec, PredictionKey);

	UAbilitySystemComponent* ASC = ActiveGEContainer.Owner;

	if ( IsValid(ASC) == false )
	{
		return;
	}

	// 취소하는 동안 스펙 목록이 바뀔 수 있다. 먼저 모아 두고 끊는다.
	TArray<FGameplayAbilitySpecHandle> Handles;

	for ( const FGameplayAbilitySpec& AbilitySpec : ASC->GetActivatableAbilities() )
	{
		const UClass* AbilityClass = AbilitySpec.IsActive() && IsValid(AbilitySpec.Ability) ? AbilitySpec.Ability->GetClass() : nullptr;

		const bool bCancel = AbilityClass != nullptr && AbilityClasses.ContainsByPredicate([AbilityClass](const TSubclassOf<UGameplayAbility>& Class)
		{
			return Class != nullptr && AbilityClass->IsChildOf(Class);
		});

		if ( bCancel )
		{
			Handles.Add(AbilitySpec.Handle);
		}
	}

	for ( const FGameplayAbilitySpecHandle& Handle : Handles )
	{
		ASC->CancelAbilityHandle(Handle);
	}
}
