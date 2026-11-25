// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "UObject/Object.h"
#include "YSConductorSlots.generated.h"

/** 전투 지휘자의 대기 자리. 자리 위치 · 배정 · 도착 · 자리 무게를 맡는다. */
UCLASS()
class MNYS_API UYSConductorSlots : public UObject
{
	GENERATED_BODY()

public :
	/** Locked 는 공격 중이라 자리를 옮기지 않는 적이다. */
	void Update(TArray<FYSConductorMember>& Members, const TSet<const APawn*>& Locked, const FYSConductorFrame& Frame);

	void Release(FYSConductorMember& Member);

	/** 대기 자리가 있으면 그 위치와 true. 없으면 바깥 띠 위의 점과 false. */
	bool GetWaitLocation(const FYSConductorMember& Member, const APawn* Player, float OuterBandRadius, FVector& OutLocation) const;

	static int32 ComputeWeight(const APawn* Pawn, int32 WeightOverride, const UYSConductorTuning& Tuning);

	const TArray<FYSConductorSlot>& GetSlots() const { return Slots; }

private :
	void UpdateLocations(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame);
	void UpdateArrival(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame);
	void Assign(FYSConductorMember& Member, int32 UsedWeight, int32 Capacity);

private :
	TArray<FYSConductorSlot> Slots;

	FVector ReassignAnchor = FVector::ZeroVector;
	bool bHasReassignAnchor = false;
};
