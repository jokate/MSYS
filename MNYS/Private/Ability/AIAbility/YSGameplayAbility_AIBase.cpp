// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"

#include "YSAbilitySystemComponent.h"
#include "YSBattleActor.h"
#include "Ability/AIAbility/YSAIAbilityScoreFunction.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

bool FYSAIAbilityScore::IsCandidate(float InScore) const
{
	return IsValid(Ability) && bIsActive == false && bCanActivate && InScore > Ability->UtilityScoreThreshold;
}

float FYSAIAbilityScore::GetRequestScore(EYSConductorPermit Permit) const
{
	if ( IsValid(Ability) == false )
	{
		return 0.f;
	}

	float Product = 1.f;

	for ( const TPair<const UYSAIAbilityScoreFunctionBase*, float>& Entry : Factors )
	{
		const UYSAIAbilityScoreFunction_ConductorPermit* PermitFunction = Cast<UYSAIAbilityScoreFunction_ConductorPermit>(Entry.Key);

		if ( PermitFunction != nullptr )
		{
			Product *= PermitFunction->Permit == Permit ? 1.f : Entry.Value;
			continue;
		}

		if ( Entry.Key->GetEffectiveUse() == EYSScoreFactorUse::ExecuteOnly )
		{
			continue;
		}

		Product *= Entry.Value;
	}

	return Ability->BaseUtilityScore * Product;
}

namespace
{
	void CollectRequestPermits(FYSAIAbilitySelection& Selection)
	{
		TArray<EYSConductorPermit, TInlineAllocator<4>> Permits;

		for ( const FYSAIAbilityScore& Entry : Selection.Scores )
		{
			for ( const TPair<const UYSAIAbilityScoreFunctionBase*, float>& Factor : Entry.Factors )
			{
				if ( const UYSAIAbilityScoreFunction_ConductorPermit* PermitFunction = Cast<UYSAIAbilityScoreFunction_ConductorPermit>(Factor.Key) )
				{
					Permits.AddUnique(PermitFunction->Permit);
				}
			}
		}

		for ( const EYSConductorPermit Permit : Permits )
		{
			const FYSAIAbilityScore* Best = nullptr;
			float BestScore = 0.f;

			// 동률이면 데이터 애셋 앞쪽이 남는다. 실행 최고점과 같은 규칙이다.
			for ( const FYSAIAbilityScore& Entry : Selection.Scores )
			{
				const float RequestScore = Entry.GetRequestScore(Permit);

				if ( Entry.IsCandidate(RequestScore) && (Best == nullptr || RequestScore > BestScore) )
				{
					Best = &Entry;
					BestScore = RequestScore;
				}
			}

			if ( Best == nullptr || UYSAIAbilityScoreFunction_ConductorPermit::IsRequiredBy(Best->Ability, Permit) == false )
			{
				continue;
			}

			Selection.RequestPermits.Add(Permit);
		}
	}
}

FYSAIAbilitySelection UYSGameplayAbility_AIBase::SelectAbility(UYSAbilitySystemComponent* ASC)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(YSAI_SelectAbility);

	FYSAIAbilitySelection Selection;

	if ( IsValid(ASC) == false )
	{
		return Selection;
	}

	const UYSAbilityDataAsset* AbilityDataAsset = UYSAbilityDataAsset::GetDataAssetFromAbilitySystemComponent(ASC);
	const FGameplayAbilityActorInfo* ActorInfo = ASC->AbilityActorInfo.Get();

	if ( IsValid(AbilityDataAsset) == false || ActorInfo == nullptr )
	{
		return Selection;
	}

	const TSharedPtr<FYSTargetingActorCollections> TargetingCollections = UYSAIPerceptionComponent::GetTargetingCollection(ActorInfo->OwnerActor.Get());

	if ( TargetingCollections.IsValid() == false )
	{
		return Selection;
	}

	for ( const FYSGrantedAbilityData& GrantedAbilityData : AbilityDataAsset->GetAllAbilities() )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromClass(GrantedAbilityData.AbilityClass);

		if ( AbilitySpec == nullptr )
		{
			continue;
		}

		// NonInstanced 어빌리티는 인스턴스가 없으므로 CDO로 폴백
		const UGameplayAbility* AbilityObject = AbilitySpec->GetPrimaryInstance();
		if ( IsValid(AbilityObject) == false )
		{
			AbilityObject = AbilitySpec->Ability;
		}

		const UYSGameplayAbility_AIBase* AIAbility = Cast<UYSGameplayAbility_AIBase>(AbilityObject);

		if ( IsValid(AIAbility) == false )
		{
			continue;
		}

		const int32 Index = Selection.Scores.Add(AIAbility->EvaluateScore(*AbilitySpec, ActorInfo, TargetingCollections.Get()));
		const FYSAIAbilityScore& Entry = Selection.Scores[Index];

		// 동률이면 데이터 애셋 앞쪽이 남는다.
		const FYSAIAbilityScore* Best = Selection.GetBest();
		if ( Entry.IsCandidate() && (Best == nullptr || Entry.Score > Best->Score) )
		{
			Selection.BestIndex = Index;
		}
	}

	CollectRequestPermits(Selection);
	return Selection;
}

