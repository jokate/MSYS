// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "YSConductorSubsystem.generated.h"

class UGameplayAbility;
class UYSCombatTargetComponent;
class UYSConductorAttention;
class UYSConductorBeatPool;
class UYSConductorMetrics;
class UYSConductorPermitPool;
class UYSConductorSlots;
class UYSConductorTuning;
struct FAbilityEndedData;
struct FActiveGameplayEffectHandle;
struct FGameplayEffectSpec;
struct FGameplayEventData;
struct FOnAttributeChangeData;

/** 전투 지휘자. 명단과 틱 순서, 알림만 갖는다. 대기 자리 · 주목도 · 허락 풀 · 합 지표는 부품이 맡고, 부품끼리는 서로 부르지 않는다. */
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

	/** WeightOverride 가 0 이면 캡슐 크기로 자리 무게를 정한다. */
	void Register(APawn* Pawn, int32 WeightOverride);
	void Unregister(APawn* Pawn);

	bool HasPermit(const AActor* Actor, EYSConductorPermit Permit) const;

	/** 대기 자리가 있으면 그 위치와 true. 없으면 바깥 띠 위의 점과 false. */
	bool GetWaitLocation(const APawn* Pawn, FVector& OutLocation) const;

	const TArray<FYSConductorSlot>& GetSlots() const;
	const TArray<FYSConductorMember>& GetMembers() const { return Members; }
	const FYSConductorPermitHolder* FindHolder(const AActor* Actor, EYSConductorPermit Permit) const;
	int32 CountHolders(EYSConductorPermit Permit) const;
	const UYSConductorTuning& GetTuning() const;

protected :
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private :
	void Step(float DeltaTime);
	void RefreshPlayer();
	FYSConductorFrame MakeFrame(float DeltaTime) const;

	/** Except 풀을 뺀 나머지 풀에서 허락을 쥔 적. bAttackingOnly 면 치는 중인 적만. */
	TSet<const APawn*> CollectHolders(const UYSConductorPermitPool* Except, bool bAttackingOnly) const;

	UYSConductorPermitPool* FindPool(EYSConductorPermit Permit) const;
	FYSConductorMember* FindMember(const AActor* Actor);
	bool IsDodgeAbility(const UGameplayAbility* Ability) const;
	float Now() const;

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
	TObjectPtr<UYSConductorSlots> Slots;

	UPROPERTY(Transient)
	TObjectPtr<UYSConductorAttention> Attention;

	UPROPERTY(Transient)
	TObjectPtr<UYSConductorBeatPool> BeatPool;

	// 틱마다 이 순서로 돈다.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UYSConductorPermitPool>> Pools;

	UPROPERTY(Transient)
	TObjectPtr<UYSConductorMetrics> Metrics;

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
};
