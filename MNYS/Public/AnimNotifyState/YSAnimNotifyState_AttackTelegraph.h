// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "YSAnimNotifyState_AttackTelegraph.generated.h"

class UMaterialInterface;

/** 구간 동안 무기 메시를 빛낸다. 판정 구간은 이 구간이 끝난 자리부터 둔다. 노드의 판정 속성이 저스트 불가면 적색 머티리얼 · 사운드를 쓴다. 최소 길이와 머티리얼 · 사운드는 YS Developer Settings. 시작 · 끝은 전투 알림 허브로 알린다. */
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
