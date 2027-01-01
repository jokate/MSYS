// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "General/YSStruct.h"
#include "YSDamageEffect.generated.h"


class UGameplayEffect;
class UNiagaraSystem;

USTRUCT()
struct FYSDamageEffectContext
{
	GENERATED_BODY()
	
	UPROPERTY()
	TObjectPtr<AActor> Source = nullptr;

	/** 피해의 주체. 스탯·팀 판정의 주인. */
	UPROPERTY()
	TObjectPtr<AActor> Instigator = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> Target = nullptr;

	UPROPERTY()
	FHitResult HitResult;

	/** 이번 타격으로 실제로 깎인 체력. */
	UPROPERTY()
	float DealtDamage = 0.f;
};

USTRUCT(BlueprintType)
struct MNYS_API FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual ~FYSDamageEffectBase() = default;
	virtual void Apply(const FYSDamageEffectContext& Context) const {}

	// 대상을 띄우는 효과인가. 피격 리액션이 맞는 순간 공중 갈래를 고르는 데 쓴다. 띄우기는 다음 틱에야 일어난다.
	virtual bool LaunchesTarget() const { return false; }

	bool CanApply(const FYSDamageEffectContext& Context) const;

	// 비면 늘 적용한다. 예: 스위치 어택 적중 강조는 State.Groggy.Broken.
	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "대상이 가져야 할 태그 (모두)"))
	FGameplayTagContainer RequiredTargetTags;
};

/** 대상에게 Cue 를 한 번 실행한다 (Execute). 트랙형 YS Cue 액터는 Execute 를 받지 않으니 Burst 계열 Cue 애셋을 쓴다. */
USTRUCT(DisplayName = "게임 플레이 큐 실행")
struct FYSDamageEffect_GameplayCue : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "큐", Categories = "GameplayCue"))
	FGameplayTag CueTag;
};

USTRUCT(DisplayName = "넉백")
struct FYSDamageEffect_Knockback : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;
	virtual bool LaunchesTarget() const override { return Lift > 0.f; }

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "밀어내는 세기"))
	float Strength = 900.f;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "띄우는 세기"))
	float Lift = 0.f;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "히트 지점 기준 (끄면 소스 위치 기준)"))
	bool bUseImpactNormal = false;
};


/** 맞은 대상을 가해자나 판정 액터 앞 정지 거리까지 끌어온다. 맞아야 걸리니 저스트 회피로 피한다. */
USTRUCT(DisplayName = "끌어당기기")
struct FYSDamageEffect_Pull : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "앞 정지 거리", ClampMin = "0"))
	float StopDistance = 150.f;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "판정 액터 자리로 끌어옴 (끄면 가해자)"))
	bool bToSource = false;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "끌려오는 시간 (초)", ClampMin = "0.05"))
	float Duration = 0.35f;
};


USTRUCT(DisplayName = "게임 플레이 이펙트 적용")
struct FYSDamageEffect_ApplyGameplayEffect : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "히트 타겟에게 적용할 게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffectToTarget;
	
	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "히트 주체에게 적용할 게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffectToInstigator;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "GE 레벨"))
	float Level = 1.f;
};

USTRUCT(DisplayName = "타격 지점 액터 스폰")
struct FYSDamageEffect_SpawnActor : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "스폰 설정"))
	FYSSpawnActorConfig Config;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "타겟에 어태치"))
	bool bAttachToTarget = false;
};

/** 맞은 대상 둘레의 적에게 피해 행 하나를 더 준다. */
USTRUCT(DisplayName = "주변 폭발")
struct FYSDamageEffect_Radial : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "반경 (cm)", ClampMin = "0"))
	float Radius = 200.f;

	// 반경 0 과 함께 켜면 맞은 대상에게만 주는 추가 피해가 된다.
	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "맞은 대상도 포함"))
	bool bIncludeTarget = false;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "데미지 정보", GetOptions = "MNYS.YSDeveloperSettings.GetDamageRowOptions"))
	FName DamageRow;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "폭발 이펙트"))
	TObjectPtr<UNiagaraSystem> Effect;

	// 이펙트를 1배로 틀 때의 반경. 폭발 반경에 맞춰 늘린다.
	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "이펙트 원래 반경 (cm)", ClampMin = "1"))
	float EffectRadius = 200.f;
};

/** 맞은 자리에서 다음 적들에게 여러 개를 더 낸다. 맞은 대상은 다시 맞히지 않는다. */
USTRUCT(DisplayName = "투사체 분열")
struct FYSDamageEffect_Split : public FYSDamageEffectBase
{
	GENERATED_BODY()

	FYSDamageEffect_Split();

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	// 정책의 타겟은 다음 적이다. 탄은 싣지 않는다. 실으면 갈라진 것이 또 갈라진다.
	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "스폰 설정"))
	FYSSpawnActorConfig Config;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "장수", ClampMin = "1"))
	int32 Count = 2;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "다음 적을 찾는 반경 (cm)", ClampMin = "0"))
	float SearchRadius = 800.f;
};

USTRUCT(DisplayName = "준 피해만큼 회복")
struct FYSDamageEffect_HealFromDamage : public FYSDamageEffectBase
{
	GENERATED_BODY()

	virtual void Apply(const FYSDamageEffectContext& Context) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Damage Effect", meta = (DisplayName = "회복 비율 (0.1 = 10%)", ClampMin = "0"))
	float Ratio = 0.1f;
};
