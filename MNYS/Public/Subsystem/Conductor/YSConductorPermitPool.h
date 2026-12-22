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

	/** 명단에서 빠진 적의 허락을 단계와 상관없이 지운다. 치는 중이면 합 끝으로, 배정만 됐으면 회수로, 회복 중이면 행 없이. */
	void RemoveOwner(const APawn* Owner, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	/** 주인 액터가 이미 사라진 허락을 RemoveOwner 와 같은 길로 지운다. */
	void RemoveVanishedOwners(float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	const FYSConductorPermitHolder* Find(const AActor* Actor) const;
	FYSConductorPermitHolder* FindMutable(const AActor* Actor);
	bool Grants(const AActor* Actor) const;
	bool IsAttacking(const AActor* Actor) const;
	/** 정원을 차지한 허락 수. 기본은 쥔 허락 전부다. */
	virtual int32 CountOccupied() const { return Holders.Num(); }
	const TArray<FYSConductorPermitHolder>& GetHolders() const { return Holders; }
	TArray<FYSConductorPermitHolder>& GetHoldersMutable() { return Holders; }

protected :
	virtual void OnAttackStarted(FYSConductorPermitHolder& Holder, float Now) {}

	/** 기본은 바로 반납한다. */
	virtual void FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	FYSConductorPermitHolder& Grant(const TWeakObjectPtr<APawn>& Owner, float Now);
	void Revoke(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded);
	void RemoveHolderAt(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded);

	/** 주인이 사라진 허락과 지난 회수 기록을 지운다. Update 첫머리에 부른다. */
	void Prune(const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded);
	bool IsCoolingDown(const APawn* Pawn, const FYSConductorFrame& Frame) const;

	/** 이번 틱 프로필의 이 풀 정원. */
	int32 GetCapacity(const FYSConductorFrame& Frame) const;

	/** 정원이 줄었으면 넘친 만큼 배정만 된 허락을 늦게 받은 쪽부터 회수한다. 치는 중인 허락은 둔다. */
	void RevokeExcess(const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded);

	/** 이 허락을 신청했고, 살아 있고, 아직 안 쥐었고, 다른 풀 허락이 없고, 회수 뒤 제외 중이 아닌 적. */
	void CollectRequesters(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<const FYSConductorMember*>& OutCandidates) const;

protected :
	EYSConductorPermit Permit = EYSConductorPermit::Beat;
	TArray<FYSConductorPermitHolder> Holders;
	TMap<TWeakObjectPtr<const APawn>, float> RevokedTimes;
};

/** 공격 박자. 박자를 먼저 신청한 적부터. 배정된 박자는 신청을 거둬도 회수하지 않는다. 정원은 배정됨만 세서, 받은 적이 공격을 켜면 다음 적에게 넘어간다. 회복은 그 적만 다시 받지 못하게 한다. */
UCLASS()
class MNYS_API UYSConductorBeatPool : public UYSConductorPermitPool
{
	GENERATED_BODY()

public :
	UYSConductorBeatPool();

	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) override;

	float GetLastAttackStartTime() const { return LastAttackStartTime; }

	virtual int32 CountOccupied() const override;

protected :
	virtual void OnAttackStarted(FYSConductorPermitHolder& Holder, float Now) override;
	virtual void FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded) override;

private :
	float LastAttackStartTime = -BIG_NUMBER;
};

/** 견제 공격. 빈틈은 몬스터가 판단해 신청한다. 신청한 적에게 주목도 낮은 적부터, 같으면 먼저 신청한 적부터. 신청을 거두면 배정만 된 허락을 회수한다. */
UCLASS()
class MNYS_API UYSConductorJabPool : public UYSConductorPermitPool
{
	GENERATED_BODY()

public :
	UYSConductorJabPool();

	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) override;
};

/** 정원만 센다. 신청한 적에게 먼저 신청한 순으로 준다. 신청을 거두면 배정만 된 허락을 회수한다. 원거리 · 특수 허락. */
UCLASS()
class MNYS_API UYSConductorCapPool : public UYSConductorPermitPool
{
	GENERATED_BODY()

public :
	void Init(EYSConductorPermit InPermit) { Permit = InPermit; }

	virtual void Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded) override;
};
