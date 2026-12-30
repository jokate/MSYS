// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Combat/YSSwitchAbusePolicy.h"
#include "Data/YSDataStruct.h"
#include "General/YSEnum.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSSquadSubsystem.generated.h"


class UAbilitySystemComponent;
class UGameplayEffect;
class UYSAbilitySystemComponent;
class UYSGameplayAbility;
struct FYSCharacterInfo;
USTRUCT()
struct FYSSquadSlot
{
	GENERATED_BODY()

	UPROPERTY()
	FYSCharacterInfo CharacterInfo;
	
	UPROPERTY()
	TObjectPtr<APawn> Pawn = nullptr;

	// InitializeSquad 가 받은 Definitions 의 번호. 스폰하지 못한 대원이 있으면 슬롯 번호와 다르다.
	int32 MemberIndex = INDEX_NONE;
	
	FActiveGameplayEffectHandle BackupHandleOnField;
};

/** 조기 닫기 조건을 보고 있는 창 하나. 조건이 있는 트리거로 연 창만 남긴다. */
struct FYSTrackedSwitchWindow
{
	FActiveGameplayEffectHandle Handle;
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	TWeakObjectPtr<AActor> Target;
	EYSSwitchTrigger Trigger = EYSSwitchTrigger::TargetSwitch;
	float OpenTime = 0.f;
};

/** 스위치 창 안에서 나간 공격 하나. 공격 쪽이 발동 때 채워 ReportSwitchAttack 으로 낸다. 지금은 컨텍스트 스위치 변형만 낸다. */
USTRUCT(BlueprintType)
struct FYSSwitchAttackReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	EYSSwitchTrigger Trigger = EYSSwitchTrigger::TargetSwitch;

	// 진입기 형 표의 행 이름. 컨텍스트 스위치는 재생한 몽타주 이름.
	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	FName Row = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	EYSImpactGrade Impact = EYSImpactGrade::M;

	// 남용 감쇠 배율. 1 이면 감쇠 없음.
	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	float EffectScale = 1.f;

	// 창을 연 전환이 타겟이 없던 상태의 첫 잡기였다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	bool bFirstGrab = false;

	UPROPERTY(BlueprintReadOnly, Category = "YS | Squad")
	TObjectPtr<AActor> Target = nullptr;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYSOnTagGaugeChanged, float, NewGauge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FYSOnActiveSlotChanged, int32, OldSlot, int32, NewSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FYSOnSwitchWindowOpened, EYSSwitchTrigger, Trigger, AActor*, Target, float, AbuseCooldown);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYSOnSwitchAttackFired, const FYSSwitchAttackReport&, Report);


UCLASS()
class MNYS_API UYSSquadSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
	
