// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Components/ActorComponent.h"
#include "General/YSEnum.h"
#include "YSCombatTargetComponent.generated.h"

class UYSCombatProfile;
class UYSInputStateMachineComponent;
struct FYSCombatFacingOverride;
struct FYSLockOnCameraRule;
struct FYSTurnSourceRule;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FYSOnCombatTargetChanged, AActor*, OldTarget, AActor*, NewTarget, EYSTargetChangeReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYSOnLockOnChanged, AActor*, LockedTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYSOnNearbyEnemiesChanged, const TArray<AActor*>&, NearbyEnemies);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYSOnEngagementChanged);

/** Q/E 수동 전환(첫 잡기 포함) 한 번의 기록. 캐릭터가 타겟이 바뀐 프레임에 바로 돌기 때문에 정면은 SetTarget 전에 남긴다. */
struct FYSManualSwitchSnapshot
{
	TWeakObjectPtr<AActor> Target;
	FVector PreSwitchForward = FVector::ForwardVector;
	float Time = -BIG_NUMBER;
	// 전환 전에 타겟이 없었다.
	bool bFirstGrab = false;
};

/** 플레이어 공격의 대상과 락온 여부를 갖는다. 컨트롤러에 둬서 태그 교대로 폰이 바뀌어도 타겟이 이어진다. 카메라는 OnLockOnChanged 를 구독해 따라간다. 주변 적 감지로 교전 시작 · 종료도 판정한다. 몸 회전 규칙과 락온 카메라 규칙도 폰의 지금 상태를 보고 여기서 고른다. 캐릭터별 수치는 UYSCombatProfile 에만 있다. */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSCombatTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYSCombatTargetComponent();

	/** 폰이나 컨트롤러 어느 쪽을 넘겨도 찾는다. */
	static UYSCombatTargetComponent* Get(const AActor* PawnOrController);

	/** 지금 조종 중인 플레이어의 것. 분신처럼 주인이 벤치로 교대돼 컨트롤러를 잃어도 남아 있는 액터가 쓴다. */
	static UYSCombatTargetComponent* GetLocalPlayer(const UObject* WorldContext);

	/** 공격을 받아 낸 뒤 돌아설 대상. 근거리면 공격자, 원거리면 공격자가 공격 사정거리 안일 때만 공격자이고 밖이면 지금 타겟이다. */
	AActor* ResolveCounterTarget(AActor* Attacker, bool bRangedHit) const;

	UFUNCTION(BlueprintPure, Category = "YS | CombatTarget")
	AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

	/** 공격 시점 평가. 점수가 가장 높은 후보로 바꾸고 돌려준다. 수동 · 강제로 정한 타겟이 아직 주변 적이거나 저스트 회피 창 중이면 평가를 건너뛰고 지금 타겟을 그대로 낸다. */
	UFUNCTION(BlueprintCallable, Category = "YS | CombatTarget")
	AActor* RefreshTarget();

	/** 수동 전환을 누르면 잡힐 적. 타겟이 바뀔 때 정해 두고 다음에 바뀔 때까지 그대로 둔다. 전환이 막혔거나 후보가 없으면 nullptr. */
	AActor* FindCycleTarget(bool bNext) const;

	/** 수동 전환. FindCycleTarget 이 고른 적으로 넘긴다. @return 타겟이 바뀌었으면 true */
	UFUNCTION(BlueprintCallable, Category = "YS | CombatTarget")
	bool CycleTarget(bool bNext);

	UFUNCTION(BlueprintCallable, Category = "YS | CombatTarget")
	void ClearTarget();

	/** 락온 중이면 지금 타겟, 아니면 null. */
	AActor* GetLockedTarget() const { return bLockedOn ? CurrentTarget.Get() : nullptr; }

	/** 강제 락온. Q/E 로 고른 타겟처럼 주변 적으로 감지되는 동안 지킨다. */
	void ForceLockOn(AActor* Target);

	/** 대상까지의 거리 구간. 지금 타겟이면 이력(떨림 방지)을 적용한다. 이력은 읽기만 한다. */
	EYSTargetDistanceBand GetDistanceBand(const AActor* Target) const;

	const UYSCombatProfile* GetActiveProfile() const { return ActiveProfile.Get(); }

	/** 이 출처의 몸 회전이 지금 따를 규칙. 덮어쓰기 행에 없으면 프로필의 출처별 규칙이고, 거기도 없으면 nullptr 이다. */
	const FYSTurnSourceRule* FindTurnRule(APawn* Pawn, EYSFaceYawSource Source) const;

	/** 프로필의 막는 태그 · 막는 입력 상태 중 하나라도 폰에 걸려 있나. */
	bool IsTurnBlocked(APawn* Pawn) const;

	/** 락온 카메라가 지금 따를 규칙. 덮어쓰기 행이 카메라를 정하지 않으면 프로필의 기본 규칙이다. 프로필이 없으면 nullptr. */
	const FYSLockOnCameraRule* FindLockOnCameraRule(APawn* Pawn) const;

	const FYSManualSwitchSnapshot& GetManualSwitchSnapshot() const { return ManualSwitchSnapshot; }

	UFUNCTION(BlueprintPure, Category = "YS | CombatTarget")
	bool IsEngaged() const { return bEngaged; }

	UFUNCTION(BlueprintPure, Category = "YS | CombatTarget")
	TArray<AActor*> GetNearbyEnemies() const;

	UPROPERTY(BlueprintAssignable, Category = "YS | CombatTarget")
	FYSOnCombatTargetChanged OnTargetChanged;

	// 락온 대상이 바뀌거나 풀릴 때. 풀리면 null 이다. OnTargetChanged 뒤에 온다.
	UPROPERTY(BlueprintAssignable, Category = "YS | CombatTarget")
	FYSOnLockOnChanged OnLockOnChanged;

	// 감지된 적 목록이 바뀔 때. 교전 시작보다 먼저 온다.
	UPROPERTY(BlueprintAssignable, Category = "YS | CombatTarget")
	FYSOnNearbyEnemiesChanged OnNearbyEnemiesChanged;

	// 감지된 적이 0명에서 1명 이상이 될 때.
	UPROPERTY(BlueprintAssignable, Category = "YS | CombatTarget")
	FYSOnEngagementChanged OnEngagementBegan;

	// 감지된 적 0명이 교전 종료 대기 시간만큼 이어질 때.
	UPROPERTY(BlueprintAssignable, Category = "YS | CombatTarget")
	FYSOnEngagementChanged OnEngagementEnded;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleRawInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase);

	void BindPawn(APawn* Pawn);
	void UnbindPawn();
	void ResolveProfile();

	APawn* GetOwnerPawn() const;
	bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

	void GatherCandidates(TArray<AActor*>& OutCandidates) const;

	/** 사정거리 · 시야각 · 가림 · 제외 상태. 모두 통과해야 후보다. */
	bool IsValidCandidate(const AActor* Candidate) const;
	bool IsExcluded(const AActor* Candidate) const;

	/** 후보는 레이더와 같은 주변 적이다. 지금 타겟(없으면 카메라 정면)에서 다음은 오른쪽(위에서 볼 때 시계 방향), 이전은 왼쪽으로 가장 가까운 적이다. */
	AActor* PickCycleTarget(bool bNext) const;
	bool IsCycleCandidate(const AActor* Candidate) const;

	/** 정해 둔 적이 죽거나 감지에서 벗어난 키만 다시 고른다. bRepickAll 이면 둘 다 다시 고른다. */
	void RefreshCycleTargets(bool bRepickAll);

	float ScoreCandidate(const AActor* Candidate) const;
	AActor* SelectBest(const TArray<AActor*>& Candidates) const;

	/** 수동 · 교전 시작 · 강제는 락온을 걸고, 자동 전환은 걸려 있던 락온만 옮긴다. */
	void SetTarget(AActor* NewTarget, EYSTargetChangeReason Reason);
	void ApplyTarget(AActor* NewTarget, bool bNewLockedOn, EYSTargetChangeReason Reason);

	/** 자동 전환. 타겟이 죽거나 조건을 벗어나면 유지 시간을 본 뒤 차선으로 넘긴다. */
	void MaintainTarget();

	/** 거리 구간 이력은 여기서만 쓴다. 묻는 쪽이 몇 번 묻든 결과가 같도록. */
	void UpdateDistanceBand();

	bool IsJustAvoidWindowActive() const;

	/** 폰의 지금 상태에 맞는 첫 덮어쓰기 행. 없으면 nullptr. */
	const FYSCombatFacingOverride* FindFacingOverride(APawn* Pawn) const;

	/** 지금 타겟을 수동 · 강제로 정했고 아직 주변 적 기준 안에 있다. */
	bool ShouldKeepChosenTarget() const;

	/** 주변 적 감지. 반경 = 공격 사정거리, 각도는 감지 시야각(360 이면 끔), 가림 · 제외는 후보와 같은 기준이다. */
	void ScanNearbyEnemies();
	bool IsAware(const AActor* Candidate) const;
	bool HasSameNearbyEnemies(const TArray<AActor*>& Found) const;
	void UpdateEngagement(bool bAnyEnemy);

	void BeginEngagement();
	void EndEngagement();

	// 교전 중 타겟을 잃으면 다시 잡기를 시작한다.
	UFUNCTION()
	void HandleOwnTargetChanged(AActor* OldTarget, AActor* NewTarget, EYSTargetChangeReason Reason);

	/** 교전 중 타겟이 없으면 점수 규칙으로 하나 고르고, 잡았거나 교전이 아니면 재시도를 멈춘다. 등 뒤 적이면 시야각 밖이라 돌아볼 때까지 유지 검사 간격으로 다시 고른다. */
	void TryEngageTarget();
	void StartEngageRetry();
	void StopEngageRetry();

