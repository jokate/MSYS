// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSCombatHUDWidget.h"

#include "Components/TextBlock.h"

void UYSCombatHUDWidget::SetInteractPrompt(const FText& Key, const FText& Prompt)
{
	if ( IsValid(InteractKeyText) )
	{
		InteractKeyText->SetText(Key);
	}

	if ( IsValid(InteractPromptText) )
	{
		InteractPromptText->SetText(Prompt);
	}

	if ( IsValid(InteractPrompt) )
	{
		InteractPrompt->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}
