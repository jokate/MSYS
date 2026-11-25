// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "UObject/Object.h"
#include "YSConductorAttention.generated.h"

/** 전투 지휘자의 주목도. 적마다 플레이어가 그 적을 얼마나 상대하는지 잰다 — 화면 안 · 타겟 · 피격 · 머묾 거리. */
UCLASS()
class MNYS_API UYSConductorAttention : public UObject
{
	GENERATED_BODY()

public :
	void Update(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame) const;
};
