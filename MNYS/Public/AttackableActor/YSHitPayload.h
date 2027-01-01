// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "YSHitPayload.generated.h"

/** 발사할 때 공격 액터에 싣는다. 맞으면 피해 행의 히트 이벤트 뒤에 건다. */
USTRUCT()
struct MNYS_API FYSHitPayload
{
	GENERATED_BODY()

public :
	// FYSDamageEffectBase 파생만 담는다.
	UPROPERTY()
	TArray<FInstancedStruct> Effects;

	// 피해 · 그로기 피해에 곱한다.
	UPROPERTY()
	float DamageScale = 1.f;

	// 비우면 투사체가 공격자의 지금 전투 타겟을 쓴다.
	UPROPERTY()
	TWeakObjectPtr<AActor> Target;

	// 이 공격이 맞히지 않을 액터. 갈라진 투사체가 방금 맞은 적을 또 맞히지 않게 한다.
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> IgnoredActors;
};
