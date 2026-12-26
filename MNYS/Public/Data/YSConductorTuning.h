// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "YSConductorTuning.generated.h"

/** 전투 지휘자 손잡이. 애셋이 없으면 이 클래스 기본값을 쓴다. */
UCLASS(BlueprintType)
class MNYS_API UYSConductorTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public :
	/** 설정의 애셋, 없으면 클래스 기본값. 기본값을 쓸 때 처음 한 번 로그를 남긴다. */
	static UYSConductorTuning* Get();

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Conductor", meta = (DisplayName = "느린 틱 간격 (초)", ClampMin = "0.01"))
	float TickInterval = 0.1f;

	// 노리는 스킬의 최대 거리보다 이만큼 안쪽까지 걷는다. 높이 차이와 멈출 때 밀림을 받는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Ring", meta = (DisplayName = "접근 여유 (cm)", ClampMin = "0"))
	float ApproachMargin = 40.f;

	// 쿨다운이 이만큼 남으면 그 스킬을 노리고 미리 붙는다. 0 이면 쿨다운이 끝난 뒤에 움직인다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Ring", meta = (DisplayName = "미리 출발 (초)", ClampMin = "0"))
	float ReadyLead = 1.f;
};
