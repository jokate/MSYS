// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "General/YSEnum.h"
#include "YSGameModeBase.generated.h"

USTRUCT(BlueprintType)
struct FYSTimeDilationFactor
{
	GENERATED_BODY()

public :
	UPROPERTY()
	UObject* DilationCaller = nullptr;

	UPROPERTY()
	float TimeDilation = 0.f;

	UPROPERTY()
	EYSTimeDilationScope Scope = EYSTimeDilationScope::All;

	// Scope 를 판단하는 기준 액터 (큐 대상 · 때린 쪽).
	UPROPERTY()
	TWeakObjectPtr<AActor> ScopeOwner;

	// Participants 에서 기준 액터와 함께 걸리는 액터 (맞은 쪽).
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> ScopeActors;

	bool operator==(const UObject* Object) const
	{
		return DilationCaller == Object;
	}

	bool AppliesTo(const AActor* Actor) const;
};

// 시간 정지 요청 하나를 가리키는 키. UObject 는 추상이라 NewObject 로 만들 수 없다.
UCLASS()
class MNYS_API UYSTimeDilationKey : public UObject
{
	GENERATED_BODY()
};

class AYSZoneSlot;
class ULevelStreamingDynamic;
class UYSZoneObjectiveComponent;

USTRUCT()
struct FYSLoadedZone
{
	GENERATED_BODY()

	// 로드에 실패한 자리도 null 로 남겨 내리는 거리 밖으로 나가기 전까지 다시 시도하지 않는다.
	UPROPERTY()
	TObjectPtr<ULevelStreamingDynamic> Streaming = nullptr;

	bool bStateApplied = false;

	// 클리어에 필요한 목표가 하나라도 시작됐다.
	bool bActivated = false;

	// 플레이어를 안에 두고 닫혔다. 구역을 깨면 열린다.
	bool bLocked = false;
	// 상자를 놓았다. 놓지 못했을 때도 켜서 매 틱 다시 시도하지 않는다.
	bool bLootSpawned = false;

	// 이 구역에서 마지막으로 처치된 적의 위치. 플레이 중에 스폰된 적도 든다.
	TOptional<FVector> LastDefeatedLocation;

	// 구역이 뜰 때 센 놓인 적과 목표 액터의 이름. 플레이 중에 스폰된 몬스터의 처치를 구역 집계에서 뺀다.
	TSet<FName> CountedActors;
};

UCLASS()
class MNYS_API AYSGameModeBase : public AGameMode
{
	GENERATED_BODY()

public :

	void RegisterTimeDilationActor(AActor* Actor)
	{
		TimeDilationActors.Add(Actor);
	}

	void UnregisterTimeDilationActor(AActor* Actor)
	{
		TimeDilationActors.Remove(Actor);
	}

	void SetTimeDilation();

	void RegisterTimeDilation(UObject* Object, float TimeDilation, EYSTimeDilationScope Scope = EYSTimeDilationScope::All, AActor* ScopeOwner = nullptr, const TArray<AActor*>& ScopeActors = TArray<AActor*>());
	void RemoveTimeDilation(UObject* Object);

	// 길이가 정해진 시간 왜곡. 월드 타이머로 풀리므로 왜곡 중에도 제때 끝난다. 임팩트의 히트스톱 · 슬로우가 이 길로 걸린다.
	void StartTimedDilation(float TimeDilation, float Duration, EYSTimeDilationScope Scope, AActor* ScopeOwner, const TArray<AActor*>& ScopeActors);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// 런 중인 스테이지 맵에서는 편성으로 스쿼드를 띄우므로 기본 폰을 띄우지 않는다.
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	/** 구역 안 액터가 처치됐다. 놓인 적이면 다시 들어와도 나오지 않게 런 상태에 남기고, 남은 것이 없으면 구역 클리어를 알린다. 처치 신호와 파괴로 불린다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void RecordZoneActorDefeated(AActor* Actor);

	/** 이 액터의 구역 레벨에 런 상태를 아직 입히지 않았다. 구역 레벨의 액터가 아니면 false. */
	bool IsZoneStatePending(const AActor* Actor) const;

