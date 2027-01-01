// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "General/YSMacros.h"
#include "YSCharacterAttributeSetBase.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYSOnCharacterDowned, AActor*, DownedActor);

UCLASS()
class MNYS_API UYSCharacterAttributeSetBase : public UAttributeSet
{
	GENERATED_BODY()

public :
	UYSCharacterAttributeSetBase();
	
	virtual void PostInitProperties() override;
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, Hp);
    ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, MaxHp);
	
    ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, MeleeAttackDmg);
    ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, RangedAttackDmg);
    ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, DefenseRate);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, MoveSpeed);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, TagGaugeRate);
	
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, RangeAttackCount);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, MaxRangeAttackCount);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, AmmoLuck);
	
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatHP);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatMEL);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatRNG);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatAGI);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatSCL);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, StatSYN);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, IncomingDamage);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, IncomingDamageMultiplier);
	ATTRIBUTE_ACCESSORS(UYSCharacterAttributeSetBase, CooldownMultiplier);
	
 
	/** Health 가 0에 도달했을 때. 스쿼드가 구독해 강제 태그를 건다. */
	FYSOnCharacterDowned OnCharacterDowned;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

private:
	// PreAttributeChange / PreAttributeBaseChange 공용 가드.
	void ApplyAttributeGuards(const FGameplayAttribute& Attribute, float& NewValue) const;

public:
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;
	
	void HandleDowned();
	
protected :
	void AutoRegisterHandler();
	void CallHandler(const FGameplayAttribute& Attribute, float& NewValue) const;
	
protected :
	
	UPROPERTY(BlueprintReadOnly, Category = "YS | Character", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Hp;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Character", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxHp;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Character", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MeleeAttackDmg;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Character")
	FGameplayAttributeData RangedAttackDmg;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Character", Meta = (AllowPrivateAccess = true))
	FGameplayAttributeData DefenseRate;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Tag")
	FGameplayAttributeData TagGaugeRate;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Combat")
	FGameplayAttributeData MoveSpeed;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Combat")
	FGameplayAttributeData IncomingDamageMultiplier;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Combat")
	FGameplayAttributeData CooldownMultiplier;
	
	UPROPERTY(BlueprintReadOnly, Category = "YS | Stat")
	FGameplayAttributeData StatHP;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Stat")
	FGameplayAttributeData StatMEL;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Stat")
	FGameplayAttributeData StatRNG;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Stat")
	FGameplayAttributeData StatAGI;
	UPROPERTY(BlueprintReadOnly, Category = "YS | Stat")
	FGameplayAttributeData StatSYN;
	UPROPERTY(BlueprintReadOnly,  Category = "YS | Stat")
	FGameplayAttributeData StatSCL;
	
	UPROPERTY(BlueprintReadOnly, Category = "YS | Range")
	FGameplayAttributeData RangeAttackCount;	
	UPROPERTY(BlueprintReadOnly, Category = "YS | Range")
	FGameplayAttributeData MaxRangeAttackCount;

	// 1 이면 표의 가중치 그대로다. 1.2 면 단계가 하나 오를 때마다 가중치를 1.2 배씩 더 곱한다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | Range")
	FGameplayAttributeData AmmoLuck;
	
	UPROPERTY(BlueprintReadOnly, Category = "YS | Meta")
	FGameplayAttributeData IncomingDamage;
	
private : 
	using FClampHandler = TFunction<void(float&)>;
	TMap<FGameplayAttribute, FClampHandler> ClampRegistry;

	// 최대치 속성 → 그 최대치를 따르는 값 속성 (MaxHp → Hp, MaxRangeAttackCount → RangeAttackCount). AutoRegisterHandler 가 이름 규칙으로 채운다.
	TMap<FGameplayAttribute, FGameplayAttribute> MaxPairs;

	void ClampToMax(const FGameplayAttribute& ValueAttribute, float MaxValue);
};
