// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/Component/YSAIAbilitySystemComponent.h"

const FYSAIAbilitySelection& UYSAIAbilitySystemComponent::GetAbilitySelection()
{
	if ( SelectionFrame != GFrameCounter )
	{
		SelectionFrame = GFrameCounter;
		AbilitySelection = UYSGameplayAbility_AIBase::SelectAbility(this);
	}

	return AbilitySelection;
}
