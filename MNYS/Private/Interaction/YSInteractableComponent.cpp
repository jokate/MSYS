// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractableComponent.h"

#include "Character/YSPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/YSInteractionAction.h"
#include "Interaction/YSInteractionCondition.h"
#include "NiagaraFunctionLibrary.h"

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

bool UYSInteractableComponent::Interact(AYSPlayerController& Controller)
{
	// 행동이 제 상태를 고칠 수 있게 고칠 수 있는 포인터를 넘긴다. 행동 칸은 이 대상만의 값이다.
	FYSInteractionAction* ActionPtr = Action.GetMutablePtr<FYSInteractionAction>();

	if ( ActionPtr == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Interaction] %s 의 행동 칸이 비어 있다."), *GetNameSafe(GetOwner()));
		return false;
	}

	if ( const FYSInteractionCondition* Unmet = FindUnmetCondition(Controller) )
	{
		UE_LOG(LogTemp, Log, TEXT("[Interaction] %s : 조건 %s 이 거짓이라 누르지 않았다."), *GetNameSafe(GetOwner()), *Unmet->BlockedPrompt.ToString());
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("[Interaction] %s : %s"), *GetNameSafe(GetOwner()), *Action.GetScriptStruct()->GetName());

	if ( ActionPtr->Execute(Controller, GetOwner()) == false )
	{
		return false;
	}

	PlayExecutedFeedback();
	return true;
}

bool UYSInteractableComponent::CanInteract(const AYSPlayerController& Controller) const
{
	return Action.GetPtr<FYSInteractionAction>() != nullptr && FindUnmetCondition(Controller) == nullptr;
}

const UScriptStruct* UYSInteractableComponent::GetBatchKey() const
{
	const FYSInteractionAction* ActionPtr = Action.GetPtr<FYSInteractionAction>();
	return ActionPtr && ActionPtr->IsBatched() ? Action.GetScriptStruct() : nullptr;
}

FText UYSInteractableComponent::GetPrompt(const AYSPlayerController& Controller) const
{
	if ( const FYSInteractionCondition* Unmet = FindUnmetCondition(Controller) )
	{
		return Unmet->BlockedPrompt;
	}

	const FYSInteractionAction* ActionPtr = Action.GetPtr<FYSInteractionAction>();

	return ActionPtr ? ActionPtr->GetPrompt(Controller, Prompt) : Prompt;
}

const FYSInteractionCondition* UYSInteractableComponent::FindUnmetCondition(const AYSPlayerController& Controller) const
{
	return FindUnmetInteractionCondition(Conditions, Controller, GetOwner());
}

void UYSInteractableComponent::PlayExecutedFeedback() const
{
	AActor* Owner = GetOwner();

	if ( IsValid(Owner) == false )
	{
		return;
	}

	UStaticMeshComponent* Mesh = ExecutedMeshTag.IsNone() ? nullptr : Owner->FindComponentByTag<UStaticMeshComponent>(ExecutedMeshTag);

	if ( IsValid(ExecutedMesh) && IsValid(Mesh) )
	{
		Mesh->SetStaticMesh(ExecutedMesh);
	}

	if ( IsValid(ExecutedEffect) )
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(ExecutedEffect, Owner->GetRootComponent(), NAME_None, ExecutedEffectOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
}
