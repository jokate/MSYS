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

struct FYSConductorSlot
{
	FVector Location = FVector::ZeroVector;
	bool bOpen = false;
	TWeakObjectPtr<APawn> Occupant;
};

struct FYSConductorMember
{
	TWeakObjectPtr<APawn> Pawn;
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	int32 Weight = 1;
	int32 SlotIndex = INDEX_NONE;
	float Attention = 0.f;
	float LastHitTime = -BIG_NUMBER;
	float LastTargetedTime = 0.f;
	// 대기 자리에 도착한 시각. 음수면 기다리는 중이 아니다.
	float ArrivedTime = -1.f;
	// 플레이어가 머묾 거리 안에 들어온 시각. 음수면 밖이다.
	float PlayerInRangeSince = -1.f;
	bool bOnScreen = false;
	FDelegateHandle ActivatedHandle;
	FDelegateHandle EndedHandle;
	FDelegateHandle HpHandle;
	FDelegateHandle HitHandle;

	bool IsWaiting() const { return ArrivedTime >= 0.f; }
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
