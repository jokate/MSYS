// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSSpawnCondition.generated.h"

class AYSMonsterSpawner;

/** 스폰 단계를 지금 시작할 수 있나. 단계의 조건 목록에 넣고, 모두 참이면 시작한다. 새 조건은 이 구조체를 하나 더 만든다. */
USTRUCT()
struct MNYS_API FYSSpawnCondition
{
	GENERATED_BODY()

public :
	virtual ~FYSSpawnCondition() = default;
	virtual bool IsMet(const AYSMonsterSpawner& Spawner) const { return true; }
};

/** 플레이어가 스폰 액터의 시작 범위 안에 있다. */
USTRUCT(meta = (DisplayName = "플레이어가 시작 범위 안"))
struct MNYS_API FYSSpawnCondition_PlayerInRange : public FYSSpawnCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSMonsterSpawner& Spawner) const override;
};

/** 플레이어가 이 스폰 액터가 놓인 구역의 상자 안에 있다. 구역 레벨 밖에 놓은 스폰 액터에서는 늘 거짓이다. */
USTRUCT(meta = (DisplayName = "플레이어가 구역 안"))
struct MNYS_API FYSSpawnCondition_PlayerInZone : public FYSSpawnCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSMonsterSpawner& Spawner) const override;
};

/** 앞 단계나 앞 반복이 시작된 뒤 이만큼 잡았다. 남은 몬스터가 없으면 수를 못 채웠어도 참이다. 넘친 처치는 다음 반복으로 이어지지 않아, 채워 넣는 반복에는 남은 수 이하를 쓴다. */
USTRUCT(meta = (DisplayName = "처치 수"))
struct MNYS_API FYSSpawnCondition_KillCount : public FYSSpawnCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSMonsterSpawner& Spawner) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "처치 수", ClampMin = "1"))
	int32 Kills = 1;
};

/** 이 스폰 액터가 낸 몬스터가 이 수 이하로 남았다. 계속 채워 넣는 기믹에 쓴다. */
USTRUCT(meta = (DisplayName = "남은 수 이하"))
struct MNYS_API FYSSpawnCondition_AliveAtMost : public FYSSpawnCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSMonsterSpawner& Spawner) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "남은 수", ClampMin = "0"))
	int32 Alive = 0;
};
