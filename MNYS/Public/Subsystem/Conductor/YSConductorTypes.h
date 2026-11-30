// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "General/YSEnum.h"

class APawn;
class APlayerController;
class UAbilitySystemComponent;
class UYSConductorTuning;

enum class EYSPermitPhase : uint8
{
	Assigned,
	Attacking,
	Recovering,
};

struct FYSConductorMember
{
	TWeakObjectPtr<APawn> Pawn;
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	float Attention = 0.f;
	float LastHitTime = -BIG_NUMBER;
	float LastTargetedTime = 0.f;
	// 몬스터가 EQS 로 골라 알린 대기 점. 동료의 질의가 이 점을 피한다.
	TOptional<FVector> ClaimedWaitPoint;
	// 몬스터의 대기 태스크가 보낸 신청. 풀은 이 안에서만 발급한다.
	TArray<EYSConductorPermit> Requests;
	// 플레이어가 머묾 거리 안에 들어온 시각. 음수면 밖이다.
	float PlayerInRangeSince = -1.f;
	bool bOnScreen = false;
	FDelegateHandle ActivatedHandle;
	FDelegateHandle EndedHandle;
	FDelegateHandle HpHandle;
	FDelegateHandle HitHandle;

	bool HasRequested(EYSConductorPermit Permit) const { return Requests.Contains(Permit); }

	static const FYSConductorMember* Find(const TArray<FYSConductorMember>& Members, const AActor* Actor)
	{
		if ( IsValid(Actor) == false )
		{
			return nullptr;
		}

		return Members.FindByPredicate([Actor](const FYSConductorMember& Member) { return Member.Pawn.Get() == Actor; });
	}
};

struct FYSConductorPermitHolder
{
	TWeakObjectPtr<APawn> Owner;
	EYSPermitPhase Phase = EYSPermitPhase::Assigned;
	float PhaseTime = 0.f;
	FGameplayAbilitySpecHandle Ability;
	bool bInterrupt = false;
	float BeatInterval = -1.f;
	bool bHitPlayer = false;
	bool bJustAvoided = false;
	bool bDodged = false;
	TOptional<EYSTargetChangeReason> TargetSwitch;

	bool GrantsPermit() const { return Phase != EYSPermitPhase::Recovering; }
};

/** 전투 지휘자가 한 틱에 부품들에게 넘기는 값. */
struct FYSConductorFrame
{
	const UYSConductorTuning* Tuning = nullptr;
	const APlayerController* Controller = nullptr;
	const APawn* Player = nullptr;
	const AActor* CurrentTarget = nullptr;
	const AActor* LockedTarget = nullptr;
	float Now = 0.f;
	float DeltaTime = 0.f;
	float LastBeatAttackStartTime = -BIG_NUMBER;
};
