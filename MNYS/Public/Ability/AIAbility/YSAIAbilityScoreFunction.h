// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "General/YSEnum.h"
#include "UObject/Object.h"
#include "YSAIAbilityScoreFunction.generated.h"

struct FYSTargetingActorCollections;
struct FGameplayAbilityActorInfo;
class UGameplayEffect;
/** 어빌리티 유틸리티 스코어의 팩터 하나. GetInputValue() 로 "측정"만 하고 점수 매핑은 InputRange 정규화 + ResponseCurve 가 맡는다. false 면 팩터 0 = 거부권(veto)으로 어빌리티 전체가 탈락. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class MNYS_API UYSAIAbilityScoreFunctionBase : public UObject
{
	GENERATED_BODY()

public :
	float GetScoreFactor(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections) const;

	float ProcessIAUSFunction(float NormalizedInput) const;

	/** 측정값 하나를 InputRange 로 정규화해 곡선에 넣은 값. */
	float ScoreRawInput(float RawInput) const;

	/** 몸을 옮기거나 돌리면 풀리는 조건인가. 노리는 스킬을 고를 때는 이 항목을 빼고 본다. */
	virtual bool IsSolvedByMoving() const { return false; }

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
	{
		OutRawInput = InputRange.Max;
		return true;
	}
	
private : 

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "입력 범위 (이 구간을 0~1로 정규화)"))
	FFloatInterval InputRange = FFloatInterval(0.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI")
	EYSIAUSType IAUSType = EYSIAUSType::LinearQuadratic;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI")
	float Slope = 1.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI")
	int32 Exponential = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (ClampMax = 1.f, ClampMin = -1.f))
	float VerticalShift = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (ClampMax = 1.f, ClampMin = -1.f))
	float HorizontalShift = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "보는 때"))
	EYSScoreFactorUse Use = EYSScoreFactorUse::Both;
};

UCLASS(DisplayName = "거리 대조")
class MNYS_API UYSAIAbilityScoreFunction_Distance : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

public :
	virtual bool IsSolvedByMoving() const override { return true; }

protected:
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;
};


UCLASS(DisplayName = "Hp 대조")
class MNYS_API UYSAIAbilityScoreFunction_Hp : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected : 
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;
	
public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI")
	EYSScoreObjectType Subject = EYSScoreObjectType::Owner;
};

/** 기준 액터 정면과 상대 방향 사이 각(0~180도). 나: 내 정면에서 본 타겟. 타겟: 타겟 정면에서 본 나. */
UCLASS(DisplayName = "각도 대조")
class MNYS_API UYSAIAbilityScoreFunction_Angle : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

public :
	UYSAIAbilityScoreFunction_Angle();

	virtual bool IsSolvedByMoving() const override { return Subject == EYSScoreObjectType::Owner; }

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "기준"))
	EYSScoreObjectType Subject = EYSScoreObjectType::Owner;
};

/** 자식 항목 점수 가운데 가장 큰 값. 자식의 「보는 때」는 보지 않는다. */
UCLASS(DisplayName = "묶음 (가장 큰 값)")
class MNYS_API UYSAIAbilityScoreFunction_MaxOf : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "자식"))
	TArray<TObjectPtr<UYSAIAbilityScoreFunctionBase>> Children;
};

/** 플레이어 정면과 「플레이어 → 나」 사이 각이 문턱 이상이면 1. */
UCLASS(DisplayName = "빈틈 — 등 돌림")
class MNYS_API UYSAIAbilityScoreFunction_BackTurn : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	// 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "등 돌림 각 (도)", ClampMin = "0", ClampMax = "180"))
	float BackTurnAngle = 120.f;
};

/** 플레이어가 머묾 거리 안에 머문 시간이 문턱 이상이면 1. 거리는 퍼셉션 컴포넌트 값이다. */
UCLASS(DisplayName = "빈틈 — 머묾")
class MNYS_API UYSAIAbilityScoreFunction_Linger : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	// 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "머문 시간 (초)", ClampMin = "0"))
	float LingerTime = 3.f;
};

/** 플레이어에게 상대받지도 맞지도 않은 시간이 문턱 이상이면 1. */
UCLASS(DisplayName = "빈틈 — 방치")
class MNYS_API UYSAIAbilityScoreFunction_OtherFight : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	// 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "방치 시간 (초)", ClampMin = "0"))
	float OtherFightTime = 4.f;
};

/** 반경 안에 지정한 GE 가 안 걸린 아군이 있으면 1, 없으면 0. */
UCLASS(DisplayName = "강화할 아군")
class MNYS_API UYSAIAbilityScoreFunction_AllyWithoutEffect : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "반경 (cm)", ClampMin = "0"))
	float Radius = 1200.f;
};
