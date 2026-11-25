// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "General/YSEnum.h"
#include "YSConductorTuning.generated.h"

USTRUCT(BlueprintType)
struct FYSConductorOpening
{
	GENERATED_BODY()

public :
	// 플레이어 정면과 적 방향 사이 각이 이 이상이면 등을 돌렸다. 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "등 돌림 각 (도)", ClampMin = "0", ClampMax = "180"))
	float BackTurnAngle = 120.f;

	// 플레이어가 그 적의 머묾 거리 안에 머문 시간. 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "머문 시간 (초)", ClampMin = "0"))
	float LingerTime = 3.f;

	// 견제 공격 사거리 대신 쓴다. 대기 자리 반지름보다 작으면 자리에 선 적은 플레이어가 다가와야 센다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "머묾 거리 (cm)", ClampMin = "0"))
	float LingerDistance = 200.f;

	// 플레이어 타겟이 이 적이 아닌 채 이어진 시간. 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "다른 적과 싸운 시간 (초)", ClampMin = "0"))
	float OtherFightTime = 4.f;
};

/** 전투 지휘자 손잡이. 애셋이 없으면 이 클래스 기본값을 쓴다. */
UCLASS(BlueprintType)
class MNYS_API UYSConductorTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public :
	UYSConductorTuning();

	/** 설정의 애셋, 없으면 클래스 기본값. 기본값을 쓸 때 처음 한 번 로그를 남긴다. */
	static UYSConductorTuning* Get();

	int32 GetPoolCapacity(EYSConductorPermit Permit) const;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Conductor", meta = (DisplayName = "느린 틱 간격 (초)", ClampMin = "0.01"))
	float TickInterval = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "대기 자리 수", ClampMin = "1"))
	int32 SlotCount = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "대기 자리 반지름 (cm)", ClampMin = "0"))
	float SlotRadius = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "바깥 띠 반지름 (cm)", ClampMin = "0"))
	float OuterBandRadius = 450.f;

	// 대기 자리에 든 적의 자리 무게 합 상한.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "자리 용량", ClampMin = "0"))
	int32 SlotCapacity = 8;

	// 플레이어가 마지막 재배정 자리에서 이만큼 움직이면 공격하지 않는 적의 자리를 다시 준다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "대기 자리 재배정 거리 (cm)", ClampMin = "0"))
	float ReassignDistance = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Slot", meta = (DisplayName = "도착 거리 (cm)", ClampMin = "0"))
	float ArriveDistance = 50.f;

	// 0 에서 1 까지 오르는 데 걸리는 시간.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Attention", meta = (DisplayName = "주목도 오름 (초)", ClampMin = "0.01"))
	float AttentionRiseTime = 0.3f;

	// 1 에서 0 까지 내리는 데 걸리는 시간. 최근 피격 입력도 이 시간 동안 줄어든다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Attention", meta = (DisplayName = "주목도 내림 (초)", ClampMin = "0.01"))
	float AttentionFallTime = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Attention", meta = (DisplayName = "화면 중앙 주목도 최대", ClampMin = "0", ClampMax = "1"))
	float ScreenCenterAttentionMax = 0.5f;

	// 합 끝에서 다음 공격 박자까지.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Beat", meta = (DisplayName = "회복 간격 (초)", ClampMin = "0"))
	float RecoveryInterval = 1.f;

	// 0 이면 끔.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Beat", meta = (DisplayName = "끼어들기 박자 N 번째", ClampMin = "0"))
	int32 InterruptBeatEvery = 3;

	// 배정 뒤 이 시간 안에 허락받은 공격이 나가지 않으면 거둔다. 견제 공격도 같다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Beat", meta = (DisplayName = "허락 회수 시간 (초)", ClampMin = "0"))
	float PermitRevokeTime = 2.f;

	// 표에 없는 종류는 0 — 허락을 주지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Beat", meta = (DisplayName = "풀 용량"))
	TMap<EYSConductorPermit, int32> PoolCapacities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Jab", meta = (DisplayName = "견제 공격 켬"))
	bool bJabEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Jab", meta = (DisplayName = "견제 공격 금지 — 박자 공격 시작 뒤 (초)", ClampMin = "0"))
	float JabBlockAfterBeatStart = 0.3f;

	// 셋 중 하나라도 맞으면 빈틈이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Jab", meta = (DisplayName = "빈틈 기준"))
	FYSConductorOpening Opening;
};