private:
	TWeakObjectPtr<AActor> CurrentTarget;

	TWeakObjectPtr<UYSInputStateMachineComponent> BoundInputStateMachine;

	TWeakObjectPtr<const UYSCombatProfile> ActiveProfile;

	// 설정의 기본 프로필은 소프트 참조로 로드해 오므로 쥐고 있지 않으면 GC 로 사라질 수 있다.
	UPROPERTY(Transient)
	TObjectPtr<UYSCombatProfile> LoadedDefaultProfile;

	// 지금 타겟이 조건을 벗어난 시각. 음수면 조건 안이다.
	float LostSinceTime = -1.f;

	// 파괴로 약참조가 끊긴 것을 "원래 없던 것" 과 구분하려고 둔다.
	bool bHasTarget = false;

	bool bLockedOn = false;

	// 지금 타겟을 정한 쪽. 공격 시점 평가가 플레이어 · 효과가 고른 타겟을 점수로 덮지 않게 둔다.
	EYSTargetChangeReason CurrentReason = EYSTargetChangeReason::Auto;

	EYSTargetDistanceBand LastBand = EYSTargetDistanceBand::OutOfRange;
	bool bHasLastBand = false;

	bool bWarnedMissingProfile = false;

	FYSManualSwitchSnapshot ManualSwitchSnapshot;

	TArray<TWeakObjectPtr<AActor>> NearbyEnemies;

	TWeakObjectPtr<AActor> PrevCycleTarget;
	TWeakObjectPtr<AActor> NextCycleTarget;

	bool bEngaged = false;

	// 감지된 적이 0명이 된 시각. 음수면 누군가 감지돼 있다.
	float EmptySinceTime = -1.f;

	FTimerHandle EngageRetryTimer;

	UPROPERTY(EditDefaultsOnly, Category = "YS | CombatTarget", meta = (DisplayName = "자동 유지 검사 간격 (초)", ClampMin = "0"))
	float MaintainInterval = 0.1f;
};
