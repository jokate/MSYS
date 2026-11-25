// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "UObject/Object.h"
#include "YSConductorPermitPool.generated.h"

class UGameplayAbility;

/** 허락 한 종류의 풀. 공격 시작 · 끝 · 반납은 같고, 누구에게 언제 주나만 파생이 정한다. OutEnded 는 반납되거나 회수된 허락이다(합 지표가 읽는다). */
UCLASS(Abstract)
class MNYS_API UYSConductorPermitPool : public UObject
{
	GENERATED_BODY()

public :
	EYSConductorPermit GetPermit() const { return Permit; }

	/** Excluded 는 다른 풀의 허락을 쥔 적이다. */
	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) {}

	/** 이 허락을 받은 적이 그 허락의 어빌리티를 켰으면 치는 중으로 넘긴다. */
	void TryStartAttack(const APawn* Owner, const UGameplayAbility* Ability, float Now);
	void TryFinishAttack(const APawn* Owner, FGameplayAbilitySpecHandle Handle, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	/** 명단에서 빠진 적. 치는 중이면 합 끝으로, 배정만 됐으면 회수로 처리한다. */
	void RemoveOwner(const APawn* Owner, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	const FYSConductorPermitHolder* Find(const AActor* Actor) const;
	FYSConductorPermitHolder* FindMutable(const AActor* Actor);
	bool Grants(const AActor* Actor) const;
	bool IsAttacking(const AActor* Actor) const;
	int32 Num() const { return Holders.Num(); }
	const TArray<FYSConductorPermitHolder>& GetHolders() const { return Holders; }
	TArray<FYSConductorPermitHolder>& GetHoldersMutable() { return Holders; }

protected :
	virtual void OnAttackStarted(FYSConductorPermitHolder& Holder, float Now) {}

	/** 기본은 바로 반납한다. */
	virtual void FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	FYSConductorPermitHolder& Grant(const TWeakObjectPtr<APawn>& Owner, float Now);
	void Revoke(int32 Index, TArray<FYSConductorPermitHolder>& OutEnded);

protected :
	EYSConductorPermit Permit = EYSConductorPermit::Beat;
	TArray<FYSConductorPermitHolder> Holders;
};

/** 공격 박자. 화면 안 · 대기 자리 있음 중 주목도 1위, N 번째마다 2위. 합 끝 뒤 회복 간격 동안 자리를 비우지 않는다. */
UCLASS()
class MNYS_API UYSConductorBeatPool : public UYSConductorPermitPool
{
	GENERATED_BODY()

public :
	UYSConductorBeatPool();

	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) override;

	float GetLastAttackStartTime() const { return LastAttackStartTime; }

protected :
	virtual void OnAttackStarted(FYSConductorPermitHolder& Holder, float Now) override;
	virtual void FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded) override;

private :
	int32 AssignCount = 0;
	float LastAttackStartTime = -BIG_NUMBER;
};

/** 견제 공격. 대기 자리에 도착했고 빈틈이 있는 적에게, 주목도 낮은 적부터. */
UCLASS()
class MNYS_API UYSConductorJabPool : public UYSConductorPermitPool
{
	GENERATED_BODY()

public :
	UYSConductorJabPool();

	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) override;

private :
	bool HasOpening(const FYSConductorMember& Member, const FYSConductorFrame& Frame) const;
};
