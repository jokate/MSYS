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
	// 몬스터의 「허락 신청」 태스크가 보낸 신청과 그 종류를 처음 신청한 시각. 풀은 이 안에서만 발급한다.
	TMap<EYSConductorPermit, float> Requests;
	// 판단 흐름이 대기 점에 닿았는지. 대기 점이 없는 흐름은 바꾸지 않으므로 늘 도착으로 본다.
	bool bArrived = true;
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
	float BeatInterval = -1.f;
	bool bHitPlayer = false;
	bool bJustAvoided = false;
	bool bDodged = false;

	bool GrantsPermit() const { return Phase != EYSPermitPhase::Recovering; }
};

/** 전투 지휘자가 한 틱에 부품들에게 넘기는 값. */
struct FYSConductorFrame
{
	const UYSConductorTuning* Tuning = nullptr;
	const APlayerController* Controller = nullptr;
	const AActor* CurrentTarget = nullptr;
	const AActor* LockedTarget = nullptr;
	float Now = 0.f;
	float DeltaTime = 0.f;
	float LastBeatAttackStartTime = -BIG_NUMBER;
	EYSConductorProfile Profile = EYSConductorProfile::Surround;
};
