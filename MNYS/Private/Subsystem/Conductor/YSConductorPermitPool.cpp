// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/Conductor/YSConductorPermitPool.h"

#include "YSBattleActor.h"
#include "Ability/AIAbility/YSAIAbilityScoreFunction.h"
#include "Abilities/GameplayAbility.h"
#include "Data/YSConductorTuning.h"

namespace
{
	bool IsAlive(const APawn* Pawn)
	{
		const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Pawn);
		return IsValid(Pawn) && (BattleActor == nullptr || BattleActor->GetHpRatio() > 0.f);
	}

	const FYSConductorMember* FindMember(const TArray<FYSConductorMember>& Members, const AActor* Actor)
	{
		if ( IsValid(Actor) == false )
		{
			return nullptr;
		}

		return Members.FindByPredicate([Actor](const FYSConductorMember& Member) { return Member.Pawn.Get() == Actor; });
	}
}

void UYSConductorPermitPool::TryStartAttack(const APawn* Owner, const UGameplayAbility* Ability, float Now)
{
	FYSConductorPermitHolder* Holder = FindMutable(Owner);

	if ( Holder == nullptr || Holder->Phase != EYSPermitPhase::Assigned || IsValid(Ability) == false )
	{
		return;
	}

	if ( UYSAIAbilityScoreFunction_ConductorPermit::IsRequiredBy(Ability, Permit) == false )
	{
		return;
	}

	Holder->Phase = EYSPermitPhase::Attacking;
	Holder->PhaseTime = Now;
	Holder->Ability = Ability->GetCurrentAbilitySpecHandle();
	OnAttackStarted(*Holder, Now);
}

void UYSConductorPermitPool::TryFinishAttack(const APawn* Owner, FGameplayAbilitySpecHandle Handle, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	const int32 Index = Holders.IndexOfByPredicate([Owner, &Handle](const FYSConductorPermitHolder& Holder)
	{
		return Holder.Owner.Get() == Owner && Holder.Phase == EYSPermitPhase::Attacking && Holder.Ability == Handle;
	});

	if ( IsValid(Owner) == false || Index == INDEX_NONE )
	{
		return;
	}

	FinishAttack(Index, Now, OutEnded);
}

void UYSConductorPermitPool::RemoveOwner(const APawn* Owner, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		const FYSConductorPermitHolder& Holder = Holders[Index];

		if ( Holder.Owner.Get() != Owner || Holder.Phase == EYSPermitPhase::Recovering )
		{
			continue;
		}

		if ( Holder.Phase == EYSPermitPhase::Attacking )
		{
			FinishAttack(Index, Now, OutEnded);
			continue;
		}

		Revoke(Index, OutEnded);
	}
}

const FYSConductorPermitHolder* UYSConductorPermitPool::Find(const AActor* Actor) const
{
	if ( IsValid(Actor) == false )
	{
		return nullptr;
	}

	return Holders.FindByPredicate([Actor](const FYSConductorPermitHolder& Holder) { return Holder.Owner.Get() == Actor; });
}

FYSConductorPermitHolder* UYSConductorPermitPool::FindMutable(const AActor* Actor)
{
	return const_cast<FYSConductorPermitHolder*>(Find(Actor));
}

bool UYSConductorPermitPool::Grants(const AActor* Actor) const
{
	const FYSConductorPermitHolder* Holder = Find(Actor);
	return Holder != nullptr && Holder->GrantsPermit();
}

bool UYSConductorPermitPool::IsAttacking(const AActor* Actor) const
{
	const FYSConductorPermitHolder* Holder = Find(Actor);
	return Holder != nullptr && Holder->Phase == EYSPermitPhase::Attacking;
}

void UYSConductorPermitPool::FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	OutEnded.Add(Holders[Index]);
	Holders.RemoveAt(Index);
}

FYSConductorPermitHolder& UYSConductorPermitPool::Grant(const TWeakObjectPtr<APawn>& Owner, float Now)
{
	FYSConductorPermitHolder& Holder = Holders.AddDefaulted_GetRef();
	Holder.Owner = Owner;
	Holder.PhaseTime = Now;
	return Holder;
}

void UYSConductorPermitPool::Revoke(int32 Index, TArray<FYSConductorPermitHolder>& OutEnded)
{
	OutEnded.Add(Holders[Index]);
	Holders.RemoveAt(Index);
}

UYSConductorBeatPool::UYSConductorBeatPool()
{
	Permit = EYSConductorPermit::Beat;
}

