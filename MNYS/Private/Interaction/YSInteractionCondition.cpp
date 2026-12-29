// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractionCondition.h"

#include "AI/Component/YSAIPerceptionComponent.h"
#include "Character/YSPlayerController.h"
#include "Engine/GameInstance.h"
#include "Stage/YSOutpost.h"
#include "Subsystem/YSRunSubsystem.h"

bool FYSInteractionCondition_ZoneCleared::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	const AYSOutpost* Outpost = Cast<AYSOutpost>(Target);
	const UGameInstance* GameInstance = Controller.GetGameInstance();
	const UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const TArray<FYSOutpostPlacement>* Outposts = Run ? Run->GetOutposts(Controller.GetWorld()) : nullptr;

	if ( IsValid(Outpost) == false || Outposts == nullptr || Outposts->IsValidIndex(Outpost->GetOutpostIndex()) == false )
	{
		return false;
	}

	// 구역을 띄울 때 남은 적과 목표를 센다. 둘 다 없던 구역은 클리어 처리가 오지 않아 남은 수로 본다.
	const FYSZoneState* State = Run->FindZoneState((*Outposts)[Outpost->GetOutpostIndex()].SlotIndex);

	return State != nullptr && ( State->bCleared || State->RemainingGoals == 0 );
}

bool FYSInteractionCondition_OutpostNotCompleted::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	const AYSOutpost* Outpost = Cast<AYSOutpost>(Target);

	return IsValid(Outpost) && Outpost->IsCompleted() == false;
}

bool FYSInteractionCondition_OutOfCombat::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	return UYSAIPerceptionComponent::IsAnyoneEngagedWith(Controller.GetPawn()) == false;
}

bool FYSInteractionCondition_HasSortieRoster::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	return Controller.GetSortieRoster().IsEmpty() == false;
}

const FYSInteractionCondition* FindUnmetInteractionCondition(TConstArrayView<FInstancedStruct> Conditions, const AYSPlayerController& Controller, const AActor* Target)
{
	for ( const FInstancedStruct& Condition : Conditions )
	{
		const FYSInteractionCondition* ConditionPtr = Condition.GetPtr<FYSInteractionCondition>();

		if ( ConditionPtr != nullptr && ConditionPtr->IsMet(Controller, Target) == false )
		{
			return ConditionPtr;
		}
	}

	return nullptr;
}
