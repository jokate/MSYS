// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Growth/YSGrowthTypes.h"
#include "Parts/YSCraftTypes.h"
#include "Parts/YSPartTypes.h"
#include "Subsystem/YSRunSubsystem.h"
#include "YSRunSaveData.generated.h"

/** 런 서브시스템의 런 중 상태. 런 상태가 바뀔 때마다 통째로 다시 쓰고, 런이 끝나면 지운다. */
UCLASS()
class MNYS_API UYSRunSaveData : public USaveGame
{
	GENERATED_BODY()

public :
	// 칸 모양을 바꾸면 올린다. 읽을 때 다르면 이어 하지 않고 버린다. 반쯤 맞는 런으로 이어 하면 배치가 어긋난다.
	static constexpr int32 CurrentVersion = 6;

	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	EYSRunPhase RunPhase = EYSRunPhase::None;

	UPROPERTY()
	TArray<FYSRunMember> Members;

	UPROPERTY()
	TArray<FYSStagePlan> StagePlans;

	UPROPERTY()
	int32 CurrentStageIndex = INDEX_NONE;

	UPROPERTY()
	TMap<int32, FYSZoneState> ZoneStates;

	UPROPERTY()
	FYSRunReceipt Receipt;

	UPROPERTY()
	int32 RiftAlert = 0;

	UPROPERTY()
	TArray<TSoftClassPtr<UGameplayEffect>> RunEffects;

	UPROPERTY()
	FYSPartSaveState Parts;

	UPROPERTY()
	FYSCraftSaveState Craft;

	UPROPERTY()
	FYSGrowthSaveState Growth;
};
