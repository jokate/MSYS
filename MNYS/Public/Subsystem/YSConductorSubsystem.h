// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "YSConductorSubsystem.generated.h"

class UGameplayAbility;
class UYSConductorTuning;
struct FAbilityEndedData;
struct FActiveGameplayEffectHandle;
struct FGameplayEffectSpec;
struct FGameplayEventData;

/** 전투에 든 적의 명단과 공격 지표. 언제 무엇을 쓸지는 적이 스스로 정하고, 여기서는 막지 않는다. 지표 CSV 는 UYSConductorMetricsSubsystem 에 넘긴다. */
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

	const TArray<FYSConductorMember>& GetMembers() const { return Members; }
	const UYSConductorTuning& GetTuning() const;

protected :
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private :
	/** 델리게이트를 푼 뒤 명단에서 뺀다. 폰이 이미 사라졌어도 같은 길로 간다. */
	void RemoveMemberAt(int32 Index);

	void RefreshPlayer();
	void BindPlayerPawn(APawn* Pawn);
	void UnbindPlayerPawn();

	FYSConductorMember* FindMember(const AActor* Actor);
	bool IsDodgeAbility(const UGameplayAbility* Ability) const;
	float Now() const;

	void FinishAttack(FYSConductorMember& Member, bool bRemoved);
	void AddMetricsRow(const FYSConductorMember& Member, const FYSConductorAttack& Attack, const TCHAR* Result) const;

	void HandleAbilityActivated(UGameplayAbility* Ability, TWeakObjectPtr<APawn> Pawn);
	void HandleAbilityEnded(const FAbilityEndedData& Data, TWeakObjectPtr<APawn> Pawn);
	void HandleMemberHit(const FGameplayEventData* Payload, TWeakObjectPtr<APawn> Pawn);
	void HandleActorDefeated(AActor* Defeated);
	void HandlePlayerEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);
	void HandlePlayerAbilityActivated(UGameplayAbility* Ability);

private :
	UPROPERTY(Transient)
	TObjectPtr<UYSConductorTuning> Tuning;

	TArray<FYSConductorMember> Members;

	TWeakObjectPtr<APawn> PlayerPawn;
	TWeakObjectPtr<UAbilitySystemComponent> PlayerASC;
	FDelegateHandle PlayerEffectHandle;
	FDelegateHandle PlayerAbilityHandle;
	FDelegateHandle DefeatedHandle;

	float AccumulatedTime = 0.f;
	float LastAttackStartTime = -1.f;
};