void UYSConductorBeatPool::Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded)
{
	const UYSConductorTuning* Tuning = Frame.Tuning;

	if ( Tuning == nullptr )
	{
		return;
	}

	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		const FYSConductorPermitHolder& Holder = Holders[Index];
		const FYSConductorMember* Member = FindMember(Members, Holder.Owner.Get());

		if ( Holder.Phase == EYSPermitPhase::Recovering && Frame.Now - Holder.PhaseTime >= Tuning->RecoveryInterval )
		{
			Holders.RemoveAt(Index);
			continue;
		}

		const bool bRevoke = Member == nullptr || Member->bOnScreen == false || Frame.Now - Holder.PhaseTime > Tuning->PermitRevokeTime;

		if ( Holder.Phase == EYSPermitPhase::Assigned && bRevoke )
		{
			Revoke(Index, OutEnded);
		}
	}

	const int32 Capacity = Tuning->GetPoolCapacity(Permit);

	while ( Holders.Num() < Capacity )
	{
		TArray<const FYSConductorMember*> Candidates;

		for ( const FYSConductorMember& Member : Members )
		{
			const APawn* Pawn = Member.Pawn.Get();

			if ( Member.bOnScreen == false || Member.SlotIndex == INDEX_NONE || IsAlive(Pawn) == false )
			{
				continue;
			}

			if ( Grants(Pawn) || Excluded.Contains(Pawn) )
			{
				continue;
			}

			Candidates.Add(&Member);
		}

		if ( Candidates.Num() == 0 )
		{
			return;
		}

		Candidates.Sort([](const FYSConductorMember& A, const FYSConductorMember& B) { return A.Attention > B.Attention; });

		++AssignCount;

		const bool bInterrupt = Tuning->InterruptBeatEvery > 0 && AssignCount % Tuning->InterruptBeatEvery == 0 && Candidates.Num() >= 2;
		FYSConductorPermitHolder& Holder = Grant(Candidates[bInterrupt ? 1 : 0]->Pawn, Frame.Now);
		Holder.bInterrupt = bInterrupt;
	}
}

void UYSConductorBeatPool::OnAttackStarted(FYSConductorPermitHolder& Holder, float Now)
{
	Holder.BeatInterval = LastAttackStartTime > -BIG_NUMBER ? Now - LastAttackStartTime : -1.f;
	LastAttackStartTime = Now;
}

void UYSConductorBeatPool::FinishAttack(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	FYSConductorPermitHolder& Holder = Holders[Index];
	OutEnded.Add(Holder);
	Holder.Phase = EYSPermitPhase::Recovering;
	Holder.PhaseTime = Now;
}

UYSConductorJabPool::UYSConductorJabPool()
{
	Permit = EYSConductorPermit::Jab;
}

void UYSConductorJabPool::Update(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded)
{
	const UYSConductorTuning* Tuning = Frame.Tuning;

	if ( Tuning == nullptr )
	{
		return;
	}

	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		const FYSConductorPermitHolder& Holder = Holders[Index];
		const FYSConductorMember* Member = FindMember(Members, Holder.Owner.Get());

		if ( Holder.Phase != EYSPermitPhase::Assigned )
		{
			continue;
		}

		const bool bRevoke = Tuning->bJabEnabled == false || Member == nullptr || Member->IsWaiting() == false
			|| Frame.Now - Holder.PhaseTime > Tuning->PermitRevokeTime;

		if ( bRevoke )
		{
			Revoke(Index, OutEnded);
		}
	}

	if ( Tuning->bJabEnabled == false || Frame.Now - Frame.LastBeatAttackStartTime < Tuning->JabBlockAfterBeatStart )
	{
		return;
	}

	TArray<const FYSConductorMember*> Candidates;

	for ( const FYSConductorMember& Member : Members )
	{
		const APawn* Pawn = Member.Pawn.Get();

		if ( Member.IsWaiting() == false || IsAlive(Pawn) == false )
		{
			continue;
		}

		if ( Excluded.Contains(Pawn) || Find(Pawn) != nullptr )
		{
			continue;
		}

		if ( HasOpening(Member, Frame) )
		{
			Candidates.Add(&Member);
		}
	}

	// 빈틈은 플레이어가 그 적을 안 볼 때 생긴다. 덜 보이는 적이 먼저 찌른다.
	Candidates.Sort([](const FYSConductorMember& A, const FYSConductorMember& B) { return A.Attention < B.Attention; });

	const int32 Capacity = Tuning->GetPoolCapacity(Permit);

	for ( const FYSConductorMember* Candidate : Candidates )
	{
		if ( Holders.Num() >= Capacity )
		{
			return;
		}

		Grant(Candidate->Pawn, Frame.Now);
	}
}

bool UYSConductorJabPool::HasOpening(const FYSConductorMember& Member, const FYSConductorFrame& Frame) const
{
	const FYSConductorOpening& Opening = Frame.Tuning->Opening;
	const APawn* Player = Frame.Player;
	const APawn* Pawn = Member.Pawn.Get();

	if ( IsValid(Player) == false || IsValid(Pawn) == false )
	{
		return false;
	}

	if ( Opening.BackTurnAngle > 0.f )
	{
		const FVector ToEnemy = (Pawn->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		const FVector Forward = Player->GetActorForwardVector().GetSafeNormal2D();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, ToEnemy), -1.f, 1.f)));

		if ( Angle >= Opening.BackTurnAngle )
		{
			return true;
		}
	}

	if ( Opening.LingerTime > 0.f && Member.PlayerInRangeSince >= 0.f && Frame.Now - Member.PlayerInRangeSince >= Opening.LingerTime )
	{
		return true;
	}

	const AActor* Target = Frame.CurrentTarget;
	return Opening.OtherFightTime > 0.f && IsValid(Target) && Target != Pawn && Frame.Now - Member.LastTargetedTime >= Opening.OtherFightTime;
}
