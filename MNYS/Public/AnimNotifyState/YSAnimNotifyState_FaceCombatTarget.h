// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "YSAnimNotifyState_FaceCombatTarget.generated.h"

/** 구간 동안 걸으면서도 전투 타겟을 본다. 루트 모션이 있는 몽타주에서는 돌지 않는다. */
UCLASS(meta = (DisplayName = "YS 걸으며 타겟 보기"))
class MNYS_API UYSAnimNotifyState_FaceCombatTarget : public UAnimNotifyState
{
	GENERATED_BODY()

public :
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
