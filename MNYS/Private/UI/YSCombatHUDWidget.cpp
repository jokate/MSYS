// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSCombatHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/Components/YSAmmoQueueComponent.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "UI/YSAmmoSlotWidget.h"
#include "UI/YSHpGaugeWidget.h"
#include "UI/YSSkillSlotGroupWidget.h"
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

void UYSCombatHUDWidget::SetSpecialSkill(const FText& SkillName, bool bAvailable)
{
	if ( IsValid(SpecialSkillNameText) )
	{
		SpecialSkillNameText->SetText(SkillName);
	}

	if ( IsValid(SpecialSkill) )
	{
		SpecialSkill->SetRenderOpacity(bAvailable ? 1.f : SpecialSkillDimOpacity);
	}
}

void UYSCombatHUDWidget::SetAmmoQueue(const UYSAmmoQueueComponent* AmmoQueue)
{
	if ( IsValid(AmmoList) == false )
	{
		return;
	}

	AmmoList->SetVisibility(IsValid(AmmoQueue) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if ( IsValid(AmmoQueue) == false )
	{
		return;
	}

	const TArray<FYSAmmoItem>& Queue = AmmoQueue->GetQueue();
	int32 Index = 0;

	for ( UWidget* Child : AmmoList->GetAllChildren() )
	{
		if ( UYSAmmoSlotWidget* AmmoSlot = Cast<UYSAmmoSlotWidget>(Child) )
		{
			const bool bFilled = Queue.IsValidIndex(Index);
			AmmoSlot->SetAmmo(bFilled ? AmmoQueue->FindDefinition(Queue[Index].Row) : nullptr, bFilled ? Queue[Index].Level : 0);
			++Index;
		}
	}
}

void UYSCombatHUDWidget::ApplyInputState(FName InputState)
{
	if ( IsValid(FocusHiddenPanel) == false )
	{
		return;
	}

	// 접으면 안쪽 위젯의 틱이 멈춰, 다시 보일 때 꺾쇠가 옛 자리에 한 번 보인다.
	FocusHiddenPanel->SetRenderOpacity(FocusInputStates.Contains(InputState) ? 0.f : 1.f);
}

TArray<UYSSkillSlotWidget*> UYSCombatHUDWidget::GetSkillSlots() const
{
	TArray<UYSSkillSlotWidget*> Slots;
	UYSSkillSlotGroupWidget::CollectSkillSlots(WidgetTree, Slots);

	return Slots;
}

TArray<UYSSkillSlotGroupWidget*> UYSCombatHUDWidget::GetSkillSlotGroups() const
{
	TArray<UYSSkillSlotGroupWidget*> Groups;

	if ( IsValid(WidgetTree) == false )
	{
		return Groups;
	}

	WidgetTree->ForEachWidget([&Groups](UWidget* Widget)
	{
		if ( UYSSkillSlotGroupWidget* Group = Cast<UYSSkillSlotGroupWidget>(Widget) )
		{
			Groups.Add(Group);
		}
	});

	return Groups;
}

TArray<UYSHpGaugeWidget*> UYSCombatHUDWidget::GetSquadHpGauges() const
{
	TArray<UYSHpGaugeWidget*> Gauges;

	if ( IsValid(SquadHpList) == false )
	{
		return Gauges;
	}

	for ( UWidget* Child : SquadHpList->GetAllChildren() )
	{
		if ( UYSHpGaugeWidget* Gauge = Cast<UYSHpGaugeWidget>(Child) )
		{
			Gauges.Add(Gauge);
		}
	}

	return Gauges;
}
