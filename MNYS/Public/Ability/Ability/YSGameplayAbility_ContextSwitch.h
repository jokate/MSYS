// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Ability/YSGameplayAbility.h"
#include "YSGameplayAbility_ContextSwitch.generated.h"

/**
 * 타겟 선택(E)이 연 스위치 창 안 입력(Switch.Input.*)에 부여한다. 모션은 그래프 첫 노드의 분기가 새 타겟 상황으로 고르고,
 * 맞는 경로가 없으면 발동하지 않아 창 아래 상태가 평소 공격을 낸다. 이동 · 판정은 몽타주 노티파이 → 이벤트 액션이 맡는다.
 */
UCLASS()
class MNYS_API UYSGameplayAbility_ContextSwitch : public UYSGameplayAbility
{
	GENERATED_BODY()

public :
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/** 같은 적에게 되풀이한 공격은 피해만 주고 끊지 못한다. */
	virtual EYSHitTrait GetAddedHitTraits() const override { return bRepeatTarget ? EYSHitTrait::NoStagger : EYSHitTrait::None; }

protected :
	virtual void SetupPlayBack(const FGameplayEventData* TriggerEventData) override;
	virtual void OnPlaybackEntering(UYSAbilityPlaybackBase& Node) override;
	virtual void OnPlaybackEntered(UYSAbilityPlaybackBase& Node) override;

private :
	/** 지금 수동 전환 창 안이면 그 전환의 타겟. 아니면 nullptr. */
	AActor* FindSwitchTarget(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** 첫 노드에 들어갈 때마다 부른다. 처음 발동과 그래프 안에서 이어진 전환이 같은 길을 탄다. */
	void RefreshSwitchTarget();
	void ReportAttack() const;

protected :
	// 공격이 실제로 나간 순간 자신에게 건다. 확정 연출은 이 이펙트의 큐가 맡는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Ability", meta = (DisplayName = "공격이 나갈 때 걸 이펙트"))
	TSubclassOf<UGameplayEffect> ConfirmEffect;

private :
	TWeakObjectPtr<AActor> SwitchTarget;
	bool bRepeatTarget = false;
};
