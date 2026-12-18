// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSSkillSlotGroupWidget.h"

#include "Blueprint/WidgetTree.h"
#include "UI/YSSkillSlotWidget.h"

void UYSSkillSlotGroupWidget::CollectSkillSlots(const UWidgetTree* Tree, TArray<UYSSkillSlotWidget*>& OutSlots)
{
	if ( IsValid(Tree) == false )
	{
		return;
	}

	Tree->ForEachWidget([&OutSlots](UWidget* Widget)
	{
		if ( UYSSkillSlotWidget* SkillSlot = Cast<UYSSkillSlotWidget>(Widget) )
		{
			OutSlots.Add(SkillSlot);
		}

		if ( const UYSSkillSlotGroupWidget* Group = Cast<UYSSkillSlotGroupWidget>(Widget) )
		{
			OutSlots.Append(Group->GetSkillSlots());
		}
	});
}

TArray<UYSSkillSlotWidget*> UYSSkillSlotGroupWidget::GetSkillSlots() const
{
	TArray<UYSSkillSlotWidget*> Slots;
	CollectSkillSlots(WidgetTree, Slots);

	return Slots;
}

void UYSSkillSlotGroupWidget::ApplyInputState(FName InputState, float EndTime, float Duration)
{
	const bool bShown = InputStates.Contains(InputState) != bHideInStates;
	SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