public :
	UYSSquadSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 3인 스쿼드를 구성한다. 살아 있는 첫 대원이 시작 캐릭터다. HpRatios 는 Definitions 와 같은 순서의 최대 체력 대비 비율이고(0 이면 쓰러진 채), 비우면 모두 가득 찬다. 대원 스탯 효과는 폰의 대원 스탯 컴포넌트가 스탯 초기화 뒤, 체력 비율을 넣기 전에 모아 건다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Squad", meta = (AutoCreateRefTerm = "HpRatios"))
	void InitializeSquad(const TArray<FYSCharacterInfo>& Definitions, const FTransform& SpawnTransform, const TArray<float>& HpRatios);

	/** 쓰러졌으면 0. 슬롯에 없는 대원이면 false 이고 OutRatio 를 건드리지 않는다. */
	bool GetMemberHpRatio(int32 MemberIndex, float& OutRatio) const;

	/** 필드 대원의 편성 번호. 스쿼드가 비었으면 INDEX_NONE. */
	int32 GetActiveMember() const { return Slots.IsValidIndex(ActiveSlot) ? Slots[ActiveSlot].MemberIndex : INDEX_NONE; }

	/** 살아 있는 대원에게 Effect 를 한 번 건다. 쓰러진 대원의 폰은 숨긴 채 남아 있지만 건너뛴다. 회복 같은 즉시 효과용이다. 런 동안 남는 효과는 런 서브시스템 목록에 넣는다. */
	void ApplyEffectToMembers(TSubclassOf<UGameplayEffect> Effect) const;
	
	UFUNCTION(BlueprintCallable, Category = "YS | Squad")
	bool RequestTag(int32 SlotIndex, bool bSwitchAttack);

	/** 현재 캐릭터가 다운됐을 때 호출. 쿨다운을 무시하고 살아있는 슬롯으로 강제 교대한다. 살아있는 슬롯이 없으면 전멸을 알리고 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Squad")
	bool ForceTagOnDown();

	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	bool IsTagOnCooldown() const;

	/** 진입기 교대끼리의 쿨. 태그 쿨과 따로 돈다. */
	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	bool IsSwitchEntryOnCooldown() const;

	/** 타겟 선택끼리의 쿨. 창을 연 때부터 돈다. */
	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	bool IsTargetSelectOnCooldown() const;

	/** E 로 연 타겟 선택 창이 필드 캐릭터의 지금 입력 상태인가. */
	bool IsSelectingTarget() const;

	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	APawn* GetActivePawn() const;

	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	int32 GetActiveSlot() const { return ActiveSlot; }

	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	int32 GetSlotCount() const { return Slots.Num(); }

	/** 슬롯의 정의와 ASC를 함께 꺼낸다. 해금 시스템이 캐릭터를 찾을 때 쓴다. 슬롯이 유효하면 true. */
	bool GetSlotInfo(int32 SlotIndex, FYSCharacterInfo& OutDefinition, UYSAbilitySystemComponent*& OutASC) const;

	/** 현재 필드 캐릭터의 ASC. 스쿼드가 비었으면 조종 중인 폰의 ASC 다. */
	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	UYSAbilitySystemComponent* GetActiveASC() const;
	
	UFUNCTION(BlueprintCallable, Category = "YS | Squad")
	void AddTagGauge(float Amount);

	/** 게이지를 소모한다. 부족하면 false를 반환하고 아무것도 소모하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Squad")
	bool TryConsumeGauge(float Cost);

	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	float GetTagGauge() const { return TagGauge; }

	/** 스위치 창을 연다. 어느 트리거가 여는지 · 남용 제어는 YS Developer Settings 를 따른다. 열렸으면 true. */
	UFUNCTION(BlueprintCallable, Category = "YS | Squad")
	bool TryOpenSwitchWindow(EYSSwitchTrigger Trigger, AActor* Target, float BaseCost);

	/** 스위치 어택의 경직 · 그로기 감소에 곱할 배율 (남용 정책 ② 가 쓴다). 적중 쪽에서 읽는다. */
	UFUNCTION(BlueprintPure, Category = "YS | Squad")
	float GetSwitchEffectScale(const AActor* Target) const;

	/** 이 대상에게 남용 제어가 걸려 있는 남은 시간. 대상을 따지지 않는 정책이면 대상과 상관없다. HUD 가 타겟을 바꿀 때 읽는다. */
	float GetSwitchAbuseCooldownRemaining(const AActor* Target) const;

	/** 마지막으로 스위치 창을 연 트리거. 창 안 입력이 어느 쪽 공격인지 가를 때 읽는다. */
	EYSSwitchTrigger GetLastOpenTrigger() const { return LastOpenTrigger; }

	/** 열려 있는 스위치 창 GE 를 걷는다. 다운 때 부른다. */
	void CloseSwitchWindow(UAbilitySystemComponent* ASC) const;

	/** 스위치 창 안 공격이 나갔다고 알리고 남용 기록을 남긴다. 적중 전, 발동 시점에 부른다. */
	void ReportSwitchAttack(const FYSSwitchAttackReport& Report);

	UPROPERTY(BlueprintAssignable, Category = "YS | Squad")
	FYSOnTagGaugeChanged OnTagGaugeChanged;

	UPROPERTY(BlueprintAssignable, Category = "YS | Squad")
	FYSOnActiveSlotChanged OnActiveSlotChanged;

	/** 창 GE 를 건 직후. AbuseCooldown 은 남용 정책상 다시 열 수 있을 때까지 남은 시간이다. */
	UPROPERTY(BlueprintAssignable, Category = "YS | Squad")
	FYSOnSwitchWindowOpened OnSwitchWindowOpened;

	UPROPERTY(BlueprintAssignable, Category = "YS | Squad")
	FYSOnSwitchAttackFired OnSwitchAttackFired;

