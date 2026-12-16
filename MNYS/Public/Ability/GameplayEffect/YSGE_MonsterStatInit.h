// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "YSGE_MonsterStatInit.generated.h"

/** 종 행의 숫자 칸을 덮어쓴다. 값은 AYSMonster 가 위협도 배율을 곱해 SetByCaller 이름으로 넣는다. */
UCLASS()
class MNYS_API UYSGE_MonsterStatInit : public UGameplayEffect
{
	GENERATED_BODY()

public :
	UYSGE_MonsterStatInit();

	// Hp 와 MaxHp 는 같은 값을 받는다.
	static const FName MaxHpName;
	static const FName MeleeAttackDmgName;
	static const FName RangedAttackDmgName;
	static const FName DefenseRateName;
	static const FName MoveSpeedName;

private :
	void AddOverride(const FGameplayAttribute& Attribute, FName DataName);
};
