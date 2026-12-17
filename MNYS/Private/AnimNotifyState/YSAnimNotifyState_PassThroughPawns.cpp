// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState/YSAnimNotifyState_PassThroughPawns.h"

#include "Character/Components/YSCharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UYSAnimNotifyState_PassThroughPawns::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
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

	MovementComponent->BeginPawnPassThrough(this);
}

void UYSAnimNotifyState_PassThroughPawns::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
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

	MovementComponent->EndPawnPassThrough(this);
}
