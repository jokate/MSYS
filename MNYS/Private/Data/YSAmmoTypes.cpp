// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/YSAmmoTypes.h"

#include "AttackableActor/YSHitPayload.h"
#include "Character/Components/YSAmmoQueueComponent.h"

void FYSAmmoLoad_TakeNext::Load(const AActor* Attacker, FYSHitPayload& OutPayload) const
{
	if ( UYSAmmoQueueComponent* AmmoQueue = UYSAmmoQueueComponent::Get(Attacker) )
	{
		AmmoQueue->TakeNext(OutPayload);
	}
}

void FYSAmmoLoad_Draw::Load(const AActor* Attacker, FYSHitPayload& OutPayload) const
{
	if ( UYSAmmoQueueComponent* AmmoQueue = UYSAmmoQueueComponent::Get(Attacker) )
	{
		AmmoQueue->LoadDrawn(Row, OutPayload);
	}
}
