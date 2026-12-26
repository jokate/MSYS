// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/YSAIDataProvider_WaitDistance.h"

#include "Character/YSMonster.h"

void UYSAIDataProvider_WaitDistance::BindData(const UObject& Owner, int32 RequestId)
{
	const FFloatInterval WaitDistance = AYSMonster::GetWaitDistance(&Owner);
	InnerRadius = FMath::Max(WaitDistance.Min - Padding, 0.f);
	OuterRadius = WaitDistance.Max + Padding;
}