bool UYSGameplayAbility_AIBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo != nullptr ? ActorInfo->AbilitySystemComponent.Get() : nullptr;

	// 리액션 몽타주가 공격 몽타주를 끊으면 AI 가 같은 프레임에 공격을 다시 걸어 리액션을 덮는다.
	if ( IsValid(ASC) && ASC->HasMatchingGameplayTag(YSTags::AISuppress_HitReact) )
	{
		return false;
	}

	// StateTree 밖(이벤트 트리거 · 지휘자)에서 켜는 경로도 죽은 뒤엔 막는다. UYSGameplayAbility_Hit 와 같은 기준이다.
	if ( const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(ActorInfo != nullptr ? ActorInfo->OwnerActor.Get() : nullptr) )
	{
		if ( BattleActor->IsDead() )
		{
			return false;
		}
	}

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

FYSAIAbilityScore UYSGameplayAbility_AIBase::EvaluateScore(const FGameplayAbilitySpec& Spec,
	const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingCollections) const
{
	FYSAIAbilityScore Result;
	Result.Ability = this;
	Result.Handle = Spec.Handle;
	Result.bIsActive = Spec.IsActive();
	Result.bCanActivate = CanActivateAbility(Spec.Handle, ActorInfo);

	for ( const UYSAIAbilityScoreFunctionBase* Function : UtilityScore )
	{
		if ( IsValid(Function) == false )
		{
			continue;
		}

		const float Value = Function->GetScoreFactor(ActorInfo, TargetingCollections);
		Result.Factors.Emplace(Function, Value);

		// 신청만 항목도 값은 구해 둔다. 신청 점수가 Factors 에서 다시 곱한다.
		if ( Function->GetEffectiveUse() == EYSScoreFactorUse::RequestOnly )
		{
			continue;
		}

		Result.Factor *= Value;
	}

	Result.Score = BaseUtilityScore * Result.Factor;
	return Result;
}

void UYSGameplayAbility_AIBase::SetupPlayBack(const FGameplayEventData* TriggerEventData)
{
	const TSharedPtr<FYSTargetingActorCollections> TargetingCollections = UYSAIPerceptionComponent::GetTargetingCollection(GetOwningActorFromActorInfo());

	if ( TargetingCollections.IsValid() == false )
	{
		return;
	}

	// 노드는 Super 가 그래프에서 고른다. 재생이 Super 안에서 시작되므로 타겟을 먼저 넣는다.
	PlaybackContext->Target = TargetingCollections->GetBestTargetActor();

	Super::SetupPlayBack(TriggerEventData);
}

UEnvQuery* UYSGameplayAbility_AIBase::GetQueryToReposition() const
{
	// IsValid() 는 이미 로드된 경우만 참이라, 비었는지는 IsNull() 로 본다.
	if ( QueryToReposition.IsNull() )
	{
		return nullptr;
	}

	return QueryToReposition.LoadSynchronous();
}
