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

struct FYSAIAbilityScore
{
	const UYSGameplayAbility_AIBase* Ability = nullptr;
	FGameplayAbilitySpecHandle Handle;
	TArray<TPair<const UYSAIAbilityScoreFunctionBase*, float>> Factors;
	float Factor = 1.f;
	float Score = 0.f;
	bool bIsActive = false;
	bool bCanActivate = false;

	bool IsCandidate() const { return IsCandidate(Score); }
	bool IsCandidate(float InScore) const;

	/** Permit 허락만 있다고 칠 때의 점수. 실행만 항목을 빼고, Permit 허락 항목은 1 로 친다. */
	float GetRequestScore(EYSConductorPermit Permit) const;
};

struct FYSAIAbilitySelection
{
	TArray<FYSAIAbilityScore> Scores;
	int32 BestIndex = INDEX_NONE;

	// 허락마다 그 허락만 있다고 칠 때 최고점 어빌리티가 그 허락을 요구하면 담긴다.
	TArray<EYSConductorPermit> RequestPermits;

	// RequestPermits 가운데 고른 어빌리티가 「도착 전 신청」을 켠 허락.
	TArray<EYSConductorPermit> EarlyPermits;

	const FYSAIAbilityScore* GetBest() const { return Scores.IsValidIndex(BestIndex) ? &Scores[BestIndex] : nullptr; }
};

UCLASS()
class MNYS_API UYSGameplayAbility_AIBase : public UYSGameplayAbility
{
	GENERATED_BODY()

public :
	// 실행 점수 = 가중치 × 신청만 항목을 뺀 곱. 한 번 돌아 실행 최고점과 신청할 허락을 같이 낸다.
	static FYSAIAbilitySelection SelectAbility(UYSAbilitySystemComponent* ASC);

	FYSAIAbilityScore EvaluateScore(const FGameplayAbilitySpec& Spec, const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingCollections) const;

	virtual void SetupPlayBack(const FGameplayEventData* TriggerEventData) override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	UEnvQuery* GetQueryToReposition() const;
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
