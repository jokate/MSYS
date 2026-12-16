// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "General/YSEnum.h"
#include "General/YSStruct.h"
#include "Ability/AbilityComponent/YSPlaybackCondition.h"
#include "Ability/AbilityComponent/YSPlaybackTask.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Object.h"
#include "YSAbilityPlayback.generated.h"

class UYSPlaybackAction;
class UYSPlaybackTask;
class ULevelSequencePlayer;
class UAbilityTask_PlayMontageAndWait;
class ALevelSequenceActor;

// 주의: 어빌리티의 플레이백을 뜻하므로 다른 어빌리티에서 동작하면 Race Condition 이 생길 수 있다.

UCLASS(EditInlineNew, DefaultToInstanced, CollapseCategories)
class MNYS_API UYSAbilityPlaybackBase : public UObject
{
	GENERATED_BODY()

public :
	void Play(const TSharedPtr<FYSPlaybackContext>& Context);

	virtual void EndPlay();
	void ReleaseMotionWarp();

	bool HandleInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase);

	/** 이 노드의 태스크가 창 닫힘을 받았는가. 못 받았을 때 체인을 끝낼지는 상태 기계가 잎의 설정으로 정한다. */
	bool HandleInputWindowClosed();
	bool IsInLateInput() const;
	void OnHit(const TArray<FHitResult>& HitResults);
	void HandleContextTagChanged();

	/** Task 가 전환을 확정했을 때 부른다. -1 이면 체인 종료. */
	bool RequestTransition(int32 NextNodeIndex);

	/** 조건을 통과하고 목적지로 들어갈 수 있는 첫 경로로 전환한다. 그런 경로가 없으면 아무것도 안 하고 false. */
	bool TryResolveRoutes(const TArray<FYSPlaybackRoute>& Routes);

	/** 묶음이면 참. 묶음은 자식이 켜져 있는 동안 함께 켜져 있고, 태스크가 없어도 체인을 끝내지 않는다. */
	virtual bool IsGroup() const { return false; }

	static bool AreConditionsSatisfied(const TArray<FInstancedStruct>& Conditions, const TSharedPtr<FYSPlaybackContext>& Context);
	static bool AreActionsReady(const TArray<TObjectPtr<UYSPlaybackAction>>& Actions, const TSharedPtr<FYSPlaybackContext>& Context);
	static void ConsumeConditions(const TArray<FInstancedStruct>& Conditions, const TSharedPtr<FYSPlaybackContext>& Context);
	static void ExecuteActions(const TArray<TObjectPtr<UYSPlaybackAction>>& Actions, const TSharedPtr<FYSPlaybackContext>& Context);

	const TSharedPtr<FYSPlaybackContext>& GetContext() const { return CapturedContext; }

	AActor* GetCurrentPlaybackTarget() const
	{
		if ( CapturedContext.IsValid() == false )
		{
			return nullptr;
		}
		return CapturedContext->Target;
	}

	UYSGameplayAbility* GetCurrentPlaybackOwningAbility() const
	{
		if ( CapturedContext.IsValid() == false )
		{
			return nullptr;
		}
		return CapturedContext->OwnerAbility;
	}

	AActor* GetCurrentPlaybackInstigator() const
	{
		if ( CapturedContext.IsValid() == false )
		{
			return nullptr;
		}
		return CapturedContext->Instigator;
	}

public :
	UPROPERTY(EditDefaultsOnly, Instanced, Category = "YS | Playback", meta = (DisplayName = "진입 시 행동"))
	TArray<TObjectPtr<UYSPlaybackAction>> EnterActions;

	UPROPERTY(EditDefaultsOnly, Instanced, Category = "YS | Playback", meta = (DisplayName = "태스크 (배열 순서가 우선순위)"))
	TArray<TObjectPtr<UYSPlaybackTask>> Tasks;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "입력 불일치 시 체인 종료"))
	bool bEndChainOnUnmatchedInput = true;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "진입 시 커밋 (쿨다운 소모)"))
	bool bCommitOnEnter = false;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "표시 이름", ToolTip = "HUD 기술 칸에 보이는 이름. 비면 경로 이름의 잎을 보인다."))
	FText DisplayName;

	// 태그 게이지가 이 노드의 적중을 콤보 최종타 양으로 센다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "콤보 막타"))
	bool bComboFinisher = false;

	// 강공격: 정예(경직 등급 1)는 이 판정에만 경직한다. 저스트 불가: 회피 창이 피해만 막고 저스트 보상은 주지 않으며, 예고가 적색으로 빛난다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "판정 속성", Bitmask, BitmaskEnum = "/Script/MNYS.EYSHitTrait"))
	int32 HitTraits = 0;

	EYSHitTrait GetHitTraits() const { return static_cast<EYSHitTrait>(HitTraits); }

	// 노드에 들어갈 때 주인에게 붙이고 나올 때 뗀다. 어빌리티가 끝나거나 취소돼도 뗀다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "노드 동안 붙는 태그"))
	FGameplayTagContainer OwnedTags;

	/** 이 노드를 담은 묶음의 번호. 맨 바깥이면 -1. 컴파일러가 채운다. */
	UPROPERTY(VisibleAnywhere, Category = "YS | Playback", meta = (DisplayName = "부모 번호"))
	int32 ParentIndex = INDEX_NONE;

	/** 바깥 묶음부터의 경로 이름(예: 콤보/1타). 로그 · 에디터용. 컴파일러가 채운다. */
	UPROPERTY(VisibleAnywhere, Category = "YS | Playback", meta = (DisplayName = "경로 이름"))
	FName StateName;

	/** 마지막 Play 에서 일이 실제로 시작됐는가. 진입 행동이 있거나 일이 시작된 태스크가 하나라도 있으면 참. 몽타주 재생이 실패한 노드는 거짓. */
	bool DidWork() const { return bDidWork; }

protected :
	TSharedPtr<FYSPlaybackContext> CapturedContext;

private :
	// Play/EndPlay 마다 올린다. Task 가 동기로 전환을 확정하면 값이 바뀌어 순회를 멈춘다.
	int32 PlaySerial = 0;

	bool bDidWork = false;
};

/**
 * 묶음. 자식 노드를 담는 상태다. 들어오면 진입 경로로 자식 하나를 고른다.
 * 묶음의 태스크는 자식이 바뀌어도 계속 돈다. 입력 경로는 자식의 경로보다 먼저 본다.
 */
UCLASS(DisplayName = "묶음", HideDropdown)
class MNYS_API UYSPlaybackGroup : public UYSAbilityPlaybackBase
{
	GENERATED_BODY()

public :
	virtual bool IsGroup() const override { return true; }

	// 배열 순서가 우선순위. 조건을 통과한 첫 경로의 자식으로 들어간다. 바로 아래 자식만 고를 수 있다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Playback", meta = (DisplayName = "진입 경로"))
	TArray<FYSPlaybackRoute> EntryRoutes;
};
