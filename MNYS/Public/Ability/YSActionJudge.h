// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Object.h"
#include "General/YSEnum.h"
#include "YSActionJudge.generated.h"

class UGameplayAbility;
class UYSAbilityPlaybackBase;
class UYSAbilitySystemComponent;
struct FGameplayAbilitySpec;
struct FGameplayAbilitySpecHandle;
class UYSGameplayAbility;

DECLARE_LOG_CATEGORY_EXTERN(LogYSJudge, Log, All);

/**
 * 행동 판정. 의도 하나를 ① 켜진 어빌리티의 다음 노드 ② 새 어빌리티 발동 ③ 무시 중 하나로 가른다. 어빌리티 시스템 컴포넌트가 하나 갖는다.
 * 어빌리티 사이의 연계는 판정이 아니라 각 어빌리티의 플레이백 그래프 안에서 정한다.
 */
UCLASS()
class MNYS_API UYSActionJudge : public UObject
{
	GENERATED_BODY()

public :
	/** @param Intents 세부 → 대분류 순 의도. @return ① 또는 ② 로 처리했으면 true */
	bool Judge(const TArray<FGameplayTag>& Intents, EYSInputPhase InputPhase, bool bBuffered = false);

	/** 입력 창 수가 0 이 된 순간. 켜진 어빌리티의 지금 노드에 알린다. */
	void HandleInputWindowClosed();

	/** 이 의도 중 하나라도 묶인 어빌리티가 있는가. 발동 가능 여부는 보지 않는다. */
	bool HasAbilityFor(const TArray<FGameplayTag>& Intents) const;

	/** 이 의도에 묶인 어빌리티. 발동 가능 여부는 보지 않는다. 앞쪽 의도가 먼저다. @param OutIntent 실제로 묶인 의도 */
	const UYSGameplayAbility* FindBoundAbility(const TArray<FGameplayTag>& Intents, FGameplayTag& OutIntent) const;

	/** 이 의도를 지금 누르면 들어갈 플레이백 노드. Judge 와 같은 ① → ② 순서로 보되 아무것도 켜거나 소비하지 않는다. 아무것도 안 나가면 null. */
	const UYSAbilityPlaybackBase* Preview(const TArray<FGameplayTag>& Intents) const;

private :
	UYSAbilitySystemComponent* GetOwnerASC() const;

	UYSGameplayAbility* JudgeActive(const FGameplayTag& Intent, EYSInputPhase InputPhase) const;
	UGameplayAbility* JudgeStart(const TArray<FGameplayTag>& Intents);

	/** ② 에서 이 스펙을 켤 수 있는가. 판정과 미리 보기가 같이 쓴다. 켤 수 있으면 시작 조건을 본 인스턴스. */
	const UGameplayAbility* FindStartable(const FGameplayAbilitySpecHandle& AbilitySpecHandle, const FGameplayTag& Intent, bool bAirborne) const;

	/** 켜져 있는 이 어빌리티를 지금 입력 상태에서 처음부터 다시 켜도 되는가. */
	bool CanRestart(const FGameplayAbilitySpec& AbilitySpec) const;

	/** 이 의도에 묶인 어빌리티가 쿨다운인가. 쿨다운이면 넓은 의도로 넘기지 않는다. */
	bool IsBoundOnCooldown(const FGameplayTag& Intent) const;

	void CutAnimatingAbility();
	void CutAbility(UGameplayAbility* Previous);

	void LogJudge(const FGameplayTag& Intent, EYSInputPhase InputPhase, const TCHAR* Step, const UGameplayAbility* Ability, bool bBuffered) const;
};
