// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractionCondition.h"

#include "Character/YSPlayerController.h"
#include "Engine/GameInstance.h"
#include "Framework/YSGameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Growth/YSGrowthSubsystem.h"
#include "Stage/YSOutpost.h"
#include "Stage/YSZoneSlot.h"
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

	// 구역을 띄울 때 남은 적을 센다. 적이 없던 구역은 정화 처리가 오지 않아 남은 수로 본다.
	const FYSZoneState* State = Run->FindZoneState((*Outposts)[Outpost->GetOutpostIndex()].SlotIndex);

	return State != nullptr && ( State->bCleared || State->RemainingEnemies == 0 );
}

bool FYSInteractionCondition_OutpostNotCompleted::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	const AYSOutpost* Outpost = Cast<AYSOutpost>(Target);

	return IsValid(Outpost) && Outpost->IsCompleted() == false;
}

bool FYSInteractionCondition_OutOfCombat::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	const APawn* Pawn = Controller.GetPawn();
	const UWorld* World = Controller.GetWorld();
	const AYSGameModeBase* GameMode = World ? World->GetAuthGameMode<AYSGameModeBase>() : nullptr;
	const AYSZoneSlot* ZoneSlot = ( GameMode != nullptr && IsValid(Pawn) ) ? GameMode->FindZoneSlotAt(Pawn->GetActorLocation()) : nullptr;

	if ( ZoneSlot == nullptr )
	{
		return true;
	}

	const UGameInstance* GameInstance = Controller.GetGameInstance();
	const UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const FYSZoneState* State = Run ? Run->FindZoneState(ZoneSlot->GetSlotIndex()) : nullptr;

	// 「구역 적 전멸」과 같은 판정이다. 상태가 없는 자리는 구역을 띄운 적이 없어 적도 없다.
	return State == nullptr || State->bCleared || State->RemainingEnemies == 0;
}

bool FYSInteractionCondition_GrowthPending::IsMet(const AYSPlayerController& Controller, const AActor* Target) const
{
	const UGameInstance* GameInstance = Controller.GetGameInstance();
	const UYSGrowthSubsystem* Growth = GameInstance ? GameInstance->GetSubsystem<UYSGrowthSubsystem>() : nullptr;

	return Growth != nullptr && Growth->FindPendingMember(0) != INDEX_NONE;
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
