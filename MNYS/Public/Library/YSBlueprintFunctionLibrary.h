// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "General/YSEnum.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"
#include "YSBlueprintFunctionLibrary.generated.h"

struct FGameplayEffectContextHandle;
struct FYSDamageEffectContext;
struct FYSDamageInfo;
struct FYSHitPayload;
struct FInstancedStruct;
struct FYSAbilityHitContext;
struct FYSSpawnActorConfig;
struct FYSStaggerRule;
struct FYSTransformPolicyContext;
class UYSGameplayAbility;
class UAnimMontage;
class UAbilitySystemComponent;
class UYSCharacterAttributeSetBase;
class UWorld;

UCLASS()
class MNYS_API UYSBlueprintFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public :
	/** @param EffectScale  고정 피해를 뺀 부분에만 곱한다. */
	UFUNCTION(BlueprintPure)
	static float GetFinalDamage(const UYSCharacterAttributeSetBase* Owner, const UYSCharacterAttributeSetBase* Target, const FName& SkillID, float EffectScale = 1.f);

	/** 피해 입구 검사. 아군 → 사망 → ASC · 속성 유효 → 저스트 회피 창 → 무적 순으로 거른다. 저스트 회피 창이면 피해 대신 저스트 회피 GE 를 부여하고 false. JustAvoidGranted 는 연속 히트처럼 같은 대상을 반복 검사하는 호출자의 기록이다 (창 안에서는 GE 를 한 번만 걸고 창 밖이면 지운다. nullptr 이면 매번 건다). true 면 피해 · 히트 이벤트 · 이펙트를 보내도 된다. Source 는 판정을 낸 액터(근거리는 공격자 몸, 원거리는 투사체)이고 저스트 회피 GE 의 EffectCauser 로 싣는다. */
	static bool AdmitHit(AActor* Instigator, AActor* Target, TSet<TWeakObjectPtr<AActor>>* JustAvoidGranted = nullptr, AActor* Source = nullptr,
		EYSHitTrait HitTraits = EYSHitTrait::None);

	/** @param EffectScale  HP 피해(고정 피해 제외)와 그로기 피해에 곱한다 (스위치 남용 감쇠 등). 무적 대상에게는 아무것도 보내지 않는다.
	 *  @param bHeavyAttack  강공격 판정으로 보낸다. BP 호출은 기본값으로 지금처럼 모두 경직시킨다. */
	UFUNCTION(BlueprintCallable)
	static void SendHitEventToTarget(AActor* Instigator, AActor* Target, const FName& SkillID, float EffectScale = 1.f, bool bHeavyAttack = true);

	/** 피격 리액션은 대상 경직 등급의 규칙이 판정 속성으로 거른다. @return 실제로 깎인 체력. */
	static float SendHitEventWithTraits(AActor* Instigator, AActor* Target, const FName& SkillID, float EffectScale, EYSHitTrait HitTraits);

	/** 몬스터가 아니면 규칙이 없는 기본값(모든 판정에 경직, 띄우기 받음). */
	static const FYSStaggerRule& GetStaggerRule(const AActor* Target);

	static bool CanBeLaunched(const AActor* Target);

	/** 이 대상에게 실제로 쓸 피해 행. 몬스터이고 등급 규칙이 약화 피해 행을 쓰며 행에 대체 행이 있으면 그 행, 아니면 그대로. */
	static FName ResolveDamageRow(const AActor* Target, const FName& DamageRow);
	
	static void SpawnEffects(UObject* WorldContextObject, const FName& DamageRow, const FVector& Location, const FRotator& Rotation);

	/** 공격 1회의 임팩트(시간 · 셰이크 · 줌)를 건다. 맞은 대상 수와 상관없이 한 번이라 대상 루프 밖에서 부른다. 등급은 피해 행의 임팩트 칸이고 None 이면 아무것도 하지 않는다. */
	static void PlayHitImpact(AActor* Instigator, const TArray<AActor*>& Targets, const FName& DamageRow, const FVector& HitPoint);

	/** 등급을 직접 줄 때(스위치 창 열림). 맞은 점이 없으면 셰이크는 반경과 상관없이 화면 전체다. */
	static void PlayImpact(AActor* Instigator, const TArray<AActor*>& Targets, EYSImpactGrade Grade, const TOptional<FVector>& HitPoint);
	
	/** 풀에서 꺼내거나 새로 스폰한다. 어느 쪽이든 FinishSpawning 까지 끝난 액터가 나온다. */
	static AActor* AcquirePooledActor(UWorld* World, TSubclassOf<AActor> ActorClass, const FTransform& SpawnTransform);
	
	/** From 에서 To 로 내비를 따라 갈 수 있는 데까지 자른다. 내비가 없으면 From 이다. */
	static FVector ClipToNavigation(AActor* Querier, const FVector& From, const FVector& To);

	/** 공격 액터를 내는 입구는 이것 하나다. 스폰 지연이 있으면 nullptr 를 돌려주고 지연 뒤에 낸다. */
	static AActor* SpawnByConfig(UObject* WorldContext, const FYSSpawnActorConfig& Config, const FYSTransformPolicyContext& PolicyContext, AActor* AttachParent = nullptr,
		const TSharedPtr<FYSAbilityHitContext>& HitContext = nullptr, const FYSHitPayload* HitPayload = nullptr);
	static FTransform CalculateSpawnTransform(UObject* WorldContext, const FYSSpawnActorConfig& Config, const FYSTransformPolicyContext& PolicyContext);
	/** ExtraEffects 는 피해 행의 히트 이벤트 뒤에 건다. */
	static void ApplyHitEffects(AActor* Source, AActor* Instigator, AActor* Target, const FName& SkillID, const FHitResult& HitResult,
		EYSHitTrait HitTraits = EYSHitTrait::None, float DealtDamage = 0.f, const TArray<FInstancedStruct>* ExtraEffects = nullptr);

	/** 분신 · 판정 액터면 피해의 주인(Master), 아니면 그대로. */
	static AActor* ResolveDamageInstigator(AActor* Actor);

	/** 임팩트는 공격 1회에 한 번이라 여기 넣지 않고 호출자가 대상 루프 밖에서 부른다. */
	static bool ApplyHitToTarget(AActor* Source, AActor* DamageInstigator, AActor* Target, const FName& DamageRow, float EffectScale,
		const FHitResult& HitResult, const FRotator& EffectRotation, TSet<TWeakObjectPtr<AActor>>* JustAvoidGranted = nullptr,
		EYSHitTrait HitTraits = EYSHitTrait::None, const TArray<FInstancedStruct>* ExtraEffects = nullptr);

	/** 판정을 낸 액터가 공격자 몸이 아니면(투사체 · 레이저 등) 원거리다. */
	static bool IsRangedHit(const FGameplayEffectContextHandle& Context);

	/** 몽타주에 공격 판정(트레이스 · 확정 히트) 노티파이가 있나. 회피 · 버프 · 피격 몽타주를 공격과 가르는 기준이다. */
	static bool MontageCarriesHit(const UAnimMontage* Montage);

	/** 몽타주에서 공격 판정(트레이스 · 확정 히트)이 처음 열리는 몽타주 시간(초). 판정이 없으면 false. */
	static bool FindFirstHitTime(const UAnimMontage* Montage, float& OutSeconds);

	/** 이 몸이 지금 노리는 대상. 플레이어 폰과 분신은 플레이어의 지금 전투 타겟, 몬스터는 퍼셉션의 지금 타겟이다. */
	static AActor* FindCurrentTarget(AActor* Avatar);

	/** 판정 몽타주가 시작할 때 볼 대상. 컨텍스트에 FacingTarget 이 있으면 그것, 없으면 FindCurrentTarget 이다. */
	static AActor* FindAttackFacingTarget(const UYSGameplayAbility* Ability);

	/** 지금 몽타주에 판정이 있으면 볼 대상 쪽 수평 회전. */
	static bool GetAttackFacingRotation(const UYSGameplayAbility* Ability, FRotator& OutRotation);
};

