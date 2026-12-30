// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "General/YSEnum.h"
#include "YSAbilitySystemComponent.generated.h"


enum class EYSDamageType : uint8;
struct FYSCharacterInfo;
struct FYSGrantedAbilityData;
class UYSGameplayAbility;
class UYSActionJudge;

USTRUCT()
struct FYSCooldownEntry
{
	GENERATED_BODY()

	UPROPERTY()
	TSubclassOf<UGameplayAbility> AbilityClass;

	UPROPERTY()
	FName CooldownGroup;

	// 쓴 충전마다 다시 차는 시각. 오름차순이다.
	UPROPERTY()
	TArray<float> RechargeEndTimes;

	// 마지막으로 쓴 쿨다운 길이. HUD 막대의 분모다.
	UPROPERTY()
	float RechargeDuration = 0.f;

	// 다음 충전이 차는 순간 알리는 타이머.
	FTimerHandle RechargeTimer;
};


/** 구간 노티파이가 더한 태그. 몽타주를 튼 어빌리티가 끝나면 노티파이 끝을 기다리지 않고 뺀다. */
struct FYSNotifyTagShare
{
	TWeakObjectPtr<const UObject> Notify;
	int32 MontageInstanceID = INDEX_NONE;
	TWeakObjectPtr<const UGameplayAbility> Ability;
	FGameplayTagContainer Tags;
};

/** 파츠가 더한 패시브 GE 행 하나와, 그 행이 마지막으로 건 효과. */
USTRUCT()
struct FYSPartPassive
{
	GENERATED_BODY()

	UPROPERTY()
	FYSPassiveEffectRow Row;

	FActiveGameplayEffectHandle AppliedHandle;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGameplayTagStateChanged, const FGameplayTag&, Tag, bool, IsActive);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAbilityHit, UYSGameplayAbility*, const TArray<FHitResult>&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCooldownChanged, TSubclassOf<UGameplayAbility>);
DECLARE_MULTICAST_DELEGATE(FOnAbilityOverridesChanged);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UYSAbilitySystemComponent();
	static UYSAbilitySystemComponent* Get(AActor* Owner);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual int32 HandleGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload) override;

	/** 피해 처리가 때린 쪽에 보내는 이벤트. 패시브 GE 행의 피해 종류 조건을 DamageType 으로 가른다. 켜진 어빌리티 수만 돌려준다. */
	int32 HandleDamageEvent(FGameplayTag EventTag, const FGameplayEventData* Payload, EYSDamageType DamageType);

	/** 수치를 넣어 자신에게 건다. 수치가 없거나 0 이면 걸지 않고 빈 핸들을 돌려준다. */
	FActiveGameplayEffectHandle ApplyEffectToSelf(const FYSGameplayEffectHandler& Effect);

	/** 파츠가 더한 패시브 GE 행을 통째로 받는다. 앞서 받은 행이 건 효과는 뺀다. */
	void SetPartPassives(const TArray<FYSPassiveEffectRow>& Rows);

	/** 쓰러질 피해를 받았을 때 부른다. 패시브 GE 표에 Event.OnFatal 행이 있고 이번 런에 안 썼으면 그 이벤트를 쏘고 true. */
	bool TryResistFatalDamage();

	UYSActionJudge* GetActionJudge();

	/** 태그 계층을 보지 않은 수. Block.Input 이 Block.Input.Action 을 세지 않게 한다. */
	int32 GetExplicitTagCount(const FGameplayTag& Tag) const { return GameplayTagCountContainer.GetExplicitTagCount(Tag); }

	void AddNotifyTags(const UObject* Notify, int32 MontageInstanceID, const FGameplayTagContainer& Tags);
	void RemoveNotifyTags(const UObject* Notify, int32 MontageInstanceID);

	void ApplyStatInitialization();
	void ApplyResourceRecharge(const FYSCharacterInfo* CharacterInfo);

	void ApplyDerivedStats(bool bRefillHp = false);

	// 파생 스탯을 낸 직후에 부른다. 레벨 배율을 최대 체력 수정치로 한 번 건다. 기본값은 건드리지 않는다.
	void ApplyLevelHpScale(bool bRefillHp = true);

	/** 기본 스탯이 바뀐 뒤 파생 스탯과 레벨 체력 배율을 다시 낸다. 체력은 채우지 않는다. */
	void RefreshDerivedStats();

	void GiveInitAbility();

	/** 입력마다 바꿔 낄 어빌리티를 통째로 받는다. 빈 목록이면 모두 원래대로다. */
	void SetAbilityOverrides(const TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>>& InOverrides);

	/** 입력에 묶인 어빌리티가 바뀐 뒤 알린다. */
	FOnAbilityOverridesChanged OnAbilityOverridesChanged;

	virtual void OnTagUpdated(const FGameplayTag& Tag, bool TagExists) override;
	
	void AllocateSkillToAbilityTag(const FGameplayTag& SkillTag, const TSubclassOf<UGameplayAbility> AbilityClass);
	
	/** 충전을 MaxCharges 만큼 다 썼으면 true. 최대 충전 수는 기록에 두지 않고 부를 때 받아, 강화로 바뀌면 바로 따른다. */
	bool IsOnCooldown(TSubclassOf<UGameplayAbility> Ability, int32 MaxCharges = 1) const;

	/** 다시 차는 중인 충전 수. */
	int32 GetRechargingCount(TSubclassOf<UGameplayAbility> Ability) const;

	/** 다음 충전이 차는 시각. 차는 중인 충전이 없으면 0. */
	float GetNextRechargeEndTime(TSubclassOf<UGameplayAbility> Ability) const;

	float GetRechargeDuration(TSubclassOf<UGameplayAbility> Ability) const;

	/** 충전을 쓰거나 한 칸이 다시 찰 때 알린다. */
	FOnCooldownChanged OnCooldownChanged;

	/** 이 입력에 묶인 어빌리티가 하나 이상 있고 모두 쿨타임이면 true. */
	bool AreInputAbilitiesOnCooldown(const FGameplayTagContainer& InputTags) const;

	void AddAirUsage(const FGameplayAbilitySpecHandle& Ability)
	{
		AirUsedHandles.Add(Ability);
	}
	
	void ClearAirUsage();
	
	void StartCoolDown(TSubclassOf<UGameplayAbility> Ability, float Duration);

	/** 두 어빌리티가 같은 쿨다운을 세는가. 같은 클래스이거나 같은 쿨다운 묶음이다. */
	bool SharesCooldown(TSubclassOf<UGameplayAbility> A, TSubclassOf<UGameplayAbility> B) const;

	AActor* GetLastJustAvoidInstigator() const { return LastJustAvoidInstigator.Get(); }

	/** 피한 판정이 원거리였나. 투사체는 반격 전에 풀 정리로 사라질 수 있어 피한 순간에 가려 둔다. */
	bool WasLastJustAvoidRanged() const { return bLastJustAvoidRanged; }
	
