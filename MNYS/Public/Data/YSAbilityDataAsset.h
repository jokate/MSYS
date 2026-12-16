// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Ability/YSGameplayEffectHandler.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataAsset.h"
#include "General/YSStruct.h"
#include "GameplayTagContainer.h"
#include "YSAbilityDataAsset.generated.h"

class UGameplayEffect;
class UYSAbilitySystemComponent;

USTRUCT(BlueprintType)
struct FYSPassiveEffectRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "이벤트 태그"))
	FGameplayTag EventTag;

	// None 이면 가리지 않는다. 종류는 피해 처리가 때린 쪽에 보내는 이벤트에만 실린다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "피해 종류 조건"))
	EYSDamageType DamageType = EYSDamageType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "게임 플레이 이펙트"))
	FYSGameplayEffectHandler Effect;

	bool Matches(const FGameplayTag& InEventTag, EYSDamageType InDamageType) const
	{
		return EventTag == InEventTag && ( DamageType == EYSDamageType::None || DamageType == InDamageType );
	}
};

UCLASS()
class MNYS_API UYSAbilityDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public : 
	static UYSAbilityDataAsset* GetDataAssetFromAbilitySystemComponent(UYSAbilitySystemComponent* InASC);
	TArray<FYSGrantedAbilityData> GetAllAbilities() const;
	bool IsSkillAbility(const UClass* AbilityClass) const;
	TSubclassOf<UGameplayEffect> GetBackupPassiveEffect() const { return BackupPassiveEffect; }
	TSubclassOf<UGameplayEffect> GetStatInitEffect() const { return StatInitEffect; }
	
	const TArray<FYSPassiveEffectRow>& GetPassiveEffects() const { return PassiveEffects; }

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif
	
protected : 
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "기본 공격"))
	TArray<FYSGrantedAbilityData> BasicAttackAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "회피"))
	TArray<FYSGrantedAbilityData> AvoidanceAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "스킬"))
	TArray<FYSGrantedAbilityData> SkillAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "공중 공격"))
	TArray<FYSGrantedAbilityData> AirAttackAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "죽음"))
	FYSGrantedAbilityData DeathAbility;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "히트"))
	FYSGrantedAbilityData HitAbility;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "백업 패시브	"))
	TSubclassOf<UGameplayEffect> BackupPassiveEffect;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "스탯 GE"))
	TSubclassOf<UGameplayEffect> StatInitEffect;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | GameplayAbility", meta = (DisplayName = "패시브 GE"))
	TArray<FYSPassiveEffectRow> PassiveEffects;
};

USTRUCT(BlueprintType)
struct FYSTaggedMontageEntry
{
    GENERATED_BODY()

    // 이 몽타주가 뽑히기 위해 조회 태그가 전부 만족해야 하는 조건
    UPROPERTY(EditAnywhere, meta = (DisplayName = "필요 태그"))
    FGameplayTagContainer RequiredTags;

    UPROPERTY(EditAnywhere, meta = (DisplayName = "몽타주"))
    TSoftObjectPtr<UAnimMontage> Montage;
};


UCLASS()
class MNYS_API UYSTaggedMontageAsset : public UDataAsset
{
	GENERATED_BODY()
	
public : 
	static UYSTaggedMontageAsset* GetMontageAsset(AActor* InActor);
	TSoftObjectPtr<UAnimMontage> SelectBest(const FGameplayTagContainer& Query) const;
	static UAnimMontage* ReplaceMontage(AActor* InActor, UAnimMontage* InMontage);
	
public : 
	UPROPERTY(EditAnywhere, Category = "YS | Montage", meta = (DisplayName = "태그별 몽타주"))
	TArray<FYSTaggedMontageEntry> MontageEntries;

	// 플레이백 그래프는 캐릭터끼리 같이 쓴다. 같은 노드에서 이 캐릭터만 다른 몽타주를 틀 때 원래 몽타주를 키로 바꿔 낀다.
	UPROPERTY(EditAnywhere, Category = "YS | Montage", meta = (DisplayName = "몽타주 교체"))
	TMap<TSoftObjectPtr<UAnimMontage>, TSoftObjectPtr<UAnimMontage>> MontageReplacements;
};