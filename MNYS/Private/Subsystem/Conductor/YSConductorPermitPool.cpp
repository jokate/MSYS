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
	if ( IsValid(Owner) == false )
	{
		return;
	}

	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		if ( Holders[Index].Owner.Get() == Owner )
		{
			RemoveHolderAt(Index, Now, OutEnded);
		}
	}
}

void UYSConductorPermitPool::RemoveVanishedOwners(float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		if ( Holders[Index].Owner.IsValid() == false )
		{
			RemoveHolderAt(Index, Now, OutEnded);
		}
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

void UYSConductorPermitPool::Revoke(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	if ( const APawn* Owner = Holders[Index].Owner.Get() )
	{
		RevokedTimes.Add(Owner, Now);
	}

	OutEnded.Add(Holders[Index]);
	Holders.RemoveAt(Index);
}

void UYSConductorPermitPool::RemoveHolderAt(int32 Index, float Now, TArray<FYSConductorPermitHolder>& OutEnded)
{
	const EYSPermitPhase Phase = Holders[Index].Phase;

	if ( Phase == EYSPermitPhase::Assigned )
	{
		Revoke(Index, Now, OutEnded);
		return;
	}

	// 회복 중인 허락은 합 끝 행을 이미 냈다.
	if ( Phase == EYSPermitPhase::Attacking )
	{
		OutEnded.Add(Holders[Index]);
	}

	Holders.RemoveAt(Index);
}

void UYSConductorPermitPool::Prune(const FYSConductorFrame& Frame, TArray<FYSConductorPermitHolder>& OutEnded)
{
	RemoveVanishedOwners(Frame.Now, OutEnded);

	for ( auto It = RevokedTimes.CreateIterator(); It; ++It )
	{
		if ( It.Key().IsValid() == false || Frame.Now - It.Value() >= Frame.Tuning->PermitRevokeCooldown )
		{
			It.RemoveCurrent();
		}
	}
}

bool UYSConductorPermitPool::IsCoolingDown(const APawn* Pawn, const FYSConductorFrame& Frame) const
{
	const float* RevokedTime = RevokedTimes.Find(Pawn);
	return RevokedTime != nullptr && Frame.Now - *RevokedTime < Frame.Tuning->PermitRevokeCooldown;
}

void UYSConductorPermitPool::CollectRequesters(const TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Excluded, const FYSConductorFrame& Frame, TArray<const FYSConductorMember*>& OutCandidates) const
{
	for ( const FYSConductorMember& Member : Members )
	{
		const APawn* Pawn = Member.Pawn.Get();

		if ( Member.HasRequested(Permit) == false || IsAlive(Pawn) == false )
		{
			continue;
		}

		if ( Find(Pawn) != nullptr || Excluded.Contains(Pawn) || IsCoolingDown(Pawn, Frame) )
		{
			continue;
		}

		OutCandidates.Add(&Member);
	}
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

	Prune(Frame, OutEnded);

	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		const FYSConductorPermitHolder& Holder = Holders[Index];
		const FYSConductorMember* Member = FYSConductorMember::Find(Members, Holder.Owner.Get());

		if ( Holder.Phase == EYSPermitPhase::Recovering && Frame.Now - Holder.PhaseTime >= Tuning->RecoveryInterval )
		{
			Holders.RemoveAt(Index);
			continue;
		}

		const bool bRevoke = Member == nullptr || Member->bOnScreen == false || Frame.Now - Holder.PhaseTime > Tuning->PermitRevokeTime;

		if ( Holder.Phase == EYSPermitPhase::Assigned && bRevoke )
		{
			Revoke(Index, Frame.Now, OutEnded);
		}
	}

	const int32 Capacity = Tuning->GetPoolCapacity(Permit);

	while ( Holders.Num() < Capacity )
	{
		TArray<const FYSConductorMember*> Candidates;
		CollectRequesters(Members, Excluded, Frame, Candidates);
		Candidates.RemoveAll([](const FYSConductorMember* Member) { return Member->bOnScreen == false; });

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

	Prune(Frame, OutEnded);

	for ( int32 Index = Holders.Num() - 1; Index >= 0; --Index )
	{
		const FYSConductorPermitHolder& Holder = Holders[Index];
		const FYSConductorMember* Member = FYSConductorMember::Find(Members, Holder.Owner.Get());

		if ( Holder.Phase != EYSPermitPhase::Assigned )
		{
			continue;
		}

		const bool bRevoke = Tuning->bJabEnabled == false || Member == nullptr || Member->HasRequested(Permit) == false
			|| Frame.Now - Holder.PhaseTime > Tuning->PermitRevokeTime;

		if ( bRevoke )
		{
			Revoke(Index, Frame.Now, OutEnded);
		}
	}

	if ( Tuning->bJabEnabled == false || Frame.Now - Frame.LastBeatAttackStartTime < Tuning->JabBlockAfterBeatStart )
	{
		return;
	}

	TArray<const FYSConductorMember*> Candidates;
	CollectRequesters(Members, Excluded, Frame, Candidates);
	Candidates.RemoveAll([this, &Frame](const FYSConductorMember* Member) { return HasOpening(*Member, Frame) == false; });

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
