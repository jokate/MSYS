// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "DataProviders/AIDataProvider.h"
#include "YSAIDataProvider_WaitDistance.generated.h"

/** EQS 가 점을 뿌릴 반경. 질의 주인의 종 행 대기 거리에 앞뒤 여유를 더한다. */
UCLASS(EditInlineNew, meta = (DisplayName = "종별 대기 거리"))
class MNYS_API UYSAIDataProvider_WaitDistance : public UAIDataProvider
{
	GENERATED_BODY()

public :
	virtual void BindData(const UObject& Owner, int32 RequestId) override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | WaitPoint", meta = (DisplayName = "앞뒤 여유 (cm)", ClampMin = "0"))
	float Padding = 300.f;

	UPROPERTY()
	float InnerRadius = 0.f;

	UPROPERTY()
	float OuterRadius = 0.f;
};
