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

	// 견제 공격 사거리 대신 쓴다. 대기 EQS 의 Donut 안쪽 반지름보다 작으면 대기 점에 선 적은 플레이어가 다가와야 센다.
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

	// 회수된 적이 바로 다시 뽑히면 회수가 다른 적에게 넘어가지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Beat", meta = (DisplayName = "회수 뒤 후보 제외 (초)", ClampMin = "0"))
	float PermitRevokeCooldown = 1.f;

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
