// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/GameplayEffect/YSGE_MonsterStatInit.h"

#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"

const FName UYSGE_MonsterStatInit::MaxHpName = TEXT("MonsterStat.MaxHp");
const FName UYSGE_MonsterStatInit::MeleeAttackDmgName = TEXT("MonsterStat.MeleeAttackDmg");
const FName UYSGE_MonsterStatInit::RangedAttackDmgName = TEXT("MonsterStat.RangedAttackDmg");
const FName UYSGE_MonsterStatInit::DefenseRateName = TEXT("MonsterStat.DefenseRate");
const FName UYSGE_MonsterStatInit::MoveSpeedName = TEXT("MonsterStat.MoveSpeed");

UYSGE_MonsterStatInit::UYSGE_MonsterStatInit()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	// MaxHp 를 먼저 올려야 Hp 가 옛 MaxHp 에 잘리지 않는다.
	AddOverride(UYSCharacterAttributeSetBase::GetMaxHpAttribute(), MaxHpName);
	AddOverride(UYSCharacterAttributeSetBase::GetHpAttribute(), MaxHpName);
	AddOverride(UYSCharacterAttributeSetBase::GetMeleeAttackDmgAttribute(), MeleeAttackDmgName);
	AddOverride(UYSCharacterAttributeSetBase::GetRangedAttackDmgAttribute(), RangedAttackDmgName);
	AddOverride(UYSCharacterAttributeSetBase::GetDefenseRateAttribute(), DefenseRateName);
	AddOverride(UYSCharacterAttributeSetBase::GetMoveSpeedAttribute(), MoveSpeedName);
}

void UYSGE_MonsterStatInit::AddOverride(const FGameplayAttribute& Attribute, FName DataName)
{
	FSetByCallerFloat Value;
	Value.DataName = DataName;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = Attribute;
	Modifier.ModifierOp = EGameplayModOp::Override;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value);
	Modifiers.Add(Modifier);
}
