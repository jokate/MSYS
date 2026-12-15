// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "General/YSStruct.h"
#include "YSMetaSaveData.generated.h"

/** 메타 서브시스템의 영구 값. 영수증 보관 · 정산 · 해금 때 통째로 다시 쓴다. */
UCLASS()
class MNYS_API UYSMetaSaveData : public USaveGame
{
	GENERATED_BODY()

public :
	// 칸 모양을 바꾸면 올린다. 읽을 때 다르면 경고만 하고, 바뀐 칸은 기본값으로 읽힌다.
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	TArray<FName> Unlocked;

	UPROPERTY()
	int32 Currency = 0;

	UPROPERTY()
	FYSRunReceipt PendingReceipt;
};
