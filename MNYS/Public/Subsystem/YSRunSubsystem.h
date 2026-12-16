// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "General/YSStruct.h"
#include "YSRunSubsystem.generated.h"

UENUM()
enum class EYSRunPhase : uint8
{
	None,
	InProgress		UMETA(DisplayName = "진행"),
	AwaitingChoice	UMETA(DisplayName = "귀환 · 계속 선택"),
	Ended			UMETA(DisplayName = "끝"),
};

UENUM()
enum class EYSRunResult : uint8
{
	Cleared			UMETA(DisplayName = "런 클리어"),
	Returned		UMETA(DisplayName = "귀환"),
	Wiped			UMETA(DisplayName = "전멸"),
	SortieFailed	UMETA(DisplayName = "출격 실패"),
};

/** 런 시작 때 정한 스테이지 하나의 배치. 이후 다시 뽑지 않는다. */
USTRUCT()
struct FYSStagePlan
{
	GENERATED_BODY()

	UPROPERTY()
	FName StageRow;

	UPROPERTY()
	TSoftObjectPtr<UWorld> StageMap;

	// 자리 번호 순. 비어 있으면 그 자리에 구역이 없다.
	UPROPERTY()
	TArray<TSoftObjectPtr<UWorld>> SlotZones;

	UPROPERTY()
	int32 BossSlotIndex = INDEX_NONE;

	UPROPERTY()
	int32 MidBossSlotIndex = INDEX_NONE;

	UPROPERTY()
	int32 ReturnCurrency = 0;
};

/** 구역 하나의 런 중 상태. 처치한 액터는 구역 레벨 안의 액터 이름으로 남긴다. */
USTRUCT()
struct FYSZoneState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bCleared = false;

	UPROPERTY()
	TSet<FName> DefeatedActors;

	// 구역을 띄울 때마다 그 레벨에 남은 적으로 다시 센다.
	UPROPERTY()
	int32 RemainingEnemies = 0;
};

/** 런 배치와 지금 스테이지의 구역 상태를 런 동안 메모리에 둔다. */
UCLASS()
class MNYS_API UYSRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 편성(캐릭터 표 행 이름)을 받고, 스테이지 정의 표의 행 순서대로 스테이지를 잡아 자리마다 구역을 뽑고 첫 스테이지로 간다. 편성이 비거나 런 중이면 시작하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool StartRun(const TArray<FName>& InRoster);

	/** 런 끝은 여기 한 곳이다. 런 중일 때 한 번만 처리하고, 「런 끝」을 알린 뒤 본부로 간다. */
	void EndRun(EYSRunResult Result);

	/** 보스를 깬 뒤 선택을 기다릴 때만 다음 스테이지로 간다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool ContinueRun();

	/** 보스를 깬 뒤 선택을 기다릴 때만 영수증을 남기고 런을 끝낸다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool ReturnFromRun();

	/** 런 배치를 비우고 본부 맵을 연다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	void ReturnToHQ();

	EYSRunPhase GetRunPhase() const { return RunPhase; }

	bool IsAwaitingChoice() const { return RunPhase == EYSRunPhase::AwaitingChoice; }

	const TArray<FName>& GetRoster() const { return Roster; }

	/** 런 중이거나 선택 대기이고 World 가 지금 스테이지 맵이면 true. */
	bool IsCurrentStage(const UWorld* World) const;

	/** 다음 스테이지로 간다. 지난 스테이지의 구역 상태는 버린다. 마지막 스테이지였으면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool AdvanceStage();

	/** 지금 스테이지에서 이 자리에 띄울 구역. 런이 없거나 World 가 지금 스테이지 맵이 아니면 비어 있다. */
	TSoftObjectPtr<UWorld> GetZoneLevel(const UWorld* World, int32 SlotIndex) const;

	const FYSZoneState* FindZoneState(int32 SlotIndex) const { return ZoneStates.Find(SlotIndex); }

	void SetRemainingEnemies(int32 SlotIndex, int32 Count);

	/** 처치를 남기고 남은 적을 하나 줄인다. 이 처치로 구역이 정화됐으면 true. */
	bool RecordDefeated(int32 SlotIndex, FName ActorName);

	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	void MarkZoneCleared(int32 SlotIndex);

	int32 GetRiftAlert() const { return RiftAlert; }
	void SetRiftAlert(int32 Value);

	/** 위협도와 YS Developer Settings 의 계수로 낸 배율. 종 행이 있는 적에게 곱한다. */
	float GetRiftAlertHpScale() const;
	float GetRiftAlertDamageScale() const;

private :
	bool IsRunActive() const { return RunPhase == EYSRunPhase::InProgress || RunPhase == EYSRunPhase::AwaitingChoice; }

	void OpenCurrentStage() const;

	void HandleZoneCleared(int32 SlotIndex);
	void HandleStageCleared(FName StageRow);
	void HandleSquadWiped();
	void ResetRunData();

	UPROPERTY()
	EYSRunPhase RunPhase = EYSRunPhase::None;

	FTimerHandle ReturnToHQTimer;
	FDelegateHandle ZoneClearedHandle;
	FDelegateHandle StageClearedHandle;
	FDelegateHandle SquadWipedHandle;

	UPROPERTY()
	TArray<FName> Roster;

	UPROPERTY()
	TArray<FYSStagePlan> StagePlans;

	UPROPERTY()
	int32 CurrentStageIndex = INDEX_NONE;

	UPROPERTY()
	TMap<int32, FYSZoneState> ZoneStates;

	UPROPERTY()
	FYSRunReceipt Receipt;

	// 위협도. 타게팅의 Threat 점수와 겹치지 않게 이름을 따로 둔다.
	UPROPERTY()
	int32 RiftAlert = 0;
};
