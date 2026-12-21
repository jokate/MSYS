// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "General/YSEnum.h"
#include "UObject/Object.h"
#include "YSAIAbilityScoreFunction.generated.h"

struct FYSTargetingActorCollections;
struct FGameplayAbilityActorInfo;
/** 어빌리티 유틸리티 스코어의 팩터 하나. GetInputValue() 로 "측정"만 하고 점수 매핑은 InputRange 정규화 + ResponseCurve 가 맡는다. false 면 팩터 0 = 거부권(veto)으로 어빌리티 전체가 탈락. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class MNYS_API UYSAIAbilityScoreFunctionBase : public UObject
{
	GENERATED_BODY()

public :
	float GetScoreFactor(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections) const;

	float ProcessIAUSFunction(float NormalizedInput) const;

	/** 실행 점수 · 신청 점수가 이 항목을 실제로 보는 때. 기본은 「보는 때」 칸이다. */
	virtual EYSScoreFactorUse GetEffectiveUse() const { return Use; }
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

	// 허락 항목은 이 칸을 보지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "보는 때"))
	EYSScoreFactorUse Use = EYSScoreFactorUse::Both;
};

UCLASS(DisplayName = "거리 대조")
class MNYS_API UYSAIAbilityScoreFunction_Distance : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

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

/** 전투 지휘자가 이 종류의 허락을 주지 않았으면 0. 이 함수가 붙은 어빌리티가 곧 그 종류의 공격이다. */
UCLASS(DisplayName = "전투 지휘자 허락")
class MNYS_API UYSAIAbilityScoreFunction_ConductorPermit : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

public :
	static bool IsRequiredBy(const class UGameplayAbility* Ability, EYSConductorPermit InPermit);

	static bool AllowsEarlyRequest(const class UGameplayAbility* Ability, EYSConductorPermit InPermit);

	// 허락이 없으면 실행을 막는 거부권이라 「보는 때」 칸과 상관없이 실행 점수에만 곱한다.
	virtual EYSScoreFactorUse GetEffectiveUse() const override { return EYSScoreFactorUse::ExecuteOnly; }

protected :
	virtual bool GetInputValue(const FGameplayAbilityActorInfo* ActorInfo, const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const override;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "종류"))
	EYSConductorPermit Permit = EYSConductorPermit::Beat;

	// 대기 자리에 닿기 전에도 이 허락을 신청한다. 접근 중에 쓰는 공격(돌진 등)용.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | AI", meta = (DisplayName = "도착 전 신청"))
	bool bRequestBeforeArrival = false;

private :
	static const UYSAIAbilityScoreFunction_ConductorPermit* Find(const class UGameplayAbility* Ability, EYSConductorPermit InPermit);
};

/** 기준 액터 정면과 상대 방향 사이 각(0~180도). 나: 내 정면에서 본 타겟. 타겟: 타겟 정면에서 본 나. */
UCLASS(DisplayName = "각도 대조")
class MNYS_API UYSAIAbilityScoreFunction_Angle : public UYSAIAbilityScoreFunctionBase
{
	GENERATED_BODY()

public :
	UYSAIAbilityScoreFunction_Angle();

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