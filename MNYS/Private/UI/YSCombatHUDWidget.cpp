// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSCombatHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "UI/YSSkillSlotWidget.h"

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

void UYSCombatHUDWidget::SetSpecialSkill(const FText& Key, const FText& SkillName, bool bAvailable)
{
	if ( IsValid(SpecialSkillKeyText) )
	{
		SpecialSkillKeyText->SetText(Key);
	}

	if ( IsValid(SpecialSkillNameText) )
	{
		SpecialSkillNameText->SetText(SkillName);
	}

	if ( IsValid(SpecialSkill) )
	{
		SpecialSkill->SetRenderOpacity(bAvailable ? 1.f : SpecialSkillDimOpacity);
	}
}

TArray<UYSSkillSlotWidget*> UYSCombatHUDWidget::GetSkillSlots() const
{
	TArray<UYSSkillSlotWidget*> Slots;

	if ( IsValid(WidgetTree) == false )
	{
		return Slots;
	}

	WidgetTree->ForEachWidget([&Slots](UWidget* Widget)
	{
		if ( UYSSkillSlotWidget* SkillSlot = Cast<UYSSkillSlotWidget>(Widget) )
		{
			Slots.Add(SkillSlot);
		}
	});

	return Slots;
}
