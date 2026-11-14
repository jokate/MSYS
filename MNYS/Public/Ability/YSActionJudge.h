// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "UObject/Object.h"
#include "General/YSEnum.h"
#include "YSActionJudge.generated.h"

class AActor;
class UGameplayAbility;
class UYSAbilitySystemComponent;
class UYSGameplayAbility;

DECLARE_LOG_CATEGORY_EXTERN(LogYSJudge, Log, All);

/** 행동 판정. 의도 하나를 ① 켜진 어빌리티의 다음 노드 ② 새 어빌리티 발동 ③ 무시 중 하나로 가른다. 어빌리티 시스템 컴포넌트가 하나 갖는다. */
UCLASS()
class MNYS_API UYSActionJudge : public UObject
{
	GENERATED_BODY()

public :
	/** @param InputTag 의도로 풀기 전 입력. 이어 쓸 때 그 어빌리티의 입력 상태로 다시 푼다. @param Intents 세부 → 대분류 순 의도. @return ① 또는 ② 로 처리했으면 true */
	bool Judge(const FGameplayTag& InputTag, const TArray<FGameplayTag>& Intents, EYSInputPhase InputPhase, bool bBuffered = false);

	/** 입력 창 수가 0 이 된 순간. 켜진 어빌리티의 지금 노드에 알린다. */
	void HandleInputWindowClosed();

	/** 이 어빌리티가 튼 몽타주가 입력 창을 열었다. 이어하기 자리 후보로 지금 노드를 적는다. */
	void HandleInputWindowOpened(UGameplayAbility* Ability);

	void HandleAbilityActivated(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability);

	/** 이어하기 기록은 여기서만 생긴다. */
	void HandleAbilityEnded(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability, bool bWasCancelled);

	/** 어빌리티가 첫 노드를 켜기 전에 부른다. ② 가 이 발동에 이어하기 자리를 줬으면 그 자리에서 잇고 true. 쿨 중에 기록으로 켰는데 잇지 못하면 끝내고 true. */
	bool TryResume(UYSGameplayAbility* Ability);

	/** ② 가 이어하기 기록으로 켜는 발동인가. 이 발동은 쿨 검사를 건너뛴다. */
	bool IsResumeActivation(const FGameplayAbilitySpecHandle& Handle) const { return Handle.IsValid() && Handle == PendingResumeHandle && Resumes.Contains(Handle); }

	/** 기록으로 켜는 발동이고, 기록을 남긴 발동이 이미 커밋했는가. 이 발동은 커밋하지 않는다. */
	bool IsCommittedResume(const FGameplayAbilitySpecHandle& Handle) const { return IsResumeActivation(Handle) && Resumes[Handle].bCommitted; }

	void ClearResumes(const TCHAR* Reason);

	/** 이 의도 중 하나라도 묶인 어빌리티가 있는가. 발동 가능 여부는 보지 않는다. */
	bool HasAbilityFor(const TArray<FGameplayTag>& Intents) const;

	/** From 이 켜진 채로 To 의 시작 조건과 첫 노드 조건을 본다. 둘 다 통과해야 참. 아무것도 바꾸지 않는다. */
	bool CanHandOff(const UYSGameplayAbility* From, TSubclassOf<UYSGameplayAbility> To, AActor* Target) const;

	/** From 을 끊고 To 를 켠다. 켜진 어빌리티의 경로가 다른 어빌리티로 넘길 때 쓴다. */
	bool HandOff(UYSGameplayAbility* From, TSubclassOf<UYSGameplayAbility> To);

	/** ② 가 새 어빌리티를 켜려고 마지막으로 끊은 어빌리티. */
	UGameplayAbility* GetLastCutAbility() const { return LastCutAbility.Get(); }

private :
	// 쉬는 시계는 IdleTime 기록만 센다. CooldownEnd 기록은 쓸 때 쿨 표에서 끝났는지 읽는다.
	enum class EResumeExpiry : uint8
	{
		IdleTime,
		CooldownEnd,
	};

	struct FResumePoint
	{
		TWeakObjectPtr<UGameplayAbility> Ability;
		int32 NodeIndex = INDEX_NONE;
		EResumeExpiry Expiry = EResumeExpiry::IdleTime;
		float GraceTime = 0.f;
		FTimerHandle GraceTimer;
		const TCHAR* Cause = TEXT("");
		bool bCommitted = false;
	};

	UYSAbilitySystemComponent* GetOwnerASC() const;

	UYSGameplayAbility* JudgeActive(const FGameplayTag& Intent, EYSInputPhase InputPhase) const;
	UGameplayAbility* JudgeStart(const FGameplayTag& InputTag, const TArray<FGameplayTag>& Intents);

	void CutAnimatingAbility();
	void CutAbility(UGameplayAbility* Previous);
	void LeaveResume(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability, bool bWasCancelled);
	const FResumePoint* FindResume(const FGameplayAbilitySpecHandle& Handle);

	/** 이어 쓸 때 경로 조건이 보는 의도. 키를 이 어빌리티의 입력 상태로 다시 푼다. 풀리지 않으면 false. */
	bool ResolveResumeIntent(const UYSGameplayAbility* Ability, const FGameplayTag& InputTag, FGameplayTag& OutIntent) const;
	FString DescribeResumeInput(UYSGameplayAbility* Ability, int32 NodeIndex, const FGameplayTag& InputTag, const FGameplayTag& Intent) const;

	bool FailResume(UYSGameplayAbility* Ability, const FGameplayAbilitySpecHandle& Handle, const FGameplayTag& InputTag, const FGameplayTag& Intent);
	void RemoveResume(const FGameplayAbilitySpecHandle& Handle, const TCHAR* Reason);
	void ExpireResume(FGameplayAbilitySpecHandle Handle);

	bool HasActiveAbility() const;
	void StartGraceClocks();
	void StopGraceClocks();

	void LogJudge(const FGameplayTag& Intent, EYSInputPhase InputPhase, const TCHAR* Step, const UGameplayAbility* Ability, bool bBuffered) const;
	float GetNow() const;

	TWeakObjectPtr<UGameplayAbility> LastCutAbility;

	// 켜진 어빌리티마다 이번 발동에서 마지막으로 입력 창이 열린 노드.
	TMap<FGameplayAbilitySpecHandle, int32> WindowNodes;

	// 그 앞에 창이 열렸던 노드. 타격 전에 끊기면 여기서 이어 가 끊긴 타를 다시 낸다.
	TMap<FGameplayAbilitySpecHandle, int32> PrevWindowNodes;

	TMap<FGameplayAbilitySpecHandle, FResumePoint> Resumes;

	// ② 가 끊었고 끝남 알림이 아직 안 온 어빌리티.
	TSet<FGameplayAbilitySpecHandle> CutHandles;

	// 그중 판정 구간이 끝나기 전에 끊긴 어빌리티. 끊는 순간 몽타주 위치로 정한다.
	TSet<FGameplayAbilitySpecHandle> CutBeforeHitHandles;

	// ② 가 켠 발동과 그 키. 남길 때 같은 키로 이어 쓸 경로가 있는지 본다. 없는 발동은 판정 밖 발동이다.
	TMap<FGameplayAbilitySpecHandle, FGameplayTag> StartInputs;

	// ② 가 지금 켜는 어빌리티와 그 입력. 판정 밖 발동은 이어 가지 않는다.
	FGameplayAbilitySpecHandle PendingResumeHandle;
	FGameplayTag PendingInputTag;
	EYSInputPhase PendingInputPhase = EYSInputPhase::Pressed;
};
