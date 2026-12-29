// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSLinkedAttackable.h"

void AYSLinkedAttackable::Release(EYSReleaseReason Reason)
{
	ReturnToPoolAfter(0.f);
}
