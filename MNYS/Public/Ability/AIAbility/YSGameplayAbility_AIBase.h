// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Ability/YSGameplayAbility.h"
#include "General/YSEnum.h"
#include "YSGameplayAbility_AIBase.generated.h"

class UEnvQuery;
class UYSAbilitySystemComponent;
class UYSAIAbilityScoreFunctionBase;
class UYSGameplayAbility_AIBase;
struct FYSTargetingActorCollections;

/** 거리 항목이 통과하는 직선 거리 구간(cm). 거리 항목이 없으면 어디서나 쓸 수 있다. */
struct FYSAIExecuteRange
{
	float Min = 0.f;
	float Max = BIG_NUMBER;

	bool IsTooNear(float Distance) const { return Distance < Min; }
	float GetWalkDistance(float Distance) const { return FMath::Max(Distance - Max, 0.f); }

	/** 높이가 Height 만큼 다른 타겟에게 쓸 수 있는 수평 거리 구간. 제자리에 서도 안 닿는 높이면 비어 있다. */
	FYSAIExecuteRange AtHeight(float Height) const
	{
		if ( Height > Max )
		{
			return FYSAIExecuteRange{ BIG_NUMBER, 0.f };
		}

		return FYSAIExecuteRange{ FMath::Sqrt(FMath::Max(Min * Min - Height * Height, 0.f)), FMath::Sqrt(Max * Max - Height * Height) };
	}

	/** 최대 거리보다 Margin 안쪽. 구간이 좁으면 가운데까지만 들어간다. */
	float GetApproachRadius(float Margin) const { return FMath::Max(Max - Margin, (Min + Max) * 0.5f); }
};

struct FYSAIAbilityScore
{
	const UYSGameplayAbility_AIBase* Ability = nullptr;
	FGameplayAbilitySpecHandle Handle;
	TArray<TPair<const UYSAIAbilityScoreFunctionBase*, float>> Factors;
	float Factor = 1.f;
	float Score = 0.f;

	// 움직이면 풀리는 항목을 뺀 점수. 나머지는 「보는 때」와 상관없이 곱한다. 걸어서 못 푸는 조건까지 빼면 다가간 뒤 멈춰 선다.
	float IntentScore = 0.f;
	bool bIsActive = false;
	bool bCanActivate = false;

	// 몇 초 뒤에 쓸 수 있나. 지금 쓸 수 있으면 0, 쿨다운 말고 다른 이유로 막혔으면 BIG_NUMBER.
	float ReadyIn = BIG_NUMBER;

	/** 지금 쓸 스킬 후보. */
	bool IsCandidate() const { return bCanActivate && Passes(Score); }

	/** 다가가며 노릴 스킬 후보. 쿨다운이 ReadyLead 초 안에 끝나는 스킬도 든다. */
	bool IsIntentCandidate(float ReadyLead) const { return ReadyIn <= ReadyLead && Passes(IntentScore); }

private :
	bool Passes(float InScore) const;
};

struct FYSAIAbilitySelection
{
	TArray<FYSAIAbilityScore> Scores;
	int32 BestIndex = INDEX_NONE;

	// 곧 쓸 수 있고 너무 가깝지 않은 스킬 가운데 먼저 준비되는 것. 같으면 덜 걸어도 되는 것.
	int32 IntendedIndex = INDEX_NONE;

	// 노리는 스킬을 지금 높이 차에서 쓸 수 있는 수평 거리 구간.
	FYSAIExecuteRange IntendedRange;

	// 타겟까지 수평 거리. 타겟이 없으면 노리는 스킬도 없다.
	float TargetDistance = 0.f;

	const FYSAIAbilityScore* GetBest() const { return Scores.IsValidIndex(BestIndex) ? &Scores[BestIndex] : nullptr; }
	const FYSAIAbilityScore* GetIntended() const { return Scores.IsValidIndex(IntendedIndex) ? &Scores[IntendedIndex] : nullptr; }
};

UCLASS()
class MNYS_API UYSGameplayAbility_AIBase : public UYSGameplayAbility
{
	GENERATED_BODY()

public :
	// 한 번 돌아 지금 쓸 스킬과 노리는 스킬을 같이 낸다.
	static FYSAIAbilitySelection SelectAbility(UYSAbilitySystemComponent* ASC);

	FYSAIAbilityScore EvaluateScore(const FGameplayAbilitySpec& Spec, const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingCollections) const;

	/** 거리 항목의 곡선에서 뽑은 사거리. 인스턴스마다 처음 한 번만 뽑는다. */
	const FYSAIExecuteRange& GetExecuteRange() const;

	virtual void SetupPlayBack(const FGameplayEventData* TriggerEventData) override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	UEnvQuery* GetQueryToReposition() const;

	/** 스킬 행의 종류가 기본이나 특수면 공격이다. 행이 없어도 공격으로 본다. */
	bool IsAttack() const;

private :
	FYSAIExecuteRange SampleExecuteRange() const;

	/** 피격 리액션 중이거나 죽었으면 true. */
	bool IsSuppressed(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** 쿨다운 때문에만 막혔으면 남은 초, 다른 이유로 막혔으면 BIG_NUMBER. 지금 못 쓰는 스킬에만 부른다. */
	float GetCooldownLeft(const FGameplayAbilitySpecHandle& Handle, const FGameplayAbilityActorInfo* ActorInfo) const;

	mutable TOptional<FYSAIExecuteRange> ExecuteRange;

public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Instanced, Category = "YS | Condition", meta = (DisplayName = "AI용 Utility Score"))
	TArray<TObjectPtr<UYSAIAbilityScoreFunctionBase>> UtilityScore;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Condition", meta = (DisplayName = "AI용 Utility Score Weight"))
	float BaseUtilityScore = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Condition", meta = (DisplayName = "AI용 Utility Score Threshold"))
	float UtilityScoreThreshold = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | EQS", meta = (DisplayName = "EQS Query"))
	TSoftObjectPtr<UEnvQuery> QueryToReposition;
};
