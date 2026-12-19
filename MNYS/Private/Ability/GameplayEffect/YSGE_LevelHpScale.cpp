// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/GameplayEffect/YSGE_LevelHpScale.h"

#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"

const FName UYSGE_LevelHpScale::ScaleName = TEXT("Level.HpScale");

UYSGE_LevelHpScale::UYSGE_LevelHpScale()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FSetByCallerFloat Value;
	Value.DataName = ScaleName;

	// 기본값이 아니라 수정치로 곱한다. 파생 GE 가 기본값을 다시 덮어도 배율이 빠지지 않는다.
	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UYSCharacterAttributeSetBase::GetMaxHpAttribute();
	Modifier.ModifierOp = EGameplayModOp::MultiplyCompound;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value);
	Modifiers.Add(Modifier);
}