protected:
	void PerformTag(int32 NewSlot, bool bSwitchAttack, bool bOpenSwitchWindow = false);

	/** 창을 열 수 있는지 보고 이번 소모량을 낸다. 상태는 바꾸지 않는다. */
	bool EvaluateSwitchWindow(EYSSwitchTrigger Trigger, const AActor* Target, float BaseCost, float& OutCost) const;

	/** 창 GE 를 건다. 수동 전환이 아니면 남용 기록도 남긴다. 게이지는 호출한 쪽이 이미 썼다. GE 가 안 걸렸으면 경고를 남기고 false. */
	bool OpenSwitchWindow(EYSSwitchTrigger Trigger, UYSAbilitySystemComponent* ASC, AActor* Target);

	/** 이 트리거가 읽고 쓸 남용 기록. 설정의 기록 범위가 공유면 모든 트리거가 한 벌을 쓴다. */
	const FYSSwitchAbuseState& GetAbuseState(EYSSwitchTrigger Trigger) const;
	EYSSwitchTrigger GetAbuseStateKey(EYSSwitchTrigger Trigger) const;
	void ResetSwitchAbuseStates();

	/** 조건이 있는 트리거면 창을 기록하고 다음 틱부터 본다. 같은 트리거의 이전 창은 새 창이 대신한다. */
	void TrackSwitchWindow(EYSSwitchTrigger Trigger, UAbilitySystemComponent* ASC, FActiveGameplayEffectHandle Handle, AActor* Target);

	/** 열린 동안 매 틱 조기 닫기 조건을 본다. 창이 먼저 닫혔으면(상한 · 다운 · 입력) 기록만 지운다. */
	void PollTrackedSwitchWindows();

	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	void HandleTargetSelectRequested();

	void HandleAbilityHit(UYSGameplayAbility* Ability, const TArray<FHitResult>& HitResults);
	void HandleActorDefeated(AActor* Defeated);
	void HandleZoneCleared(int32 ZoneSlotIndex);
	void HandleJustAvoided(AActor* Avoider);
	void HandleDamageTaken(AActor* Target);

	/** 맞은 적 하나당 수급량. 콤보 막타 노드 → 스킬 목록 → 공격 적중 순으로 본다. */
	float GetHitGaugeGain(UYSGameplayAbility* Ability) const;

	/** 스쿼드가 2인 이상일 때만 채운다. 필드 대원의 TagGaugeRate 를 곱한다. */
	void GainTagGauge(float BaseAmount);

	/** 교대 키(벤치 번호)를 받는다. 대원마다 입력 상태 머신의 원본 통로로 들어온다. */
	UFUNCTION()
	void HandleRawInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase);

	/** 누름에서 기다린다. 홀드 시간 전에 떼면 일반 교대, 넘기면 진입기 교대로 요청한다. */
	void BeginBenchHold(int32 BenchIndex);
	void HandleBenchHoldElapsed();
	void ResolveBenchHold(bool bSwitchAttack);
	void ClearBenchHold();

	void BindSlotInputs();
	void UnbindSlotInputs();

	/** 벤치 번호(필드 대원을 뺀 슬롯 순서, 0부터)의 슬롯. 없으면 INDEX_NONE. */
	int32 GetBenchSlot(int32 BenchIndex) const;

	bool IsSlotAlive(int32 SlotIndex) const;
	void InitializeSlotStats(int32 SlotIndex, float HpRatio) const;
	void ApplyEffectToSlot(int32 SlotIndex, TSubclassOf<UGameplayEffect> Effect) const;

	void ApplyTagSwapEnterEffect(int32 SlotIndex) const;

	AActor* GetCurrentCombatTarget() const;
	
	void RefreshBackupPassives();
	
	void SetPawnActive(APawn* Pawn, bool bActive);

	UYSAbilitySystemComponent* GetASC(int32 SlotIndex) const;;

private:
	UPROPERTY()
	TArray<FYSSquadSlot> Slots;

	UPROPERTY()
	int32 ActiveSlot = 0;

	UPROPERTY()
	float TagGauge = 0.f;

	FTimerHandle TagCooldownTimer;

	FTimerHandle SwitchEntryCooldownTimer;

	FTimerHandle TargetSelectCooldownTimer;

	// 쥐고 있는 교대 키의 벤치 번호. 없으면 INDEX_NONE.
	int32 HeldBenchIndex = INDEX_NONE;

	FTimerHandle BenchHoldTimer;

	TMap<EYSSwitchTrigger, FYSSwitchAbuseState> SwitchAbuseStates;

	// 효과 배율(GetSwitchEffectScale)은 지금 열린 창을 연 트리거의 기록으로 읽는다.
	EYSSwitchTrigger LastOpenTrigger = EYSSwitchTrigger::TagSwap;

	TArray<FYSTrackedSwitchWindow> TrackedSwitchWindows;

	FTimerHandle SwitchWindowPollTimer;

	FDelegateHandle WorldCleanupHandle;
	FDelegateHandle TargetSelectRequestedHandle;
	FDelegateHandle ActorDefeatedHandle;
	FDelegateHandle ZoneClearedHandle;
	FDelegateHandle JustAvoidedHandle;
	FDelegateHandle DamageTakenHandle;
};