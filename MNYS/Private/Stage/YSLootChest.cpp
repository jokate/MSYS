// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSLootChest.h"

#include "Engine/GameInstance.h"
#include "Interaction/YSInteractableComponent.h"
#include "Interaction/YSInteractionAction.h"
#include "Subsystem/YSRunSubsystem.h"

AYSLootChest::AYSLootChest()
{
	Interactable->SetAction(FInstancedStruct::Make<FYSInteractionAction_CollectZoneLoot>());
}

int32 AYSLootChest::Collect()
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr )
	{
		return 0;
	}

	const int32 Collected = Run->CollectZoneLoot(GetWorld(), SlotIndex);

	if ( Run->FindZoneLoot(GetWorld(), SlotIndex) == nullptr )
	{
		Destroy();
	}

	return Collected;
}