protected:
	virtual void OnGiveAbility(FGameplayAbilitySpec& AbilitySpec) override;
	virtual void OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec) override;
	virtual void NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled) override;

	void OnEffectAppliedToSelf(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);

	/** 입력 바인딩을 플레이어 기준 한 번 저장한다. 스쿼드면 필드 폰이 세 슬롯을 모은다. */
	void SaveInputBindings();

	FGameplayTagContainer GetDataInputTag(const UClass* AbilityClass) const;

	/** 파츠가 바꾸기 전에 이 스펙에 묶여 있던 입력. 저장은 이것을 쓴다. 바뀐 채 저장하면 파츠를 뺀 뒤에도 남는다. */
	FGameplayTagContainer GetInputTagsWithoutOverrides(const FGameplayAbilitySpec& Spec) const;

	const FYSCooldownEntry* FindCooldownEntry(TSubclassOf<UGameplayAbility> Ability) const;
	FYSCooldownEntry* FindCooldownEntry(TSubclassOf<UGameplayAbility> Ability);
	static FName GetCooldownGroup(TSubclassOf<UGameplayAbility> Ability);
	static bool IsCooldownEntryOf(const FYSCooldownEntry& Entry, TSubclassOf<UGameplayAbility> Ability);
	void ScheduleRechargeTimer(TSubclassOf<UGameplayAbility> Ability);

public :
	UPROPERTY()
	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Ability")
	TObjectPtr<class UYSAbilityDataAsset> GrantAbilityData;

	FOnGameplayTagStateChanged OnGameplayTagStateChanged;

	/** 이 ASC 의 어빌리티가 적을 맞혔다. 플레이백 노드가 넘어가기 전에 방송한다. */
	FOnAbilityHit OnAbilityHit;

	UPROPERTY()
	TArray<FYSCooldownEntry> CooldownEntries;
	
	UPROPERTY()
	FActiveGameplayEffectHandle ResourceRechargeHandle;

	UPROPERTY()
	FActiveGameplayEffectHandle LevelHpScaleHandle;
	
	UPROPERTY()
	TSet<FGameplayAbilitySpecHandle> AirUsedHandles;

private:
	/** 파츠 하나가 바꾼 입력 하나. 원래 스펙은 두고 입력 태그만 옮긴다. */
	struct FYSAppliedOverride
	{
		FGameplayTag InputTag;
		FGameplayAbilitySpecHandle BaseHandle;
		FGameplayAbilitySpecHandle GivenHandle;
	};

	void RefreshAbilityOverrides();

	UPROPERTY(Transient)
	TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>> AbilityOverrides;

	TArray<FYSAppliedOverride> AppliedOverrides;

	UPROPERTY(Transient)
	TArray<FYSPartPassive> PartPassives;

	UPROPERTY(Transient)
	TObjectPtr<UYSActionJudge> ActionJudge;

	TArray<FYSNotifyTagShare> NotifyTagShares;

	TWeakObjectPtr<AActor> LastJustAvoidInstigator;
	bool bLastJustAvoidRanged = false;

	// 이 폰이 쓰러질 피해를 한 번 버텼다. 스테이지를 넘는 기록은 런이 가진다.
	bool bFatalResisted = false;
	FDelegateHandle FatalHealHandle;

	void HandleHpChangedAfterFatal(const FOnAttributeChangeData& Data);

	// PossessedBy 는 교대마다 온다. 부여 · 스탯 초기화는 한 번만 해야 해서 끝난 것을 기억한다.
	bool bInitAbilityGiven = false;
	bool bStatInitialized = false;
};