	/** 플레이어가 Actor 가 놓인 구역의 상자 안에 있다. 구역을 닫는 판정과 같은 여유를 쓴다. */
	bool IsPlayerInZone(const AActor* Actor) const;

	/** 이 액터가 놓인 구역의 상자와 내비메시 안으로 당긴 바닥 위치. 구역 레벨의 액터가 아니거나 이미 안이면 그대로다. */
	FVector ClampToZone(const AActor* Actor, const FVector& Ground, float Radius) const;

private :
	/** 런 배치대로 구역 자리를 스폰하고 거점을 뽑는다. */
	void SpawnZoneSlots();

	/** 런 편성을 캐릭터 표 행으로 풀어 플레이어 시작 지점에 스쿼드를 채운다. */
	void SpawnRunSquad();

	/** 구역 목표의 진행이나 완료를 런 상태에 남기고, 남은 것이 없으면 구역 클리어를 알린다. */
	void RecordZoneObjective(const UYSZoneObjectiveComponent& Objective);

	/** 이 액터가 놓인 구역의 자리 번호. 떠 있는 구역의 액터가 아니면 INDEX_NONE. */
	int32 FindZoneSlotIndex(const AActor* Actor) const;

	const AYSZoneSlot* FindZoneSlot(int32 SlotIndex) const;
	void HandleZoneCleared(int32 SlotIndex) const;

	/** 플레이어(지금 조종 중인 폰) 위치로 구역 자리마다 띄우고 내린다. */
	void UpdateZoneStreaming();

	/** 구역 자리마다 경계를 보인다. 놓인 적이 남았거나 목표가 시작된 구역에 플레이어가 들어오면 닫는다. */
	void UpdateZoneBoundaries();

	/** 구역을 닫는다. 밖에 나간 적은 못 잡으면 구역이 안 깨져 안으로 옮긴다. */
	void LockZone(int32 SlotIndex, FYSLoadedZone& Zone) const;

	/** 닫힌 구역의 적과 플레이어를 상자 안에 붙잡는다. 시퀀스는 충돌을 보지 않고 위치를 넣어 벽을 넘는다. */
	void KeepInsideZone(const AYSZoneSlot& ZoneSlot, const FYSLoadedZone& Zone, APawn* Player) const;

	/** 구역 레벨의 살아 있는 적. 플레이 중에 스폰된 적도 든다. */
	TArray<AActor*> CollectZoneEnemies(const FYSLoadedZone& Zone) const;

	/** 구역 레벨에 놓여 있던 적이 하나라도 살아 있다. 플레이 중에 스폰된 적은 보지 않는다. */
	bool HasPlacedEnemy(const FYSLoadedZone& Zone) const;

	/** 처치한 적을 지우고, 깨려면 끝내야 할 것을 센 뒤 목표에 지난 상태를 돌려준다. */
	void ApplyZoneState(int32 SlotIndex, FYSLoadedZone& Zone);
	void RestoreZoneObjective(int32 SlotIndex, UYSZoneObjectiveComponent* Objective);

	/** 이 자리의 처리하지 않은 거점을 구역 레벨 안에 스폰한다. 구역을 내리면 레벨과 함께 사라진다. */
	void SpawnZoneOutposts(const AYSZoneSlot& ZoneSlot, ULevel* Level);

	/** 정화한 구역에 남은 전리품이 있으면 상자를 놓는다. 남은 전리품이 없으면 false. 구역을 내리면 레벨과 함께 사라진다. */
	bool SpawnLootChest(const AYSZoneSlot& ZoneSlot, ULevel* Level) const;

	UPROPERTY()
	TArray<TWeakObjectPtr<AYSZoneSlot>> ZoneSlots;

	// 키는 자리 번호.
	UPROPERTY()
	TMap<int32, FYSLoadedZone> LoadedZones;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> TimeDilationActors;

	UPROPERTY()
	TArray<FYSTimeDilationFactor> TimeDilationFactors;

	FDelegateHandle ActorDefeatedHandle;
	FDelegateHandle ZoneObjectiveChangedHandle;
};
