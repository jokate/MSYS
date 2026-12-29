// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "General/YSStruct.h"
#include "Input/Combo/YSComboData.h"
#include "UObject/Object.h"
#include "YSAbilityEventAction.generated.h"

class AYSSaveEcho;
struct FYSSavedTechnique;
class UYSAbilityTriggerPayload_Velocity;
class UGameplayEffect;
class UEnvQuery;
struct FYSComboTransition;
struct FGameplayEventData;
class UYSGameplayAbility;
class UGameplayAbility;
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, BlueprintType, Blueprintable)
class MNYS_API UYSAbilityEventAction : public UObject
{
	GENERATED_BODY()

public :
	UFUNCTION(BlueprintNativeEvent)
	bool Execute(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData);
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) { return true; }
};

UCLASS(DisplayName = "트레이스 시작")
class MNYS_API UYSAbilityEventAction_StartTrace : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(DisplayName = "트레이스 종료")
class MNYS_API UYSAbilityEventAction_StopTrace : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;	
};

UCLASS(DisplayName = "컨텍스트 타겟 확정 히트")
class MNYS_API UYSAbilityEventAction_HitContextTarget : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(DisplayName = "파괴")
class MNYS_API UYSAbilityEventAction_Destroy : public UYSAbilityEventAction
{
	GENERATED_BODY()
public :
	void DestroyActor();
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;	
	
		
protected :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (DisplayName = "죽은 이후 Destroy 시간"))
	float DestroyTime = 2.0f;
	
	FTimerHandle DeathTimerHandle;

private : 
	UPROPERTY()
	TWeakObjectPtr<AActor> DestroyTarget;
};

UCLASS(DisplayName = "Gameplay Cue 트리거")
class MNYS_API UYSAbilityEventAction_GameplayCue : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "트리거 할 게임 플레이 큐"))
	FGameplayTagContainer GameplayCueTag;
};

UCLASS(DisplayName = "Gameplay Effect 트리거")
class MNYS_API UYSAbilityEventAction_GameplayEffect : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
	
protected : 
	virtual bool Execute_GameplayEffectToSelf(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData);
	virtual bool Execute_GameplayEffectFromInstigator(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData);
	
public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "트리거 할 게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffect;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "Instigator로부터 받을 것인가?"))
	bool bIsFromInstigator = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "끝났을 때 제거 여부"))
	bool bRemoveWhenFinished = false;
};

/** EQS 질의가 돌려준 액터들에게 GE 를 건다. 아군 버프 · 주변 적 디버프를 질의와 GE 로 고른다. */
UCLASS(DisplayName = "질의 대상에게 Gameplay Effect")
class MNYS_API UYSAbilityEventAction_GameplayEffectToQuery : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "대상 질의"))
	TObjectPtr<UEnvQuery> TargetQuery;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "걸 게임 플레이 이펙트"))
	TSubclassOf<UGameplayEffect> GameplayEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "최대 대상 수 (0 = 전부)", ClampMin = "0"))
	int32 MaxTargets = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "자기 포함"))
	bool bIncludeSelf = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "GE 레벨"))
	float Level = 1.f;
};

UCLASS(DisplayName = "속도 적용")
class MNYS_API UYSAbilityEventAction_ApplyVelocity : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	UFUNCTION()
	void OnTimedOut();
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
	
protected :
	UPROPERTY()
	const UYSAbilityTriggerPayload_Velocity* VelocityData = nullptr;
	
	UPROPERTY()
	AActor* OwningActor = nullptr;
};

UCLASS(DisplayName = "액터 스폰")
class MNYS_API UYSAbilityEventAction_SpawnActor : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(DisplayName = "컨텍스트 태그 체크")
class MNYS_API UYSAbilityEventAction_CheckContextTag : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(Abstract, DisplayName = "EQS 쿼리 실행 / 상속 필요")
class MNYS_API UYSAbilityEventAction_RunEQS : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public :

	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
	
	UFUNCTION(BlueprintNativeEvent)
	void OnEQSQueryFinished(UYSGameplayAbility* OwningAbility, FVector Location);
	virtual void OnEQSQueryFinished_Implementation(UYSGameplayAbility* OwningAbility, FVector Location);
};

UCLASS(DisplayName = "인디케이터 조준")
class MNYS_API UYSAbilityEventAction_AimStart: public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(DisplayName = "인디케이터 조준 해제")
class MNYS_API UYSAbilityEventAction_AimStop : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;	
};

UCLASS(DisplayName = "자원 소모")
class MNYS_API UYSAbilityEventAction_ConsumeResource : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "사용할 자원"))
	FGameplayAttribute Attribute;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "자원 소모량"))
	float Amount;
};

UCLASS(DisplayName = "세이브 요청 (혼)")
class MNYS_API UYSAbilityEventAction_SaveAbilityRecord : public UYSAbilityEventAction
{
	GENERATED_BODY()
	
public : 
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;
};

UCLASS(DisplayName = "세이브 소환 (혼)")
class MNYS_API UYSAbilityEventAction_SummonSave : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;

protected :
	// 한 칸에 분신 한 체다. 누구를 때릴지는 그래프의 타겟 행동이 정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Save", meta = (DisplayName = "분신 스폰 설정"))
	TArray<FYSSpawnActorConfig> EchoConfigs;
};

UCLASS(DisplayName = "랜딩 이벤트 발생")
class MNYS_API UYSAbilityEventAction_LandingEvent : public UYSAbilityEventAction
{
	GENERATED_BODY()

public :
	virtual bool Execute_Implementation(UYSGameplayAbility* OwningAbility, const FGameplayEventData& EventData) override;	
	
protected : 
	virtual void Execute_JumpToLanding(AActor* OwnerActor);
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "몽타주 섹션 점프"))
	FName MontageSectionName = TEXT("Landing");
};