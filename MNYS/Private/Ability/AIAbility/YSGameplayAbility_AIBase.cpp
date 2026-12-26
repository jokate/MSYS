// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"

#include "YSAbilitySystemComponent.h"
#include "YSBattleActor.h"
#include "Ability/AIAbility/YSAIAbilityScoreFunction.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "Data/YSConductorTuning.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

bool FYSAIAbilityScore::Passes(float InScore) const
{
	return IsValid(Ability) && bIsActive == false && InScore > Ability->UtilityScoreThreshold;
}

namespace
{
	void SelectIntended(FYSAIAbilitySelection& Selection, const AActor* Owner, const AActor* Target)
	{
		if ( IsValid(Owner) == false || IsValid(Target) == false )
		{
			return;
		}

		const FVector ToTarget = Target->GetActorLocation() - Owner->GetActorLocation();
		const float Height = FMath::Abs(ToTarget.Z);
		const float ContactDistance = Owner->GetSimpleCollisionRadius() + Target->GetSimpleCollisionRadius();
		Selection.TargetDistance = ToTarget.Size2D();

		const float ReadyLead = UYSConductorTuning::Get()->ReadyLead;
		float BestWalk = BIG_NUMBER;

		for ( int32 Index = 0; Index < Selection.Scores.Num(); ++Index )
		{
			const FYSAIAbilityScore& Entry = Selection.Scores[Index];

			if ( Entry.IsIntentCandidate(ReadyLead) == false )
			{
				continue;
			}

			const FYSAIExecuteRange Range = Entry.Ability->GetExecuteRange().AtHeight(Height);

			// 캡슐끼리 막혀 못 들어가는 거리에서만 닿는 높이면 걸어가도 쓸 수 없다.
			if ( Range.Max <= ContactDistance || Range.IsTooNear(Selection.TargetDistance) )
			{
				continue;
			}

			const float Walk = Range.GetWalkDistance(Selection.TargetDistance);
			const FYSAIAbilityScore* Intended = Selection.GetIntended();
			const bool bSameTime = Intended != nullptr && Entry.ReadyIn == Intended->ReadyIn;
			const bool bSooner = Intended != nullptr && Entry.ReadyIn < Intended->ReadyIn;
			const bool bCloser = bSameTime && Walk < BestWalk;
			const bool bSameButBetter = bSameTime && Walk == BestWalk && Entry.IntentScore > Intended->IntentScore;

			if ( Intended == nullptr || bSooner || bCloser || bSameButBetter )
			{
				Selection.IntendedIndex = Index;
				Selection.IntendedRange = Range;
				BestWalk = Walk;
			}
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

	SelectIntended(Selection, ActorInfo->OwnerActor.Get(), TargetingCollections->GetBestTargetActor());
	return Selection;
}

bool UYSGameplayAbility_AIBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsSuppressed(ActorInfo) == false && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UYSGameplayAbility_AIBase::IsSuppressed(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UAbilitySystemComponent* ASC = ActorInfo != nullptr ? ActorInfo->AbilitySystemComponent.Get() : nullptr;

	// 리액션 몽타주가 공격 몽타주를 끊으면 AI 가 같은 프레임에 공격을 다시 걸어 리액션을 덮는다.
	if ( IsValid(ASC) && ASC->HasMatchingGameplayTag(YSTags::AISuppress_HitReact) )
	{
		return true;
	}

	// StateTree 밖(이벤트 트리거)에서 켜는 경로도 죽은 뒤엔 막는다. UYSGameplayAbility_Hit 와 같은 기준이다.
	const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(ActorInfo != nullptr ? ActorInfo->OwnerActor.Get() : nullptr);
	return BattleActor != nullptr && BattleActor->IsDead();
}

float UYSGameplayAbility_AIBase::GetCooldownLeft(const FGameplayAbilitySpecHandle& Handle, const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UYSAbilitySystemComponent* ASC = ActorInfo != nullptr ? Cast<UYSAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;

	if ( IsValid(ASC) == false || IsSuppressed(ActorInfo) || CheckCooldown(Handle, ActorInfo) )
	{
		return BIG_NUMBER;
	}

	if ( CheckCost(Handle, ActorInfo) == false || DoesAbilitySatisfyTagRequirements(*ASC) == false )
	{
		return BIG_NUMBER;
	}

	return ASC->GetNextRechargeEndTime(GetClass()) - ASC->GetWorld()->GetTimeSeconds();
}

FYSAIAbilityScore UYSGameplayAbility_AIBase::EvaluateScore(const FGameplayAbilitySpec& Spec,
	const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingCollections) const
{
	FYSAIAbilityScore Result;
	Result.Ability = this;
	Result.Handle = Spec.Handle;
	Result.bIsActive = Spec.IsActive();
	Result.bCanActivate = CanActivateAbility(Spec.Handle, ActorInfo);
	Result.ReadyIn = Result.bCanActivate ? 0.f : GetCooldownLeft(Spec.Handle, ActorInfo);

	float IntentFactor = 1.f;

	for ( const UYSAIAbilityScoreFunctionBase* Function : UtilityScore )
	{
		if ( IsValid(Function) == false )
		{
			continue;
		}

		const float Value = Function->GetScoreFactor(ActorInfo, TargetingCollections);
		Result.Factors.Emplace(Function, Value);

		if ( Function->IsSolvedByMoving() == false )
		{
			IntentFactor *= Value;
		}

		if ( Function->Use == EYSScoreFactorUse::RequestOnly )
		{
			continue;
		}

		Result.Factor *= Value;
	}

	Result.Score = BaseUtilityScore * Result.Factor;
	Result.IntentScore = BaseUtilityScore * IntentFactor;
	return Result;
}

const FYSAIExecuteRange& UYSGameplayAbility_AIBase::GetExecuteRange() const
{
	if ( ExecuteRange.IsSet() == false )
	{
		ExecuteRange = SampleExecuteRange();
	}

	return ExecuteRange.GetValue();
}

FYSAIExecuteRange UYSGameplayAbility_AIBase::SampleExecuteRange() const
{
	TArray<const UYSAIAbilityScoreFunction_Distance*, TInlineAllocator<2>> Distances;
	float SampleEnd = 0.f;

	for ( const UYSAIAbilityScoreFunctionBase* Function : UtilityScore )
	{
		const UYSAIAbilityScoreFunction_Distance* Distance = Cast<UYSAIAbilityScoreFunction_Distance>(Function);

		if ( IsValid(Distance) == false || Distance->Use == EYSScoreFactorUse::RequestOnly )
		{
			continue;
		}

		Distances.Add(Distance);
		SampleEnd = FMath::Max(SampleEnd, Distance->InputRange.Max);
	}

	if ( Distances.IsEmpty() )
	{
		return FYSAIExecuteRange();
	}

	const auto Passes = [this, &Distances](float Raw)
	{
		float Score = BaseUtilityScore;

		for ( const UYSAIAbilityScoreFunction_Distance* Distance : Distances )
		{
			Score *= Distance->ScoreRawInput(Raw);
		}

		return Score > UtilityScoreThreshold;
	};

	// 범위가 아주 넓으면 간격도 넓힌다. 10cm 로 두면 float 가 더 늘지 않아 끝나지 않는다.
	const float SampleStep = FMath::Max(10.f, SampleEnd / 1000.f);
	FYSAIExecuteRange Range{ BIG_NUMBER, 0.f };

	for ( float Raw = 0.f; Raw < SampleEnd; Raw += SampleStep )
	{
		if ( Passes(Raw) )
		{
			Range.Min = FMath::Min(Range.Min, Raw);
			Range.Max = Raw;
		}
	}

	// 입력은 범위 끝에서 잘린다. 끝에서 통과하면 그 너머도 모두 통과한다.
	if ( Passes(SampleEnd) )
	{
		Range.Min = FMath::Min(Range.Min, SampleEnd);
		Range.Max = BIG_NUMBER;
	}

	return Range;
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

bool UYSGameplayAbility_AIBase::IsAttack() const
{
	const FYSSkillInfo* SkillInfo = GetSkillInfo();

	if ( SkillInfo == nullptr )
	{
		return true;
	}

	return SkillInfo->SkillType == EYSSkillType::Basic || SkillInfo->SkillType == EYSSkillType::Special;
}
