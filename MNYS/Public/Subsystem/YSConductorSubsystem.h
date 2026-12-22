// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "YSConductorSubsystem.generated.h"

class APlayerController;
class UGameplayAbility;
class UYSCombatTargetComponent;
class UYSConductorBeatPool;
class UYSConductorPermitPool;
class UYSConductorTuning;
struct FAbilityEndedData;
struct FActiveGameplayEffectHandle;
struct FGameplayEffectSpec;
struct FGameplayEventData;
struct FOnAttributeChangeData;

/** 전투 지휘자. 명단과 틱 순서, 주목도, 허락 신청, 알림을 갖는다. 허락 풀은 부품이 맡고, 부품끼리는 서로 부르지 않는다. 합 지표 CSV 는 UYSConductorMetricsSubsystem 에 넘긴다. */
UCLASS()
class MNYS_API UYSConductorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public :
	static UYSConductorSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UYSConductorSubsystem, STATGROUP_Tickables); }

	void Register(APawn* Pawn);
	void Unregister(APawn* Pawn);

	bool HasPermit(const AActor* Actor, EYSConductorPermit Permit) const;

	/** 몬스터가 신청할 허락을 통째로 바꾼다. 새로 든 종류만 신청 시각을 적는다. 받은 허락은 풀의 회수 규칙만 따른다. */
	void SetRequests(const APawn* Pawn, const TArray<EYSConductorPermit>& Permits);

	void SetArrived(const APawn* Pawn, bool bArrived);
	bool IsArrived(const AActor* Actor) const;

	const TArray<FYSConductorMember>& GetMembers() const { return Members; }
	const FYSConductorPermitHolder* FindHolder(const AActor* Actor, EYSConductorPermit Permit) const;
	int32 CountOccupied(EYSConductorPermit Permit) const;
	const UYSConductorTuning& GetTuning() const;

	EYSConductorProfile GetProfile() const { return Profile; }

	/** Source 가 켜 둔 동안 이 프로필을 쓴다. 남은 적이 1명이면 1대1 이 이긴다. 나중에 켠 쪽이 이긴다. */
	void SetProfileOverride(const UObject* Source, EYSConductorProfile InProfile);
	void ClearProfileOverride(const UObject* Source);

	/** 쥔 허락이 보내는 링. 허락이 없거나 표에 없으면 false. */
	bool FindPermitRing(const AActor* Actor, EYSConductorRing& OutRing) const;

protected :
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private :
	void Step(float DeltaTime);

	/** 델리게이트를 풀고 허락을 돌려받은 뒤 명단에서 뺀다. 폰이 이미 사라졌어도 같은 길로 간다. */
	void RemoveMemberAt(int32 Index);

	void RefreshPlayer();
	FYSConductorFrame MakeFrame(float DeltaTime) const;
	EYSConductorProfile ChooseProfile() const;

	/** Except 풀을 뺀 나머지 풀에서 허락을 쥔 적. bAttackingOnly 면 치는 중인 적만. */
	TSet<const APawn*> CollectHolders(const UYSConductorPermitPool* Except, bool bAttackingOnly) const;

	UYSConductorPermitPool* FindPool(EYSConductorPermit Permit) const;
	FYSConductorMember* FindMember(const AActor* Actor);
	bool IsDodgeAbility(const UGameplayAbility* Ability) const;
	float Now() const;

	/** 반납 · 회수된 허락. 공격 박자만 행을 남긴다. */
	void RecordEnded(EYSConductorPermit Permit, const TArray<FYSConductorPermitHolder>& Ended, float Time) const;
	void RecordPlayerHit(const APawn* Attacker, const TCHAR* Cause, float Time) const;

	void BindPlayerPawn(APawn* Pawn);
	void UnbindPlayerPawn();
	void UnbindTargetComponent();

	void HandleAbilityActivated(UGameplayAbility* Ability, TWeakObjectPtr<APawn> Pawn);
	void HandleAbilityEnded(const FAbilityEndedData& Data, TWeakObjectPtr<APawn> Pawn);
	void HandleMemberHpChanged(const FOnAttributeChangeData& Data, TWeakObjectPtr<APawn> Pawn);
	void HandleMemberHit(const FGameplayEventData* Payload, TWeakObjectPtr<APawn> Pawn);
	void HandleActorDefeated(AActor* Defeated);
	void HandlePlayerEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);
	void HandlePlayerAbilityActivated(UGameplayAbility* Ability);

	UFUNCTION()
	void HandleTargetChanged(AActor* OldTarget, AActor* NewTarget, EYSTargetChangeReason Reason);

	UFUNCTION()
	void HandleLockOnChanged(AActor* LockedTarget);

private :
	UPROPERTY(Transient)
	TObjectPtr<UYSConductorTuning> Tuning;

	UPROPERTY(Transient)
	TObjectPtr<UYSConductorBeatPool> BeatPool;

	// 틱마다 이 순서로 돈다.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UYSConductorPermitPool>> Pools;

	TArray<FYSConductorMember> Members;

	TWeakObjectPtr<APlayerController> BoundController;
	TWeakObjectPtr<UYSCombatTargetComponent> BoundTargetComponent;
	TWeakObjectPtr<APawn> PlayerPawn;
	TWeakObjectPtr<UAbilitySystemComponent> PlayerASC;
	FDelegateHandle PlayerEffectHandle;
	FDelegateHandle PlayerAbilityHandle;
	FDelegateHandle DefeatedHandle;

	TWeakObjectPtr<AActor> CurrentTarget;
	TWeakObjectPtr<AActor> LockedTarget;

	float AccumulatedTime = 0.f;

	EYSConductorProfile Profile = EYSConductorProfile::Surround;
	TArray<TPair<TWeakObjectPtr<const UObject>, EYSConductorProfile>> ProfileOverrides;
};
