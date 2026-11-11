// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "YSAnimNotifyState_AttackTelegraph.generated.h"

class UMaterialInterface;

/** 구간 동안 무기 메시를 빛낸다. 판정 구간은 이 구간이 끝난 자리부터 둔다. 최소 길이와 발광 머티리얼은 YS Developer Settings. */
UCLASS(meta = (DisplayName = "공격 예고"))
class MNYS_API UYSAnimNotifyState_AttackTelegraph : public UAnimNotifyState
{
	GENERATED_BODY()

public :
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

private :
	struct FYSActiveTelegraph
	{
		// 끊긴 몽타주의 늦은 끝이 새 구간의 발광을 끄지 않게 겹친 수를 센다
		int32 Count = 0;
		float BeginTime = 0.f;
		bool bGlowing = false;
		TWeakObjectPtr<UMaterialInterface> SavedOverlay;
	};

	// 노티파이 객체는 이 몽타주를 쓰는 모든 캐릭터가 같이 써서, 되돌릴 값은 메시별로 둔다
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, FYSActiveTelegraph> ActiveTelegraphs;
};
