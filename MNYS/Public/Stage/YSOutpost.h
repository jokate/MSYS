// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/YSInteractableActor.h"
#include "YSOutpost.generated.h"

struct FYSOutpostPlacement;

/** 구역에 깔리는 거점 하나. 위치와 종류는 런이 스테이지에 들어갈 때 정하고, 구역이 뜰 때 게임 모드가 스폰한다. 거점마다 하는 일은 BP 자식이 정한다. */
UCLASS(Blueprintable)
class MNYS_API AYSOutpost : public AYSInteractableActor
{
	GENERATED_BODY()

public :
	void InitOutpost(int32 InOutpostIndex, const FYSOutpostPlacement& Placement);

	/** 처리를 런에 알린다. 위협도가 이 종류의 증가량만큼 오르고, 남은 매물이 없으면 구역을 다시 띄워도 나오지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void Complete();

	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	FName GetOutpostRow() const { return OutpostRow; }

	/** 런의 이 스테이지 거점 목록 순번. */
	int32 GetOutpostIndex() const { return OutpostIndex; }

	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	bool IsCompleted() const { return bCompleted; }

protected :
	UFUNCTION(BlueprintImplementableEvent, Category = "YS | Stage", meta = (DisplayName = "On Completed"))
	void ReceiveCompleted();

private :
	// 런의 이 스테이지 거점 목록 순번.
	UPROPERTY(VisibleInstanceOnly, Category = "YS | Stage")
	int32 OutpostIndex = INDEX_NONE;

	UPROPERTY(VisibleInstanceOnly, Category = "YS | Stage")
	FName OutpostRow;

	bool bCompleted = false;
};
