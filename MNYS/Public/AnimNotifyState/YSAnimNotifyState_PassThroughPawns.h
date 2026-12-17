// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "YSAnimNotifyState_PassThroughPawns.generated.h"

/** 구간 동안 다른 캐릭터를 통과한다. 겹친 채 끝나면 겹침이 풀릴 때까지 통과가 이어진다. 첫 프레임 이동부터 통과하려면 몽타주 틱 타입을 Branching Point 로 둔다. */
UCLASS(meta = (DisplayName = "YS 캐릭터 통과"))
class MNYS_API UYSAnimNotifyState_PassThroughPawns : public UAnimNotifyState
{
	GENERATED_BODY()

public :
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
