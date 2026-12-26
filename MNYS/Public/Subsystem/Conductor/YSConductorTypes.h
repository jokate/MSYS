// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"

class APawn;
class UAbilitySystemComponent;

/** 진행 중인 공격 하나. 지표 행을 적을 때까지만 산다. */
struct FYSConductorAttack
{
	FGameplayAbilitySpecHandle Handle;
	FString AbilityName;
	float Interval = -1.f;
	bool bHitPlayer = false;
	bool bJustAvoided = false;
	bool bDodged = false;
};

struct FYSConductorMember
{
	TWeakObjectPtr<APawn> Pawn;
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	TOptional<FYSConductorAttack> Attack;
	FDelegateHandle ActivatedHandle;
	FDelegateHandle EndedHandle;
	FDelegateHandle HitHandle;

	static const FYSConductorMember* Find(const TArray<FYSConductorMember>& Members, const AActor* Actor)
	{
		if ( IsValid(Actor) == false )
		{
			return nullptr;
		}

		return Members.FindByPredicate([Actor](const FYSConductorMember& Member) { return Member.Pawn.Get() == Actor; });
	}
};
