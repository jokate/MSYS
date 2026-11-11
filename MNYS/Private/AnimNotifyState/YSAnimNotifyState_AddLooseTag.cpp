// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState/YSAnimNotifyState_AddLooseTag.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "YSAbilitySystemComponent.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "General/YSGameplayTag.h"

namespace
{
	// 같은 몽타주가 겹쳐 돌 때 끊긴 쪽의 늦은 끝이 새 쪽 몫을 빼지 않게 인스턴스로 가른다.
	int32 GetMontageInstanceID(const FAnimNotifyEventReference& EventReference)
	{
		const UE::Anim::FAnimNotifyMontageInstanceContext* Context = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
		return Context != nullptr ? Context->MontageInstanceID : INDEX_NONE;
	}
}

void UYSAnimNotifyState_AddLooseTag::PostLoad()
{
	Super::PostLoad();

	if ( bBlockInput )
	{
		CustomTags.AddTag(YSTags::BlockInput);
		bBlockInput = false;
	}

	if ( bAcceptAbilityInput )
	{
		CustomTags.AddTag(YSTags::AcceptAbilityInput);
		bAcceptAbilityInput = false;
	}
}

void UYSAnimNotifyState_AddLooseTag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                 float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if ( UYSAbilitySystemComponent* YSASC = UYSAbilitySystemComponent::Get(MeshComp->GetOwner()) )
	{
		YSASC->AddNotifyTags(this, GetMontageInstanceID(EventReference), CustomTags);
	}
	else if ( UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(MeshComp->GetOwner()) )
	{
		ASC->AddLooseGameplayTags(CustomTags);
	}
}

void UYSAnimNotifyState_AddLooseTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if ( UYSAbilitySystemComponent* YSASC = UYSAbilitySystemComponent::Get(MeshComp->GetOwner()) )
	{
		YSASC->RemoveNotifyTags(this, GetMontageInstanceID(EventReference));
	}
	else if ( UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(MeshComp->GetOwner()) )
	{
		ASC->RemoveLooseGameplayTags(CustomTags);
	}
}
