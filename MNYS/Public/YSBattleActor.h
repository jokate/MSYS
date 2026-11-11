// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "YSBattleActor.generated.h"

UINTERFACE()
class UYSBattleActor : public UInterface
{
	GENERATED_BODY()
};

class MNYS_API IYSBattleActor
{
	GENERATED_BODY()

public:
	virtual bool IsDead() const { return false; }
	virtual float GetHpRatio() const { return 0.f; }

	// HP 가 최대 HP × 이 비율 이하로 내려가면 처치로 본다. 0 이면 HP 0 에서만.
	virtual float GetDefeatHpRatio() const { return 0.f; }
};
