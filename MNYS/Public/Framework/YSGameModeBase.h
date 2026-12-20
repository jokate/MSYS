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

USTRUCT()
struct FYSLoadedZone
{
	GENERATED_BODY()

	// 로드에 실패한 자리도 null 로 남겨 내리는 거리 밖으로 나가기 전까지 다시 시도하지 않는다.
	UPROPERTY()
	TObjectPtr<ULevelStreamingDynamic> Streaming = nullptr;

	bool bStateApplied = false;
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

	/** 구역 안 액터가 처치됐다. 다시 들어와도 나오지 않게 런 상태에 남기고, 남은 적이 0 이면 정화를 알린다. 처치 신호로 불린다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void RecordZoneActorDefeated(AActor* Actor);

	/** Location 을 자리 상자 안에 담은 구역 자리. 없으면 nullptr. */
	const AYSZoneSlot* FindZoneSlotAt(const FVector& Location) const;

private :
	/** 런 편성을 캐릭터 표 행으로 풀어 플레이어 시작 지점에 스쿼드를 채운다. */
	void SpawnRunSquad();

	void HandleZoneCleared(int32 SlotIndex) const;

	/** 플레이어(지금 조종 중인 폰) 위치로 구역 자리마다 띄우고 내린다. */
	void UpdateZoneStreaming();

	void ApplyZoneState(int32 SlotIndex, const ULevel* Level) const;

	/** 이 자리의 처리하지 않은 거점을 구역 레벨 안에 스폰한다. 구역을 내리면 레벨과 함께 사라진다. */
	void SpawnZoneOutposts(const AYSZoneSlot& ZoneSlot, ULevel* Level);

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
};
