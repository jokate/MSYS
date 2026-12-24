// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState/YSAnimNotifyState_FaceCombatTarget.h"

#include "Character/Components/YSCharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UYSAnimNotifyState_FaceCombatTarget::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                      float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if ( IsValid(MeshComp) == false )
	{
		return;
	}

	UYSCharacterMovementComponent* MovementComponent = UYSCharacterMovementComponent::Get(MeshComp->GetOwner());

	if ( IsValid(MovementComponent) == false )
	{
		return;
	}

	MovementComponent->BeginFaceCombatTarget(this);
}

void UYSAnimNotifyState_FaceCombatTarget::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if ( IsValid(MeshComp) == false )
	{
		return;
	}

	UYSCharacterMovementComponent* MovementComponent = UYSCharacterMovementComponent::Get(MeshComp->GetOwner());

	if ( IsValid(MovementComponent) == false )
	{
		return;
	}

	MovementComponent->EndFaceCombatTarget(this);
}
