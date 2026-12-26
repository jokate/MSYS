// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSSpawnCondition.h"

#include "Stage/YSMonsterSpawner.h"

bool FYSSpawnCondition_PlayerInRange::IsMet(const AYSMonsterSpawner& Spawner) const
{
	return Spawner.IsPlayerInStartArea();
}

bool FYSSpawnCondition_PlayerInZone::IsMet(const AYSMonsterSpawner& Spawner) const
{
	return Spawner.IsPlayerInZone();
}

bool FYSSpawnCondition_KillCount::IsMet(const AYSMonsterSpawner& Spawner) const
{
	return Spawner.GetKillsInStep() >= Kills || Spawner.GetAliveCount() == 0;
}

bool FYSSpawnCondition_AliveAtMost::IsMet(const AYSMonsterSpawner& Spawner) const
{
	return Spawner.GetAliveCount() <= Alive;
}
