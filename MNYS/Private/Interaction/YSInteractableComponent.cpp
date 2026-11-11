// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractableComponent.h"

#include "Character/YSPlayerController.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/YSInteractionAction.h"

UYSInteractableComponent::UYSInteractableComponent()
{
	SphereRadius = 200.f;
	SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SetGenerateOverlapEvents(true);
}

void UYSInteractableComponent::Interact(AYSPlayerController& Controller) const
{
	const FYSInteractionAction* ActionPtr = Action.GetPtr<FYSInteractionAction>();

	if ( ActionPtr == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Interaction] %s 의 행동 칸이 비어 있다."), *GetNameSafe(GetOwner()));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Interaction] %s : %s"), *GetNameSafe(GetOwner()), *Action.GetScriptStruct()->GetName());
	ActionPtr->Execute(Controller, GetOwner());
}

FText UYSInteractableComponent::GetPrompt(const AYSPlayerController& Controller) const
{
	const FYSInteractionAction* ActionPtr = Action.GetPtr<FYSInteractionAction>();

	return ActionPtr ? ActionPtr->GetPrompt(Controller, Prompt) : Prompt;
}
