// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/YSInteractableActor.h"
#include "YSLootChest.generated.h"

/** 정화한 구역에 놓이는 전리품 상자. 든 것은 런의 구역 상태가 갖고, 이 액터는 자리 번호만 안다. 모양은 BP 자식이 정한다. */
UCLASS()
class MNYS_API AYSLootChest : public AYSInteractableActor
{
	GENERATED_BODY()

public :
	AYSLootChest();

	/** 스폰을 마치기 전에 부른다. */
	void InitChest(int32 InSlotIndex) { SlotIndex = InSlotIndex; }

	/** 들어가는 만큼 받고 받은 수를 돌려준다. 남은 것이 없으면 상자를 치운다. */
	int32 Collect();

private :
	// 런 배치의 순번.
	UPROPERTY(VisibleInstanceOnly, Category = "YS | Stage", meta = (DisplayName = "자리 번호"))
	int32 SlotIndex = INDEX_NONE;
};
