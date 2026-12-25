// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StructUtils/InstancedStruct.h"
#include "YSMonsterSpawner.generated.h"

class AYSMonster;
class USphereComponent;

USTRUCT()
struct FYSMonsterSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "몬스터"))
	TSubclassOf<AYSMonster> MonsterClass;

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "수", ClampMin = "1"))
	int32 Count = 1;
};

/** 스폰 단계 하나. 앞 단계가 다 나온 뒤 조건이 모두 참이면 시작한다. */
USTRUCT()
struct FYSMonsterSpawnStep
{
	GENERATED_BODY()

	// 비우면 바로 시작한다. 반복할 때마다 다시 본다. 시작한 반복은 조건이 거짓이 돼도 마저 나온다.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "스폰 조건", BaseStruct = "/Script/MNYS.YSSpawnCondition", ExcludeBaseStruct))
	TArray<FInstancedStruct> SpawnConditions;

	// 조건이 참이 되고 첫 마리가 나오기까지.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "시작 지연", ClampMin = "0", Units = "s"))
	float StartDelay = 0.f;

	// 한 마리가 나오고 다음 마리가 나오기까지. 0 이면 한꺼번에 나온다.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "Spawn Interval", ClampMin = "0", Units = "s"))
	float SpawnInterval = 0.5f;

	// 0 이면 StopSpawning 을 부를 때까지 계속 나오고 뒤 단계로 넘어가지 않는다.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "반복 횟수 (0 = 계속)", ClampMin = "0"))
	int32 RepeatCount = 1;

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "몬스터 목록"))
	TArray<FYSMonsterSpawnEntry> Monsters;
};

/** 레벨에 놓는 몬스터 스폰 액터. 단계를 순서대로 내보내고, 마지막 단계까지 다 잡으면 클리어를 알린다. */
UCLASS(Blueprintable)
class MNYS_API AYSMonsterSpawner : public AActor
{
	GENERATED_BODY()

public :
	AYSMonsterSpawner();

	/** 더 내보내지 않는다. 나와 있는 몬스터를 다 잡으면 클리어다. 계속 나오는 기믹을 끌 때 부른다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void StopSpawning();

	/** 아직 나오지 않은 몬스터 수. 구역이 남은 적을 셀 때 더한다. 계속 나오는 단계는 끝이 없어 이미 줄 선 것만 세고, 그 뒤 단계는 나올 수 없어 세지 않는다. */
	int32 GetPendingCount() const;

	/** 지금 단계의 이번 반복이 시작된 뒤 잡은 수. */
	int32 GetKillsInStep() const { return KillsInStep; }

	int32 GetAliveCount() const { return AliveMonsters.Num(); }
	bool IsPlayerInStartArea() const;

protected :
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "YS | Stage", meta = (DisplayName = "On Cleared"))
	void ReceiveCleared();

private :
	void UpdateSpawning();
	bool HasRepeatLeft() const;
	bool SelectNextStep(int32& OutStep, int32& OutRepeat) const;
	bool AreConditionsMet(const FYSMonsterSpawnStep& Step) const;
	void EnterStep(int32 StepIndex, int32 Repeat);
	void SpawnQueued();
	void SpawnMonster(TSubclassOf<AYSMonster> MonsterClass);
	FVector FindSpawnGround() const;
	void FinishSpawner();

	void HandleActorDefeated(AActor* Actor);

	UFUNCTION()
	void HandleMonsterDestroyed(AActor* Actor);

	UPROPERTY(VisibleAnywhere, Category = "YS | Stage", meta = (DisplayName = "시작 범위"))
	TObjectPtr<USphereComponent> StartArea;

	UPROPERTY(VisibleAnywhere, Category = "YS | Stage", meta = (DisplayName = "스폰 범위"))
	TObjectPtr<USphereComponent> SpawnArea;

	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "스폰 단계"))
	TArray<FYSMonsterSpawnStep> Steps;

	// 이만큼 나와 있으면 자리가 날 때까지 기다린다. 계속 나오는 단계가 끝없이 쌓이는 것을 막는다.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "동시 최대 수", ClampMin = "1"))
	int32 MaxAlive = 12;

	UPROPERTY(Transient)
	TArray<TSubclassOf<AYSMonster>> SpawnQueue;

	UPROPERTY(Transient)
	TSet<TObjectPtr<AActor>> AliveMonsters;

	int32 CurrentStep = INDEX_NONE;
	int32 CurrentRepeat = 0;
	int32 KillsInStep = 0;
	bool bStopped = false;
	bool bFinished = false;

	FTimerHandle UpdateTimer;
	FTimerHandle SpawnTimer;
	FDelegateHandle ActorDefeatedHandle;
};
