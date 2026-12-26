// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YSZoneSlot.generated.h"

class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

enum class EYSZoneBoundaryState : uint8
{
	// 구역이 없거나 이미 깼다.
	Hidden,
	// 보이기만 하고 드나들 수 있다.
	Open,
	Locked
};

/** 구역 자리. 런이 뽑은 배치대로 게임 모드가 스폰한다. 띄우고 내리고 닫는 판단은 게임 모드가 하고, 이 액터는 자리 번호와 크기와 경계 벽만 갖는다. */
UCLASS(NotPlaceable)
class MNYS_API AYSZoneSlot : public AActor
{
	GENERATED_BODY()

public :
	AYSZoneSlot();

	/** 스폰을 마치기 전에 부른다. */
	void InitSlot(int32 InSlotIndex) { SlotIndex = InSlotIndex; }

	int32 GetSlotIndex() const { return SlotIndex; }

	/** 자리 상자가 평평한 바닥에 다 올라가고 지형과 겹치지 않으면 Location 의 높이를 바닥에 맞추고 true. */
	static bool FitToGround(const UWorld& World, FVector& Location);

	/** 상자 밖까지의 거리(cm). 안에 있으면 0. */
	float GetDistanceTo(const FVector& Location) const;

	/** 상자 안의 무작위 점(월드). 높이는 상자 가운데. */
	FVector GetRandomPoint(FRandomStream& Stream) const;

	/** 수평으로 상자 안쪽 Margin 까지 당긴 위치. 높이는 그대로 둔다. */
	FVector ClampInside(const FVector& Location, float Margin) const;

	/** 수평으로만 본다. */
	bool IsInside(const FVector& Location, float Margin) const;

	void SetBoundaryState(EYSZoneBoundaryState NewState);

protected :
	virtual void BeginPlay() override;

private :
	// 런 배치의 순번.
	UPROPERTY(VisibleInstanceOnly, Category = "YS | Stage", meta = (DisplayName = "자리 번호"))
	int32 SlotIndex = INDEX_NONE;

	// 구역 레벨이 이 상자 안에 들어와야 구역끼리 겹치지 않는다.
	UPROPERTY(VisibleAnywhere, Category = "YS | Stage", meta = (DisplayName = "자리 범위"))
	TObjectPtr<UBoxComponent> Bounds;

	// 상자 네 면을 상자 바깥쪽에서 막는다. 크기는 시작할 때 상자에 맞춘다.
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WallMaterial;

	EYSZoneBoundaryState BoundaryState = EYSZoneBoundaryState::Hidden;
};
